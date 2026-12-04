"""Stream sample assets to owned candidates before replacing installed files."""

from pathlib import Path
import shutil
import tempfile
import urllib.request


def fetch(url: str, path: str | Path, expected: int | None, *, user_agent: str) -> str:
    target = Path(path)
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.is_file():
        size = target.stat().st_size
        if (expected is not None and size == expected) or (expected is None and size > 0):
            return "cached"
    request = urllib.request.Request(url, headers={"User-Agent": user_agent})
    with tempfile.TemporaryDirectory(prefix=".asset-download-", dir=target.parent) as temporary:
        candidate = Path(temporary) / "download"
        with urllib.request.urlopen(request, timeout=180) as response, candidate.open("wb") as output:
            length = response.headers.get("Content-Length")
            shutil.copyfileobj(response, output, length=256 * 1024)
        size = candidate.stat().st_size
        if not size or (expected is not None and size != expected) or (length is not None and size != int(length)):
            raise ValueError(f"incomplete download: got {size}, expected {expected}, Content-Length={length}")
        candidate.replace(target)
    return "downloaded"
