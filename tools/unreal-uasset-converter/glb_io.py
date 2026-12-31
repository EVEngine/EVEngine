"""Shared GLB v2 container codec for the offline Unreal conversion tools."""
from __future__ import annotations

import json
from pathlib import Path
import struct


def read_glb(path: Path) -> tuple[dict, bytes]:
    encoded = path.read_bytes()
    if len(encoded) < 20:
        raise ValueError(f'{path.name}: truncated GLB header')
    magic, version, total = struct.unpack_from('<4sII', encoded)
    if magic != b'glTF' or version != 2 or total != len(encoded):
        raise ValueError(f'{path.name}: invalid GLB version or length')
    offset = 12
    json_end = None
    while offset < len(encoded):
        if len(encoded) - offset < 8:
            raise ValueError(f'{path.name}: truncated GLB chunk header')
        size, kind = struct.unpack_from('<I4s', encoded, offset)
        end = offset + 8 + size
        if size % 4 or end > len(encoded):
            raise ValueError(f'{path.name}: invalid GLB chunk length')
        if offset == 12:
            if kind != b'JSON':
                raise ValueError(f'{path.name}: first GLB chunk must be JSON')
            json_end = end
        elif kind == b'JSON':
            raise ValueError(f'{path.name}: duplicate GLB JSON chunk')
        offset = end
    document = json.loads(encoded[20:json_end].decode('utf-8').rstrip('\0 \t\r\n'))
    if not isinstance(document, dict):
        raise ValueError(f'{path.name}: GLB JSON root must be an object')
    return document, encoded[json_end:]


def encode_glb(document: dict, remaining_chunks: bytes) -> bytes:
    payload = json.dumps(document, ensure_ascii=False, allow_nan=False,
                         separators=(',', ':')).encode('utf-8')
    payload += b' ' * (-len(payload) % 4)
    total = 20 + len(payload) + len(remaining_chunks)
    return (struct.pack('<4sII', b'glTF', 2, total)
            + struct.pack('<I4s', len(payload), b'JSON') + payload + remaining_chunks)
