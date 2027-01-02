"""Install one GitHub glTF asset listing without publishing partial files."""

import argparse
import json
from pathlib import Path

from asset_download import fetch
import utf8_stdio


def install(destination: Path, base_url: str, listing: list, user_agent: str) -> None:
    for item in listing:
        if item.get("type") != "file":
            continue
        name = item["name"]
        if not name or name in (".", "..") or "/" in name or "\\" in name:
            raise ValueError(f"expected a plain asset filename: {name!r}")
        expected = item.get("size")
        if expected is not None and (type(expected) is not int or expected < 0):
            raise ValueError(f"invalid asset size: {name}")
        state = fetch(f"{base_url}/{name}", destination / name, expected, user_agent=user_agent)
        print(f"  {state} {name}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    parser.add_argument("base_url")
    parser.add_argument("listing", type=Path)
    parser.add_argument("--user-agent", required=True)
    args = parser.parse_args()
    listing = json.loads(args.listing.read_text(encoding="utf-8"))
    if not isinstance(listing, list):
        raise ValueError("GitHub asset listing must be an array")
    install(args.destination, args.base_url, listing, args.user_agent)


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    main()
