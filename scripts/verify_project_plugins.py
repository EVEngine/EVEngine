#!/usr/bin/env python3
"""Verify native project plugins using a real installed SDK, including graphics acceptance and rollback."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess

import utf8_stdio

ROOT = Path(__file__).resolve().parents[1]


def execute(arguments, log: Path, *, environment=None, expected=0, cwd=None):
    result = subprocess.run(
        list(map(str, arguments)), capture_output=True, encoding="utf-8", errors="replace",
        env=environment, cwd=cwd, timeout=180, check=False,
    )
    log.write_text(result.stdout + "\n" + result.stderr, encoding="utf-8")
    if result.returncode != expected:
        raise RuntimeError(f"Expected exit {expected}, got {result.returncode}: {arguments}\n{log.read_text(encoding='utf-8')}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True, help="New, unpublished validation directory")
    parser.add_argument("--cmake-architecture", help="CMake -A selection for Visual Studio consumers")
    options = parser.parse_args()
    sdk = options.sdk.resolve(strict=True)
    work = options.work.resolve()
    work.mkdir(parents=True, exist_ok=False)
    identity = json.loads((sdk / "share/eve/PLUGIN_SDK.json").read_text(encoding="utf-8"))
    configuration = identity["configuration"]
    eve = sdk / "bin" / ("eve.exe" if identity["os"] == "windows" else "eve")
    environment = dict(os.environ)
    environment.pop("EVE_PACKAGE_CHECK", None)
    environment.pop("EVE_BOOT_BENCH", None)
    environment.pop("EVENGINE_SDK", None)  # Exercise executable-relative SDK discovery.

    def run(name, arguments, *, expected=0, extra=None):
        return execute(arguments, work / f"{name}.log", environment=dict(environment, **(extra or {})), expected=expected)

    build = work / "native-build"
    configure = ["cmake", "-S", ROOT / "examples/native-plugin", "-B", build,
                 f"-DEVEngine_DIR={sdk / 'cmake'}", f"-DCMAKE_BUILD_TYPE={configuration}", "-DHELLO_PACKAGE_PLUGIN=ON"]
    if options.cmake_architecture:
        configure += ["-A", options.cmake_architecture]
    run("hello-configure", configure)
    run("hello-build", ["cmake", "--build", build, "--config", configuration, "--target", "hello_plugin_package", "--parallel", "2"])
    package = build / "hello_plugin-package" / configuration
    game = work / "game"
    game.mkdir()
    (game / "config.nut").write_text(
        'config <- {width=320,height=240,title="Plugin lifecycle acceptance",hotReload=false,modules=["gfx"]};\n',
        encoding="utf-8",
    )
    (game / "main.nut").write_text('''persist pluginReloaded: bool = false
local hello = eve.HelloPlugin();
eve_playground_paused <- true;
eve_init = function() {
    assert(hello.isServiceReady()); assert(hello.attachedVmCount() == 1);
    local status = eve.platformPluginStatus(); assert(status.ok);
    assert(status.value.plugins[0].state == "ready");
    print("[platform-plugin] started\\n");
};
eve_update = function(dt) { throw "paused gameplay unexpectedly updated"; };
eve_reload <- function() { assert(hello.isServiceReady()); assert(hello.attachedVmCount() == 1); };
eve_render = function() {
    assert(hello.pumpCount() == _frame_count);
    if (!pluginReloaded) { pluginReloaded = true; assert(soft_reload_scripts()); }
    gfx.clear();
};
eve_quit = function() { assert(hello.isStopping()); assert(hello.attachedVmCount() == 1); print("[platform-plugin] quit verified\\n"); };
''', encoding="utf-8")
    run("hello-install", [eve, "plugin", "add", "--project", game, "--from", package])
    run("hello-doctor", [eve, "plugin", "doctor", "--project", game])
    game_result = run("hello-game", [eve, "run", game], extra={"EVE_BOOT_BENCH": "1"})
    if "[platform-plugin] quit verified" not in game_result.stdout:
        raise RuntimeError("Native game did not execute its plugin lifecycle assertions")
    output = work / "packaged"
    run("hello-package", [eve, "package", game, "--sdk", sdk, "-o", output])
    acceptance = (output / "acceptance.log").read_text(encoding="utf-8")
    if "[package-check] passed: 30 frames" not in acceptance:
        raise RuntimeError("Packaged plugin game did not complete acceptance")
    if (output / "eve-project.json").exists() or (output / ".eve").exists():
        raise RuntimeError("Development metadata leaked into player package")
    plugin_files = list((output / "plugins").rglob("*"))
    try:
        for path in plugin_files:
            path.chmod(0o555 if path.is_dir() else 0o444)
        runtime = output / eve.name
        player = run("hello-player", [runtime, "run", output], extra={"EVE_BOOT_BENCH": "1"})
        if "[platform-plugin] quit verified" not in player.stdout:
            raise RuntimeError("Player game did not complete its plugin lifecycle assertions")
        if any(path.name.startswith(".eve-") for path in (output / "plugins").rglob("*")):
            raise RuntimeError("Resident plugin unexpectedly created a hot-reload image")
    finally:
        for path in plugin_files:
            path.chmod(0o755 if path.is_dir() else 0o644)

    # A lifecycle fixture supplies real native callbacks; each scenario runs in
    # its own host process, including failures that require process restart.
    probe_source = work / "probe-source"
    probe_source.mkdir()
    (probe_source / "CMakeLists.txt").write_text(f'''
cmake_minimum_required(VERSION 3.21)
project(PlatformLifecycleProbe CXX)
find_package(EVEngine REQUIRED)
add_eve_plugin(lifecycle_probe SOURCES "{(ROOT / 'test/fixtures/platform_lifecycle_plugin.cpp').as_posix()}")
add_eve_plugin(no_session_probe SOURCES "{(ROOT / 'test/fixtures/platform_lifecycle_plugin.cpp').as_posix()}")
target_compile_definitions(no_session_probe PRIVATE EVE_TEST_NO_PLATFORM_FACTORY=1)
''', encoding="utf-8")
    probe_build = work / "probe-build"
    probe_configure = ["cmake", "-S", probe_source, "-B", probe_build,
                       f"-DEVEngine_DIR={sdk / 'cmake'}", f"-DCMAKE_BUILD_TYPE={configuration}"]
    if options.cmake_architecture:
        probe_configure += ["-A", options.cmake_architecture]
    run("probe-configure", probe_configure)
    run("probe-build", ["cmake", "--build", probe_build, "--config", configuration, "--parallel", "2"])
    suffix = {"windows": ".dll", "macosx": ".dylib", "linux": ".so"}[identity["os"]]
    binary = next(probe_build.rglob("lifecycle_probe" + suffix))
    no_factory = next(probe_build.rglob("no_session_probe" + suffix))
    bootstrap = work / "bootstrap.nut"
    bootstrap.write_text('local status=eve.platformPluginStatus(); assert(status.ok); eve._platformPump(); eve._platformStop();\n', encoding="utf-8")

    def probe_case(name, *, startup="ready", failure="", availability="required", expected=0, acceptance=False, missing_factory=False):
        directory = work / name
        directory.mkdir()
        artifact = directory / "source-package"
        artifact.mkdir()
        selected_binary = no_factory if missing_factory else binary
        shutil.copyfile(selected_binary, artifact / selected_binary.name)
        trace = directory / "trace.txt"
        contract = {"schema": "eve.plugin.config-contract", "version": 1,
                    "configSchema": "test.lifecycle.config", "configVersion": 1,
                    "fields": {key: {"type": "string", "required": True}
                               for key in ("name", "trace", "startup", "failure", "availability")}}
        settings = {"schema": "test.lifecycle.config", "version": 1, "name": "probe", "trace": str(trace),
                    "startup": startup, "failure": failure, "availability": availability}
        manifest = {"schema": "eve.plugin.package", "version": 1, "id": "lifecycle-probe", "packageVersion": "1.0.0",
                    "sdk": {k: v for k, v in identity.items() if k not in ("schema", "version")},
                    "entry": selected_binary.name, "files": {selected_binary.name: hashlib.sha256(selected_binary.read_bytes()).hexdigest()},
                    "runtime": {"schema": "eve.plugin.runtime-contract", "version": 1, "kind": "session-v1"},
                    "configContract": contract, "defaultConfig": settings}
        (artifact / "plugin.json").write_text(json.dumps(manifest), encoding="utf-8")
        target = directory / "game"
        target.mkdir()
        run(name + "-install", [eve, "plugin", "add", "--project", target, "--from", artifact])
        run(name + "-run", [eve, "run", target, "--root", bootstrap], expected=expected,
            extra={"EVE_PACKAGE_CHECK": "1"} if acceptance else {})
        return trace.read_text(encoding="utf-8").splitlines() if trace.exists() else []

    expected = ["probe.start-game", "probe.attach", "probe.pump", "probe.stop", "probe.detach", "probe.shutdown"]
    if probe_case("probe-ready") != expected:
        raise RuntimeError("Unexpected normal lifecycle ordering")
    checks = [
        ("probe-no-factory", {"missing_factory": True, "expected": 5}, []),
        ("probe-start-failed", {"failure": "start", "expected": 5},
         ["probe.start-game", "probe.stop", "probe.shutdown"]),
        ("probe-attach-failed", {"failure": "attach", "expected": 5},
         ["probe.start-game", "probe.attach", "probe.detach", "probe.stop", "probe.shutdown"]),
        ("probe-pump-failed", {"failure": "pump", "expected": 3}, expected),
        ("probe-detach-failed", {"failure": "detach", "expected": 5}, expected),
        ("probe-shutdown-failed", {"failure": "shutdown", "expected": 5}, expected),
        ("probe-optional", {"startup": "unavailable", "availability": "optional"},
         ["probe.start-game", "probe.attach", "probe.stop", "probe.detach", "probe.shutdown"]),
        ("probe-required", {"startup": "unavailable", "expected": 5},
         ["probe.start-game", "probe.stop", "probe.shutdown"]),
        ("probe-restart", {"startup": "restart"}, ["probe.start-game", "probe.stop", "probe.shutdown"]),
        ("probe-acceptance-restart", {"startup": "restart", "acceptance": True, "expected": 5},
         ["probe.start-acceptance", "probe.stop", "probe.shutdown"]),
    ]
    for name, arguments, trace in checks:
        actual = probe_case(name, **arguments)
        if actual != trace:
            raise RuntimeError(f"Unexpected lifecycle ordering in {name}: {actual}")
    receipt = {"schema": "eve.plugin.validation", "version": 1, "sdkBuild": identity["build"],
               "graphicsAcceptanceFrames": 30, "faultScenarios": len(checks), "readOnlyPluginRun": "passed"}
    (work / "validation.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print(f"Project plugin runtime validation passed: {work}")


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    main()
