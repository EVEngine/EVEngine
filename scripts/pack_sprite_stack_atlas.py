#!/usr/bin/env python3
"""Pack equal-sized sprite-stack layer PNGs into one horizontal atlas strip.

Runtime consumption: EVEngine's `stack.setLayersFromAtlas(gfx, atlasTex, count)`
splits the strip back into `count` equal columns, so all input layers must have
identical dimensions.

Usage:
    python3 scripts/pack_sprite_stack_atlas.py layer_00.png layer_01.png ... \\
        -o atlas.png [--json manifest.json]

Output: RGBA PNG, width = count * cellWidth, height = cellHeight.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from PIL import Image
import utf8_stdio

def read_png(path: Path) -> tuple[int, int, bytes]:
    """Decode a PNG through Pillow, normalizing pixels to RGBA."""
    with Image.open(path, formats=["PNG"]) as image:
        rgba = image.convert("RGBA")
        return rgba.width, rgba.height, rgba.tobytes()


def write_png(path: Path, w: int, h: int, rgba: bytes) -> None:
    """Encode RGBA pixels using the same PNG implementation as other asset tools."""
    Image.frombytes("RGBA", (w, h), rgba).save(path, format="PNG", compress_level=9)


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Pack equal-sized sprite-stack layer PNGs into one atlas strip."
    )
    parser.add_argument("inputs", nargs="+", type=Path, help="layer PNGs (all same size)")
    parser.add_argument("-o", "--output", type=Path, required=True, help="output atlas PNG")
    parser.add_argument("--json", type=Path, default=None, help="optional manifest JSON")
    args = parser.parse_args()

    if len(args.inputs) < 2:
        raise SystemExit("need at least two layer images")
    cells = [read_png(p) for p in args.inputs]
    w0, h0 = cells[0][0], cells[0][1]
    for p, (w, h, _) in zip(args.inputs[1:], cells[1:]):
        if w != w0 or h != h0:
            raise SystemExit(f"layer size mismatch: {p} is {w}x{h}, expected {w0}x{h0}")

    out_w = w0 * len(cells)
    out = bytearray(out_w * h0 * 4)
    for i, (_, _, px) in enumerate(cells):
        for y in range(h0):
            src = y * w0 * 4
            dst = (y * out_w + i * w0) * 4
            out[dst : dst + w0 * 4] = px[src : src + w0 * 4]

    write_png(args.output, out_w, h0, bytes(out))
    print(f"wrote {args.output} ({len(cells)} layers, {w0}x{h0} cells -> {out_w}x{h0})")
    if args.json:
        manifest = {
            "width": out_w,
            "height": h0,
            "layers": len(cells),
            "cellWidth": w0,
            "cellHeight": h0,
        }
        args.json.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        print(f"wrote {args.json}")
    return 0


if __name__ == "__main__":
    utf8_stdio.enable_utf8_stdio()
    sys.exit(main())
