"""Verify and import the published five-case report without running its bundled scripts."""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import zipfile


def checked(condition, message):
    if not condition:
        raise ValueError(message)


def load_reference(path):
    with zipfile.ZipFile(path) as archive:
        names = archive.namelist()
        checked(len(names) == len(set(names)), "duplicate archive member")
        hashes = {}
        for line in archive.read("SHA256SUMS").decode("utf-8").splitlines():
            digest, name = line.split("  ", 1)
            checked(name not in hashes, "duplicate checksum entry")
            hashes[name] = digest
        checked(
            set(names) == set(hashes) | {"SHA256SUMS"} and "SHA256SUMS" not in hashes,
            "checksum manifest does not cover exactly the archive contents",
        )
        for name, expected in hashes.items():
            with archive.open(name) as stream:
                checked(
                    hashlib.file_digest(stream, "sha256").hexdigest() == expected,
                    f"checksum mismatch: {name}",
                )
        data = json.loads(archive.read("data.json"))
        checked(
            data["schema"] == "evengine.agent-game.five-case-analysis"
            and type(data["version"]) is int
            and data["version"] == 1,
            "unsupported five-case report",
        )
        rows = list(
            csv.DictReader(io.StringIO(archive.read("creation-cost.csv").decode("utf-8-sig")))
        )
    lookup = {(r["case"], r["engine"]): r for r in rows}
    ids = ("COLLECT", "TETRIS", "ARPG", "WORLD", "SIM")
    checked(
        len(rows) == 10
        and set(lookup) == {(cid, engine) for cid in ids for engine in ("godot", "evengine")},
        "expected ten unique creation records",
    )
    checked(
        len(data["cases"]) == 5 and {c["id"] for c in data["cases"]} == set(ids), "invalid case set"
    )
    cases = {}
    for case in data["cases"]:
        cid = case["id"]
        checked(set(case["creation"]) == {"evengine", "godot"}, "missing engine")
        records = {}
        for engine, creation in case["creation"].items():
            row = lookup[cid, engine]
            record = {}
            for k in (
                "input_tokens",
                "cached_input_tokens",
                "uncached_input_tokens",
                "output_tokens",
                "total_tokens",
                "uncached_input_plus_output",
            ):
                v = creation[k]
                checked(
                    type(v) is int and v >= 0 and int(row[k]) == v, f"{cid}/{engine}: invalid {k}"
                )
                record[k] = v
            checked(
                record["input_tokens"] + record["output_tokens"] == record["total_tokens"]
                and record["input_tokens"] - record["cached_input_tokens"]
                == record["uncached_input_tokens"]
                and record["uncached_input_tokens"] + record["output_tokens"]
                == record["uncached_input_plus_output"],
                f"{cid}/{engine}: inconsistent usage",
            )
            within = record["total_tokens"] <= case["token_budget"]
            checked(
                creation["within_token_budget"] is within
                and row["within_token_budget"] == str(within),
                f"{cid}/{engine}: inconsistent budget",
            )
            record["within_token_budget"] = within
            for k in (
                "wall_seconds",
                "approximate_wall_seconds",
                "wall_including_startup_recovery_seconds",
            ):
                v = float(row[k]) if row[k] else None
                checked(v == creation[k], f"{cid}/{engine}: inconsistent {k}")
                record[k] = v
            checked(
                creation["timing_quality"] == row["timing_quality"], "inconsistent timing quality"
            )
            record["timing_quality"] = creation["timing_quality"]
            records[engine] = record
        cases[cid] = dict(
            token_budget=case["token_budget"],
            wall_budget_seconds=case["wall_budget_seconds"],
            creation=records,
            source_metrics=case["source_metrics"],
            source_sha256=data["sources_sha256"][case["source_metrics"]],
        )
    with path.open("rb") as stream:
        archive_digest = hashlib.file_digest(stream, "sha256").hexdigest()
    return dict(
        schema="evengine.agent-game.five-case-reference",
        version=1,
        archive_sha256=archive_digest,
        verified_members=len(hashes),
        listed_source_hashes=len(data["sources_sha256"]),
        grade_count=data["grade_count"],
        organizer_tokens=data["organizer_tokens"],
        money_usd=data["money_usd"],
        cases=cases,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(load_reference(args.archive), indent=2, allow_nan=False))
    except (OSError, KeyError, ValueError, zipfile.BadZipFile) as error:
        parser.exit(2, f"invalid five-case archive: {error}\n")
