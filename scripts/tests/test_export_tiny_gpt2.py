"""Model-export token IDs and byte-level UTF-8 decoding contracts."""

from pathlib import Path
import io
import pickle
import struct
import sys
import tempfile
import types
import unittest
from unittest.mock import patch
import zipfile

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import export_tiny_gpt2 as exporter  # noqa: E402


class TokenExportTests(unittest.TestCase):
    def test_torch_storage_offset_and_noncontiguous_stride_are_preserved(self):
        torch = types.ModuleType("torch")
        utilities = types.ModuleType("torch._utils")
        torch.FloatStorage = type("FloatStorage", (), {"__module__": "torch"})

        def rebuild(*args):
            raise AssertionError("fixture constructor must not execute")

        rebuild.__module__ = "torch._utils"
        rebuild.__name__ = rebuild.__qualname__ = "_rebuild_tensor_v2"
        utilities._rebuild_tensor_v2 = rebuild
        storage = object()

        class Tensor:
            def __reduce__(self):
                return rebuild, (storage, 1, (3, 2), (1, 3), False, {})

        class Pickler(pickle.Pickler):
            def persistent_id(self, value):
                if value is storage:
                    return "storage", torch.FloatStorage, "0", "cpu", 7
                return None

        metadata = io.BytesIO()
        with patch.dict(sys.modules, {"torch": torch, "torch._utils": utilities}):
            Pickler(metadata, protocol=2).dump({"weight": Tensor()})
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "weights.bin"
            with zipfile.ZipFile(path, "w") as bundle:
                bundle.writestr("model/data.pkl", metadata.getvalue())
                bundle.writestr("model/data/0", struct.pack("<7f", -99, 0, 1, 2, 3, 4, 5))
            tensors = exporter.load_torch_bin(path)
            np.testing.assert_array_equal(tensors["weight"], [[0, 3], [1, 4], [2, 5]])

    def test_multibyte_character_can_span_multiple_token_ids(self):
        alphabet = exporter.bytes_to_unicode()
        encoded = [alphabet[value] for value in "你".encode("utf-8")]
        vocab = {token: index for index, token in enumerate(encoded)}
        self.assertEqual(exporter.decode_ids([0, 1, 2], vocab), "你")
        with self.assertRaises(ValueError):
            exporter.decode_ids([-1], vocab)

    def test_table_is_written_in_id_order_and_invalid_ids_preserve_output(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "tokens.bin"
            exporter.write_token_table({"b": 1, "a": 0}, path)
            expected = struct.pack("<ii", 2, 1) + b"a" + struct.pack("<i", 1) + b"b"
            self.assertEqual(path.read_bytes(), expected)
            for vocab in ({"a": 1}, {"a": 0, "b": 0}, {"a": -1}):
                with self.subTest(vocab=vocab), self.assertRaises(ValueError):
                    exporter.write_token_table(vocab, path)
                self.assertEqual(path.read_bytes(), expected)


if __name__ == "__main__":
    unittest.main()
