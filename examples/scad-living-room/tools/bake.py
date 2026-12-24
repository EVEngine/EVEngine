#!/usr/bin/env python3
"""Compile original SCAD batches to portable OBJ (m, Y-up) for Model3D.

No third-party Python modules. OpenSCAD is an authoring dependency only.
Native .eva/.evpack export can additionally be requested with --eve.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import uuid

PARTS = ('plaster', 'oak', 'linen', 'terracotta', 'brass', 'charcoal',
         'ceramic', 'foliage', 'rug', 'shade', 'luminous', 'art', 'window-frame', 'glass', 'art-glass', 'tea-glass', 'celadon')
ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
sys.path.insert(0, str(REPO / "scripts"))
import utf8_stdio  # noqa: E402
from scad_mesh import read_vertices, write_obj  # noqa: E402


def bake(openscad, eve, parts=PARTS):
    source = ROOT / 'assets' / 'living-room.scad'
    with tempfile.TemporaryDirectory() as tmp:
        for part in parts:
            stl = Path(tmp) / f'{part}.stl'
            subprocess.run([openscad, '--hardwarnings', '--export-format', 'asciistl',
                            '-D', f'part="{part}"', '-o', str(stl), str(source)],
                           check=True, timeout=240)
            vertices = read_vertices(stl)
            obj = ROOT / 'assets' / f'{part}.obj'
            write_obj(obj, vertices, "living-room.scad")
            print(f'{part}: {len(vertices)//3} triangles', flush=True)
            if eve:
                # Keep each native source self-contained; STL carries no material data.
                wrapper = Path(tmp) / f'{part}.scad'
                wrapper.write_text(source.read_text(encoding="utf-8").replace('part = "plaster";', f'part = "{part}";', 1), encoding="utf-8")
                package = str(uuid.uuid5(uuid.NAMESPACE_URL, f'evengine:scad-living-room:{part}'))
                eva = ROOT / 'assets' / f'{part}.eva'
                subprocess.run([eve, 'asset', 'import', str(wrapper), '--from', 'scad',
                                '--openscad', openscad, '--out', str(eva),
                                '--package-id', package, '--name', f'living-room.{part}'], check=True)
                subprocess.run([eve, 'asset', 'validate', str(eva)], check=True)


if __name__ == '__main__':
    utf8_stdio.enable_utf8_stdio()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--openscad', default=shutil.which('openscad'))
    parser.add_argument('--part', choices=PARTS, action='append', help='Rebuild only these batches (repeatable)')
    parser.add_argument('--eve', help='Also import and validate native .eva batches')
    args = parser.parse_args()
    if not args.openscad:
        parser.error('Install OpenSCAD or provide --openscad /path/to/openscad')
    bake(str(Path(args.openscad).resolve()), str(Path(args.eve).resolve()) if args.eve else None, args.part or PARTS)
