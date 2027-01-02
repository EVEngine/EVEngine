"""Thin CPU client for the NormalCrafter GPU server.

Handles all frame <-> video bridging and PNG I/O on the artist's machine; the
heavy GPU inference stays on the server.  The client:

1. encodes a PNG frame directory into a temp mp4 (or reuses a video input),
2. POSTs it to `/v1/normal-crafter`,
3. unpacks the returned ZIP of normal-map PNGs into the output directory.
"""

from __future__ import annotations

import io
import os
import re
import tempfile
import zipfile
from contextlib import nullcontext
from typing import Optional, Tuple

import requests

from .frames import frames_to_video, is_video, list_frame_paths, probe_sequence, read_fps


class NormalCrafterClient:
    def __init__(self, base_url: str, timeout: float = 1800.0) -> None:
        self.base_url = base_url.rstrip("/")
        self.timeout = timeout

    def health(self) -> bool:
        try:
            r = requests.get(f"{self.base_url}/health", timeout=30)
            return r.status_code == 200 and r.json().get("status") == "ok"
        except requests.RequestException:
            return False

    def infer(
        self,
        video_path: str,
        max_res: int = 1024,
        target_fps: int = 0,
        window_size: int = 14,
        time_step_size: int = 10,
        decode_chunk_size: int = 7,
        seed: int = 42,
    ) -> bytes:
        """POST a video and return the normal PNGs packed in a ZIP (bytes)."""
        with open(video_path, "rb") as fh:
            files = {"file": (os.path.basename(video_path), fh, "video/mp4")}
            data = {
                "max_res": str(max_res),
                "target_fps": str(target_fps),
                "window_size": str(window_size),
                "time_step_size": str(time_step_size),
                "decode_chunk_size": str(decode_chunk_size),
                "seed": str(seed),
            }
            r = requests.post(
                f"{self.base_url}/v1/normal-crafter",
                files=files, data=data, timeout=self.timeout)
        if r.status_code != 200:
            raise RuntimeError(
                f"server error {r.status_code}: {r.text[:500]}")
        return r.content


def unpack_normal_zip(payload: bytes, output_dir: str) -> int:
    """Extract a NormalCrafter ZIP of normal PNGs into `output_dir`.

    Returns the number of frames written.
    """
    import cv2
    import numpy as np

    frames = []
    dimensions = None
    with zipfile.ZipFile(io.BytesIO(payload)) as zf:
        members = sorted(zf.infolist(), key=lambda item: item.filename)
        names = [item.filename for item in members]
        if not names or len(set(names)) != len(names):
            raise ValueError("empty normal archive or duplicate frame names")
        for item in members:
            if not re.fullmatch(r"frame_[0-9]{6}\.png", item.filename):
                raise ValueError(f"invalid normal frame name: {item.filename}")
            data = zf.read(item)
            frame = cv2.imdecode(np.frombuffer(data, dtype=np.uint8), cv2.IMREAD_COLOR)
            if frame is None:
                raise ValueError(f"unreadable normal frame: {item.filename}")
            if dimensions is None:
                dimensions = frame.shape[:2]
            elif frame.shape[:2] != dimensions:
                raise ValueError("inconsistent normal frame dimensions")
            frames.append((item.filename, data))
    os.makedirs(output_dir, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output_dir) as staging:
        for name, data in frames:
            with open(os.path.join(staging, name), "wb") as fh:
                fh.write(data)
        for name, _ in frames:
            os.replace(os.path.join(staging, name), os.path.join(output_dir, name))
    return len(frames)


def run_client(
    base_url: str,
    input_path: str,
    output_dir: str,
    max_res: int = 1024,
    target_fps: int = 0,
    window_size: int = 14,
    time_step_size: int = 10,
    decode_chunk_size: int = 7,
    seed: int = 42,
    fps: int = 15,
    output_video: Optional[str] = None,
) -> Tuple[int, int, int]:
    """Bridging entry point used by the CLI.

    Returns (num_normal_frames, width, height).
    """
    was_dir = os.path.isdir(input_path)
    if was_dir:
        frame_paths = list_frame_paths(input_path)
        if not frame_paths:
            raise ValueError(f"no PNG frames found in {input_path}")
        eff_fps = target_fps if target_fps > 0 else fps
    else:
        if not is_video(input_path):
            raise ValueError(f"input is not a video or PNG dir: {input_path}")
        video_path = input_path
        eff_fps = target_fps if target_fps > 0 else read_fps(video_path)

    temporary = tempfile.TemporaryDirectory(prefix="normalcrafter_client_") if was_dir else nullcontext(None)
    with temporary as tmpdir:
        if was_dir:
            video_path = os.path.join(tmpdir, "input.mp4")
            frames_to_video(frame_paths, eff_fps, video_path)
        payload = NormalCrafterClient(base_url).infer(
            video_path, max_res=max_res, target_fps=target_fps,
            window_size=window_size, time_step_size=time_step_size,
            decode_chunk_size=decode_chunk_size, seed=seed)
        n_frames = unpack_normal_zip(payload, output_dir)
        if output_video:
            _pngs_to_video(output_dir, output_video, eff_fps)
        _, _, dimensions = probe_sequence(output_dir)
        if dimensions is None:
            raise ValueError("server returned no readable normal frames")
        height, width = dimensions
        return n_frames, width, height


def _pngs_to_video(folder: str, out_video: str, fps: int) -> None:
    paths = list_frame_paths(folder)
    if not paths:
        return
    frames_to_video(paths, fps, out_video)
