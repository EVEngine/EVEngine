import os
import tempfile

import numpy as np
import pytest

from normal_crafter.frames import (
    _frame_number,
    is_video,
    list_frame_paths,
    probe_sequence,
    frames_to_video,
)


def _make_frame_dir(root, count=4, prefix="frame_%06d"):
    folder = os.path.join(root, "frames")
    os.makedirs(folder, exist_ok=True)
    import cv2

    for i in range(1, count + 1):
        path = os.path.join(folder, prefix % i + ".png")
        assert cv2.imwrite(path, np.ones((8, 8, 3), dtype=np.uint8) * i * 40)
    return folder


def test_is_video():
    assert is_video("a.mp4")
    assert is_video("b.MOV")
    assert not is_video("frame_0001.png")
    assert not is_video("dir")


def test_list_frame_paths_sorted():
    with tempfile.TemporaryDirectory() as root:
        folder = _make_frame_dir(root)
        paths = list_frame_paths(folder)
        assert len(paths) == 4
        bases = [os.path.basename(p) for p in paths]
        assert bases == sorted(bases)
        assert "frame_000001.png" in bases


def test_frame_number():
    assert _frame_number("frame_0007.png") == "0007"
    assert _frame_number("shot12.png") == "12"


def test_probe_sequence():
    with tempfile.TemporaryDirectory() as root:
        folder = _make_frame_dir(root)
        count, fps, _shape = probe_sequence(folder)
        assert count == 4
        assert fps == 30


def test_encoding_preserves_explicit_gapped_frame_order(tmp_path):
    import cv2
    paths = []
    for name, value in (("shot_12.png", 30), ("shot_3.png", 210), ("shot_97.png", 100)):
        path = tmp_path / name
        assert cv2.imwrite(str(path), np.full((16, 16, 3), value, dtype=np.uint8))
        paths.append(str(path))
    output = tmp_path / "frames.mp4"
    frames_to_video(paths, 15, str(output))
    capture = cv2.VideoCapture(str(output))
    values = []
    try:
        while True:
            ok, frame = capture.read()
            if not ok:
                break
            values.append(float(frame.mean()))
    finally:
        capture.release()
    assert len(values) == 3
    assert values == pytest.approx([30, 210, 100], abs=8)


def test_bad_later_frame_keeps_previous_video(tmp_path):
    import cv2
    valid = tmp_path / "frame_1.png"
    invalid = tmp_path / "frame_2.png"
    assert cv2.imwrite(str(valid), np.zeros((16, 16, 3), dtype=np.uint8))
    invalid.write_bytes(b"broken image")
    output = tmp_path / "frames.mp4"
    output.write_bytes(b"previous output")
    with pytest.raises(ValueError, match="unreadable frame"):
        frames_to_video([str(valid), str(invalid)], 15, str(output))
    assert output.read_bytes() == b"previous output"

def test_odd_dimensions_rejected_without_replacing_output(tmp_path):
    import cv2

    source = tmp_path / "frame_1.png"
    assert cv2.imwrite(str(source), np.zeros((17, 19, 3), dtype=np.uint8))
    output = tmp_path / "existing.mp4"
    output.write_bytes(b"previous video")
    with pytest.raises(ValueError, match="even frame dimensions"):
        frames_to_video([str(source)], 15, str(output))
    assert output.read_bytes() == b"previous video"
