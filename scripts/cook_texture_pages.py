"""Cook independently addressable RGBA8 texture pages; runtime format v1."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import tempfile
from PIL import Image
import utf8_stdio

MAGIC = b'EVTPKG01'
HEADER = struct.Struct('<8sIQ')
MAX_INDEX = 16 * 1024 * 1024


def cook(source: Path, destination: Path, tile: int = 128, border: int = 2) -> None:
    """Atomically publish a deterministic package; never expose partial output."""
    if tile < 4 or tile > 1024 or border < 0 or border >= tile // 2:
        raise ValueError('invalid tile or border')
    with Image.open(source) as original:
        if original.width % tile or original.height % tile:
            raise ValueError('mip-zero dimensions must be tile aligned')
        if original.width * original.height > 268435456:
            raise ValueError('source exceeds cooker pixel limit')
        image = original.convert('RGBA')
    if image.width * image.height > 268435456:
        raise ValueError('source exceeds cooker pixel limit')
    pages = []
    # Payload spooling bounds memory independently of total package size.
    with tempfile.TemporaryFile() as payload:
        mip = 0
        current = image
        while True:
            for y in range((current.height + tile - 1) // tile):
                for x in range((current.width + tile - 1) // tile):
                    extent = tile + border * 2
                    page = Image.new('RGBA', (extent, extent))
                    src, dst = current.load(), page.load()
                    for py in range(extent):
                        for px in range(extent):
                            dst[px, py] = src[(x * tile + px - border) % current.width,
                                              (y * tile + py - border) % current.height]
                    data = page.tobytes()
                    if len(pages) >= 131072:
                        raise ValueError('page count exceeds budget')
                    pages.append({'mip': mip, 'x': x, 'y': y,
                                  'offset': payload.tell(), 'length': len(data),
                                  'sha256': hashlib.sha256(data).hexdigest()})
                    payload.write(data)
            if current.size == (1, 1):
                break
            current = current.resize((max(1, current.width // 2), max(1, current.height // 2)), Image.Resampling.BOX)
            mip += 1
        index = {'schema': 'eve.texture-page-package', 'version': 1,
                 'width': image.width, 'height': image.height, 'tile': tile,
                 'border': border, 'format': 'RGBA8', 'colorSpace': 'linear',
                 'addressMode': 'repeat', 'codec': 'none', 'mips': mip + 1,
                 'requiredFeatures': [],
                 'contentId': hashlib.sha256(image.tobytes()).hexdigest(),
                 'buildSettings': {'filter': 'box', 'version': 1},
                 'pages': pages}
        encoded = json.dumps(index, sort_keys=True, separators=(',', ':')).encode('utf-8')
        if len(encoded) > MAX_INDEX:
            raise ValueError('index exceeds budget')
        destination.parent.mkdir(parents=True, exist_ok=True)
        name = None
        try:
            with tempfile.NamedTemporaryFile(dir=destination.parent, delete=False) as output:
                name = output.name
                output.write(HEADER.pack(MAGIC, 1, len(encoded)))
                output.write(encoded)
                payload.seek(0)
                while chunk := payload.read(1024 * 1024):
                    output.write(chunk)
                output.flush()
                os.fsync(output.fileno())
            validate(Path(name))
            os.replace(name, destination)
            name = None
        finally:
            if name is not None:
                Path(name).unlink(missing_ok=True)


def validate(path: Path) -> dict:
    """Validate the complete bounded index and each payload before publication."""
    with path.open('rb') as stream:
        raw = stream.read(HEADER.size)
        if len(raw) != HEADER.size:
            raise ValueError('truncated header')
        magic, version, length = HEADER.unpack(raw)
        if magic != MAGIC or version != 1 or length > MAX_INDEX:
            raise ValueError('unsupported package header')
        encoded = stream.read(length)
        if len(encoded) != length:
            raise ValueError('truncated index')
        index = json.loads(encoded.decode('utf-8'))
        if index.get('schema') != 'eve.texture-page-package' or index.get('version') != 1:
            raise ValueError('unsupported schema')
        for key in ('width', 'height', 'tile', 'mips'):
            if type(index.get(key)) is not int or index[key] <= 0:
                raise ValueError('invalid dimensions')
        tile, border = index['tile'], index.get('border')
        if type(border) is not int or not 4 <= tile <= 1024 or not 0 <= border < tile // 2:
            raise ValueError('invalid page geometry')
        if index['width'] % tile or index['height'] % tile:
            raise ValueError('mip-zero dimensions must be tile aligned')
        if index['width'] * index['height'] > 268435456:
            raise ValueError('source dimensions exceed limit')
        if any(index.get(k) != v for k, v in
               {'format': 'RGBA8', 'colorSpace': 'linear', 'addressMode': 'repeat', 'codec': 'none'}.items()):
            raise ValueError('unsupported encoding')
        if index.get('requiredFeatures') != []:
            raise ValueError('unsupported required feature')
        content = index.get('contentId')
        if not isinstance(content, str) or len(content) != 64 or any(c not in '0123456789abcdef' for c in content):
            raise ValueError('invalid content identity')
        if index.get('buildSettings') != {'filter': 'box', 'version': 1}:
            raise ValueError('unsupported build settings')
        pages = index.get('pages')
        if not isinstance(pages, list) or len(pages) > 131072:
            raise ValueError('page index exceeds budget')
        expected = []
        w, h, mip = index['width'], index['height'], 0
        while True:
            for y in range((h + tile - 1) // tile):
                for x in range((w + tile - 1) // tile):
                    if len(expected) >= len(pages):
                        raise ValueError('incomplete page index')
                    expected.append((mip, x, y))
            if (w, h) == (1, 1):
                break
            w, h, mip = max(1, w // 2), max(1, h // 2), mip + 1
        pages = index.get('pages')
        if not isinstance(pages, list) or len(pages) != len(expected) or index['mips'] != mip + 1:
            raise ValueError('incomplete page index')
        offset = 0
        page_bytes = (tile + 2 * border) ** 2 * 4
        for page, key in zip(pages, expected):
            if not isinstance(page, dict) or any(type(page.get(k)) is not int for k in ('mip', 'x', 'y', 'offset', 'length')):
                raise ValueError('invalid page index types')
            if tuple(page.get(k) for k in ('mip', 'x', 'y')) != key:
                raise ValueError('noncanonical page key')
            if page.get('offset') != offset or page.get('length') != page_bytes:
                raise ValueError('invalid payload range')
            payload = stream.read(page_bytes)
            if len(payload) != page_bytes or hashlib.sha256(payload).hexdigest() != page.get('sha256'):
                raise ValueError('corrupt page payload')
            offset += page_bytes
        if stream.read(1):
            raise ValueError('unexpected trailing payload')
        return index


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path)
    parser.add_argument('--tile', type=int, default=128)
    parser.add_argument('--border', type=int, default=2)
    args = parser.parse_args()
    cook(args.source, args.destination, args.tile, args.border)


if __name__ == '__main__':
    utf8_stdio.enable_utf8_stdio()
    main()
