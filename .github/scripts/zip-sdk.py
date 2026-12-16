#!/usr/bin/env python3
"""Zip dist/eve-sdk/<platform> into artifacts/eve-sdk-<platform>-<tag>.zip"""
from __future__ import annotations

import argparse
import os
import pathlib
import tempfile
import zipfile


def write_archive(root: pathlib.Path, dist_root: pathlib.Path, out: pathlib.Path, platform: str) -> None:
    """Publish a complete archive; any read failure preserves the previous output."""
    def fail_walk(error: OSError) -> None:
        raise error

    with tempfile.TemporaryDirectory(prefix="eve-sdk-", dir=out.parent) as staging:
        candidate = pathlib.Path(staging) / out.name
        with zipfile.ZipFile(candidate, "w", zipfile.ZIP_DEFLATED) as bundle:
            for dirpath, dirnames, filenames in os.walk(root, onerror=fail_walk):
                relative_dir = pathlib.Path(dirpath).relative_to(root).as_posix()
                dirnames[:] = [
                    name for name in dirnames
                    # Validation build outputs are not part of the SDK.
                    if name not in ("build", ".gradle")
                    # Android consumers stage the canonical lib/ files themselves.
                    if not (platform in ("android", "android-debug")
                            and relative_dir == "platform/apk/app/src/main"
                            and name == "jniLibs")
                ]
                for name in filenames:
                    if name == ".DS_Store":
                        continue
                    path = pathlib.Path(dirpath) / name
                    # CMake can stage directory links alongside license files.
                    # They are not attribution and may point outside the SDK.
                    if (relative_dir.startswith("share/eve/licenses/")
                            and not name.startswith(("LICENSE", "LICENCE", "COPYING", "NOTICE"))
                            and path.is_symlink()):
                        continue
                    # ZipFile.write follows file symlinks and preserves executable bits.
                    bundle.write(path, path.relative_to(dist_root).as_posix())
        candidate.replace(out)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("platform", help="SDK platform directory name (win32, linux, ...)")
    parser.add_argument("tag", help="Release tag used in the archive filename")
    parser.add_argument(
        "--dist-root",
        default="dist",
        type=pathlib.Path,
        help="Directory that contains eve-sdk/<platform>",
    )
    parser.add_argument(
        "--out-dir",
        default="artifacts",
        type=pathlib.Path,
        help="Directory for the resulting zip",
    )
    args = parser.parse_args()

    root = args.dist_root / "eve-sdk" / args.platform
    if not root.is_dir():
        raise SystemExit(f"SDK directory not found: {root}")

    args.out_dir.mkdir(parents=True, exist_ok=True)
    out = args.out_dir / f"eve-sdk-{args.platform}-{args.tag}.zip"
    write_archive(root, args.dist_root, out, args.platform)
    print(f"wrote {out} ({out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
