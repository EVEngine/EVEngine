#!/usr/bin/env python3
"""Build the official Steam adapter and verify real offline/game/player integration without remote writes."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import zipfile

import utf8_stdio

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", required=True, type=Path)
    parser.add_argument("--steamworks-sdk", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path, help="New validation directory")
    parser.add_argument("--cmake-architecture")
    options = parser.parse_args()
    sdk = options.sdk.resolve(strict=True)
    valve = options.steamworks_sdk.resolve(strict=True)
    work = options.work.resolve()
    work.mkdir(parents=True, exist_ok=False)
    identity = json.loads((sdk / "share/eve/PLUGIN_SDK.json").read_text(encoding="utf-8"))
    configuration = identity["configuration"]
    runtime = sdk / "bin" / ("eve.exe" if identity["os"] == "windows" else "eve")
    environment = dict(os.environ)
    for key in ("EVE_PACKAGE_CHECK", "EVE_BOOT_BENCH", "EVENGINE_SDK"):
        environment.pop(key, None)

    def run(name, arguments, *, expected=0, extra=None):
        result = subprocess.run(list(map(str, arguments)), env=dict(environment, **(extra or {})),
                                capture_output=True, encoding="utf-8", errors="replace", timeout=180, check=False)
        (work / f"{name}.log").write_text(result.stdout + "\n" + result.stderr, encoding="utf-8")
        if result.returncode != expected:
            raise RuntimeError(f"{name}: expected exit {expected}, got {result.returncode}; see {work / (name + '.log')}")
        return result

    build = work / "build"
    command = ["cmake", "-S", ROOT / "plugins/steam", "-B", build,
               f"-DEVEngine_DIR={sdk / 'cmake'}", f"-DSTEAMWORKS_SDK={valve}", f"-DCMAKE_BUILD_TYPE={configuration}",
               "-DEVE_STEAM_TESTS=ON", f"-DEVE_STEAM_TEST_ENGINE_SOURCE={ROOT}"]
    if options.cmake_architecture:
        command += ["-A", options.cmake_architecture]
    run("configure", command)
    run("build", ["cmake", "--build", build, "--config", configuration, "--target", "steam_package", "steam_contract_fixture_package", "steam_tests", "--parallel", "2"])
    run("domain-tests", ["ctest", "--test-dir", build, "-C", configuration, "-L", "steam", "--output-on-failure", "--no-tests=error"])
    fixture_game = work / "binding-fixture-game"
    fixture_game.mkdir()
    fixture_bootstrap = work / "binding-fixture.nut"
    fixture_bootstrap.write_text('''
local connected = eve.Steam(); assert(connected.ok); local steam = connected.value;
assert(steam.state().value.ready); assert(steam.user().ok); assert(steam.achievement("ACH_TEST").ok);
local a = steam.unlockAchievement("ACH_TEST"); assert(a.ok);
local b = steam.setIntStat("SCORE", 42); assert(b.ok);
local c = steam.setFloatStat("RATIO", 0.5); assert(c.ok);
assert(!steam.setIntStat("SCORE", 2147483648).ok);
assert(steam.operationStatus(a.value).value.phase == "queued");
assert(!steam.releaseOperation(a.value).ok);
eve._platformPump(); assert(steam.operationStatus(a.value).value.phase == "submitted");
eve._platformPump();
local done = steam.operationStatus(a.value); assert(done.ok); assert(done.value.result.ok);
assert(done.value.result.value.confirmation == "steam.user_stats_stored");
assert(steam.operationStatus(b.value).value.result.ok); assert(steam.operationStatus(c.value).value.result.ok);
assert(steam.releaseOperation(a.value).ok); assert(!steam.operationStatus(a.value).ok);
local cancelled = steam.setIntStat("CANCELLED", 1); assert(cancelled.ok);
assert(steam.cancelOperation(cancelled.value).ok);
local cancellation = steam.operationStatus(cancelled.value); assert(cancellation.ok); assert(!cancellation.value.result.ok);
assert(steam.releaseOperation(cancelled.value).ok);
local calls = 0;
local subscription = steam.subscribeOverlay(function(active) { assert(active); calls++; }); assert(subscription.ok);
assert(steam.openOverlay("Friends").ok); eve._platformPump(); assert(calls == 1);
assert(subscription.value.dispose().ok); assert(steam.openOverlay("Friends").ok); eve._platformPump(); assert(calls == 1);
eve._platformStop(); assert(!steam.unlockAchievement("LATE").ok); assert(steam.state().ok);
print("[steam-binding-fixture] verified\\n");
''', encoding="utf-8")
    fixture_artifact = build / "tests/steam_contract_fixture-package" / configuration
    run("binding-fixture-install", [runtime, "plugin", "add", "--project", fixture_game, "--from", fixture_artifact])
    fixture = run("binding-fixture", [runtime, "run", fixture_game, "--root", fixture_bootstrap])
    if "[steam-binding-fixture] verified" not in fixture.stdout:
        raise RuntimeError("Production Steam script bindings did not complete contract assertions")
    artifact = build / "steam-package" / configuration
    manifest = json.loads((artifact / "plugin.json").read_text(encoding="utf-8"))
    expected_library = {"macosx": "libsteam_api.dylib", "linux": "libsteam_api.so", "windows": "steam_api64.dll"}[identity["os"]]
    if set(manifest["files"]) != {manifest["entry"], expected_library}:
        raise RuntimeError("Steam package must contain exactly the adapter and the official redistributable")
    game = work / "game"
    game.mkdir()
    (game / "config.nut").write_text('config <- {width=320,height=240,title="Steam adapter acceptance",hotReload=false,modules=["gfx"]};\n', encoding="utf-8")
    (game / "main.nut").write_text('''persist reloadVerified: bool = false
local result = eve.Steam(); assert(result.ok); local steam = result.value;
eve_init = function() {
    local status = steam.state(); assert(status.ok);
    // SDK/client state is environmental. No account IDs or persona names enter logs.
    print("[steam-probe] reason=" + status.value.reason + "\\n");
    if (!status.value.ready) {
        assert(!steam.user().ok); assert(!steam.unlockAchievement("ACH_WIN_ONE_GAME").ok);
    } else {
        local user = steam.user();
        if (user.ok) assert(typeof user.value.steamId == "string");
    }
    local subscription = steam.subscribeOverlay(function(active) {}); assert(subscription.ok);
    assert(subscription.value.dispose().ok);
    local forged = false; try { eve._SteamOperation(); } catch (error) { forged = true; }
    assert(forged);
    local badType = false;
    try { steam.operationStatus(null); } catch (error) { badType = true; }
    assert(badType);
};
eve_render = function() {
    if (!reloadVerified) { reloadVerified = true; assert(soft_reload_scripts()); }
    gfx.clear();
};
eve_reload <- function() { assert(steam.state().ok); };
eve_quit = function() { local status = steam.state(); assert(status.ok); assert(status.value.stopping); print("[steam-probe] quit verified\\n"); };
''', encoding="utf-8")
    run("install", [runtime, "plugin", "add", "--project", game, "--from", artifact])
    run("doctor", [runtime, "plugin", "doctor", "--project", game])
    normal = run("game", [runtime, "run", game], extra={"EVE_BOOT_BENCH": "1"})
    if "[steam-probe] quit verified" not in normal.stdout:
        raise RuntimeError("Normal game did not run its actual Steam adapter assertions")
    reason = next(line.split("reason=", 1)[1] for line in normal.stdout.splitlines() if "[steam-probe] reason=" in line)
    if (game / "steam_appid.txt").exists():
        raise RuntimeError("Development startup leaked an AppID hint into the game")

    # Required offline startup must block before a VM/game can masquerade as accepted.
    settings = dict(manifest["defaultConfig"], availability="required", mode="release", restart="never")
    config = work / "config.json"
    config.write_text(json.dumps(settings), encoding="utf-8")
    run("required-configure", [runtime, "plugin", "configure", "steam", "--project", game, "--config", config])
    blocked = run("required-offline", [runtime, "run", game], expected=5, extra={"EVE_PACKAGE_CHECK": "1"})
    if "Offline package acceptance" not in blocked.stdout + blocked.stderr:
        raise RuntimeError("Required offline failure lost the adapter diagnostic")

    settings["availability"] = "optional"
    config.write_text(json.dumps(settings), encoding="utf-8")
    run("release-configure", [runtime, "plugin", "configure", "steam", "--project", game, "--config", config])
    (game / "steam_appid.txt").write_text("480\n", encoding="utf-8")
    output = work / "player"
    run("package", [runtime, "package", game, "--sdk", sdk, "-o", output])
    acceptance = (output / "acceptance.log").read_text(encoding="utf-8")
    if "[package-check] passed: 30 frames" not in acceptance or "[steam-probe] reason=steam.acceptance_offline" not in acceptance:
        raise RuntimeError("Real Steam adapter failed its explicit offline game acceptance")
    with zipfile.ZipFile(output / "game.eve") as archive:
        if "steam_appid.txt" in archive.namelist():
            raise RuntimeError("Development AppID hint leaked inside game.eve")
    forbidden = {"steam_appid.txt", "steam_api.h", "steam_api64.lib"}
    if any(path.name in forbidden for path in output.rglob("*")):
        raise RuntimeError("Steam development files leaked into the player")
    files = list((output / "plugins").rglob("*"))
    try:
        for path in files:
            path.chmod(0o555 if path.is_dir() else 0o444)
        player = run("player", [output / runtime.name, "run", output], extra={"EVE_BOOT_BENCH": "1"})
        if "[steam-probe] quit verified" not in player.stdout:
            raise RuntimeError("Relocated read-only player did not run its assertions")
    finally:
        for path in files:
            path.chmod(0o755 if path.is_dir() else 0o644)

    # Integrity failure must occur before native loading even for optional services.
    native = next(path for path in (output / "plugins").rglob(expected_library))
    with native.open("ab") as stream:
        stream.write(b"tampered")
    tampered = run("tampered-player", [output / runtime.name, "run", output], expected=5)
    if "digest mismatch" not in tampered.stdout + tampered.stderr:
        raise RuntimeError("Optional Steam package tampering was not rejected by the canonical validator")
    # Two independent integrations cannot overwrite each other's VM proxy slots.
    run("binding-collision-install", [runtime, "plugin", "add", "--project", fixture_game, "--from", artifact])
    collision = run("binding-collision", [runtime, "run", fixture_game, "--root", fixture_bootstrap],
                    expected=5, extra={"EVE_PACKAGE_CHECK": "1"})
    if "slot already belongs" not in collision.stdout + collision.stderr:
        raise RuntimeError("Conflicting Steam VM bindings were not rejected")
    receipt = {"schema": "eve.steam.validation", "version": 1, "sdkBuild": identity["build"],
               "steamworksVersion": "1.65", "normalStartupReason": reason, "offlineAcceptanceFrames": 30,
               "readOnlyPlayer": "passed", "requiredOffline": "blocked", "integrityFailure": "blocked",
               "platformAcceptance": "unverified", "remoteWrites": "not-performed", "bindingContractFixture": "passed", "bindingCollision": "blocked",
               "redistributableSha256": manifest["files"][expected_library],
               "adapterSha256": hashlib.sha256((artifact / manifest["entry"]).read_bytes()).hexdigest()}
    (work / "validation.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print(f"Steam adapter offline validation passed: {work}")


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    main()
