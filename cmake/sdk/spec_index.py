"""Index a task specification by section and declared id, or read one JSON pointer."""
import argparse
import json
from pathlib import Path


def identifiers(value, path):
    if isinstance(value, dict):
        if isinstance(value.get("id"), (str, int)):
            yield path, value["id"]
        children = value.items()
    elif isinstance(value, list):
        children = enumerate(value)
    else:
        return
    for key, child in children:
        escaped = str(key).replace("~", "~0").replace("/", "~1")
        yield from identifiers(child, f"{path}/{escaped}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("pointer", nargs="?")
    args = parser.parse_args()
    value = json.loads(args.file.read_text(encoding="utf-8"))
    if args.pointer is None:
        print(json.dumps({"sections": list(value), "ids": dict(identifiers(value, ""))}, ensure_ascii=True))
        return
    if not args.pointer.startswith("/"):
        parser.error("expected a JSON pointer beginning with /")
    try:
        for key in args.pointer[1:].split("/"):
            key = key.replace("~1", "/").replace("~0", "~")
            if isinstance(value, list):
                if not key.isascii() or not key.isdecimal():
                    raise IndexError(key)
                value = value[int(key)]
            else:
                value = value[key]
    except (KeyError, IndexError, TypeError):
        parser.error("unknown specification path")
    print(json.dumps(value, ensure_ascii=True))


if __name__ == "__main__":
    main()
