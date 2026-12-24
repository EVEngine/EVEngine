"""Shared ASCII STL conversion for the repository's SCAD example bakers."""

from contextlib import contextmanager
import math
import os
from pathlib import Path
import tempfile


def read_vertices(path: Path) -> list[tuple[float, float, float]]:
    """Read STL millimetres/Z-up into engine metres/Y-up coordinates."""
    vertices = []
    for line in path.read_text(encoding="utf-8").splitlines():
        fields = line.split()
        if fields and fields[0] == "vertex":
            x, y, z = map(float, fields[1:])
            vertices.append((x / 1000, z / 1000, -y / 1000))
    if not vertices or len(vertices) % 3:
        raise ValueError(f"{path}: invalid triangle stream")
    if any(not math.isfinite(value) for vertex in vertices for value in vertex):
        raise ValueError(f"{path}: non-finite vertex")
    return vertices


def write_obj(path: Path, vertices, source_name: str) -> None:
    """Publish a complete flat-normal OBJ; failure preserves the previous file."""
    if not vertices or len(vertices) % 3:
        raise ValueError(f"{path}: invalid triangle stream")
    if any(len(vertex) != 3 or any(not math.isfinite(v) for v in vertex) for vertex in vertices):
        raise ValueError(f"{path}: invalid vertex")
    with staged_text(path) as out:
        out.write(f"# Generated from {source_name}; metres, Y-up\ns off\n")
        for vertex in vertices:
            out.write("v %.7g %.7g %.7g\n" % tuple(vertex))
        for i in range(0, len(vertices), 3):
            a, b, c = vertices[i:i + 3]
            u = [b[j] - a[j] for j in range(3)]
            v = [c[j] - a[j] for j in range(3)]
            normal = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
            length = math.hypot(*normal)
            if not math.isfinite(length) or length <= 1e-12:
                raise ValueError(f"{path}: degenerate triangle {i // 3}")
            out.write("vn %.9g %.9g %.9g\n" % tuple(n / length for n in normal))
        for i in range(0, len(vertices), 3):
            n = i // 3 + 1
            out.write(f"f {i + 1}//{n} {i + 2}//{n} {i + 3}//{n}\n")


@contextmanager
def staged_text(path: Path):
    """Stage UTF-8 text beside its destination and atomically publish on success."""
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w", encoding="utf-8", dir=path.parent, prefix=f".{path.name}.", delete=False
        ) as out:
            temporary = Path(out.name)
            yield out
        os.replace(temporary, path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
