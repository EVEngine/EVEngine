"""Frame-sequence I/O helpers.

NormalCrafter's reference implementation consumes a *video* file.  For game
assets the inputs are usually *PNG sequence frames* (sprites / flipbook / VFX),
so this module bridges the two:

* a directory of PNG frames  -> a temporary mp4 (then cleaned up)
* the output normal video    -> a directory of normal PNG frames

OpenCV encodes the supplied ordered PNG list without assuming contiguous file
names. Video decoding prefers ffmpeg when it is available.
"""

from __future__ import annotations

import os
import re
import subprocess
import tempfile
from typing import List, Optional, Tuple


_FRAME_RE = re.compile(r".*?(\d+)\.png$", re.IGNORECASE)

VIDEO_EXTS = (".mp4", ".mov", ".avi", ".webm", ".mkv", ".m4v")


def is_video(path: str) -> bool:
    return os.path.splitext(path)[1].lower() in VIDEO_EXTS


def _ffmpeg_available() -> bool:
    try:
        subprocess.run(
            ["ffmpeg", "-version"],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
        return True
    except FileNotFoundError:
        return False


def list_frame_paths(folder: str) -> List[str]:
    """Return PNG frame paths sorted by the numeric part of their filename."""
    entries = []
    for name in os.listdir(folder):
        m = _FRAME_RE.match(name)
        if m:
            entries.append((int(m.group(1)), name))
    entries.sort(key=lambda t: t[0])
    return [os.path.join(folder, name) for _, name in entries]


def frames_to_video(frame_paths: List[str], fps: int, out_mp4: str) -> None:
    """Encode an ordered list of PNG frames into an mp4 at the given FPS."""
    if not frame_paths:
        raise ValueError("empty frame sequence")
    if fps <= 0:
        raise ValueError("frame rate must be positive")
    import cv2

    frame = cv2.imread(frame_paths[0])
    if frame is None:
        raise ValueError(f"unable to read frame: {frame_paths[0]}")
    h, w = frame.shape[:2]
    if w % 2 or h % 2:
        raise ValueError("MP4 encoding requires even frame dimensions; refusing to crop pixels")
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(out_mp4))) as temporary:
        candidate = os.path.join(temporary, "frames.mp4")
        writer = cv2.VideoWriter(candidate, cv2.VideoWriter_fourcc(*"mp4v"), float(fps), (w, h))
        try:
            if not writer.isOpened():
                raise RuntimeError("unable to open MP4 encoder")
            for p in frame_paths:
                frame = cv2.imread(p)
                if frame is None or frame.shape[:2] != (h, w):
                    raise ValueError(f"unreadable frame or inconsistent dimensions: {p}")
                writer.write(frame)
        finally:
            writer.release()
        os.replace(candidate, out_mp4)


def video_to_frames(video_path: str, out_folder: str, ext: str = "png") -> List[str]:
    """Decode every frame of a video into `<out_folder>/frame_%06d.<ext>`."""
    os.makedirs(out_folder, exist_ok=True)
    if _ffmpeg_available():
        import ffmpy  # type: ignore

        out_pattern = os.path.join(out_folder, "frame_%06d." + ext)
        ffmpy.FFmpeg(
            inputs={video_path: None},
            outputs={out_pattern: ["-y", "-vsync", "0"]},
        ).run()
    else:
        import cv2

        cap = cv2.VideoCapture(video_path)
        idx = 1
        while True:
            ok, frame = cap.read()
            if not ok:
                break
            cv2.imwrite(os.path.join(out_folder, f"frame_{idx:06d}.{ext}"), frame)
            idx += 1
        cap.release()
    return list_frame_paths(out_folder)


def read_fps(video_path: str) -> int:
    """Read FPS of a video.  Falls back to a default on failure."""
    try:
        import cv2

        cap = cv2.VideoCapture(video_path)
        fps = cap.get(cv2.CAP_PROP_FPS)
        cap.release()
        if fps and fps > 0:
            return int(round(fps))
    except Exception:
        pass
    return 30


def _frame_number(path: str) -> str:
    m = _FRAME_RE.match(os.path.basename(path))
    return m.group(1) if m else "1"


def probe_sequence(folder: str) -> Tuple[int, int, Optional[Tuple[int, int]]]:
    """Return (frame_count, fps_guess, (h, w)) for a PNG frame folder."""
    paths = list_frame_paths(folder)
    if not paths:
        return 0, 30, None
    try:
        import cv2

        img = cv2.imread(paths[0])
        h, w = img.shape[:2]
    except Exception:
        h = w = None
    return len(paths), 30, (h, w) if h else None
