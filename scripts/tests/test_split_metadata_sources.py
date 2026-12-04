"""Tests for build metadata and documentation split-file discovery."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import check_bindings  # noqa: E402
import check_module_manifest  # noqa: E402
import profile_matrix  # noqa: E402
from unittest.mock import patch


class SplitMetadataSourceTests(unittest.TestCase):
    def test_manifest_and_profile_share_comment_and_block_boundaries(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "manifest.cmake"
            path.write_text(
                '# L2\neve_declare_module(NAME fixture # NAME wrong CORE )\n'
                ' LAYER 2 DEPS common GROUP "3d" # ignored (\n)\n', encoding="utf-8")
            declaration, = check_module_manifest.parse_manifest(path)
            block, line, section = next(check_module_manifest.module_blocks(path))
            contract = profile_matrix._parse_contract(block)
            self.assertEqual((declaration.name, contract.name), ("fixture", "fixture"))
            self.assertFalse(declaration.core)
            self.assertFalse(contract.core)
            self.assertEqual((line, section), (2, (2,)))
            self.assertEqual(contract.deps, ("common",))
            self.assertEqual(contract.groups, ("3d",))
            path.write_text('eve_declare_module(NAME incomplete\n', encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "unterminated"):
                check_module_manifest.parse_manifest(path)

    def test_explicit_empty_contract_set_does_not_reload_repository(self):
        with patch.object(profile_matrix, "contracts", side_effect=AssertionError("unexpected reload")):
            self.assertEqual(profile_matrix.resolve("3d", []), ([], []))

    def test_manifest_fragments_follow_entrypoint_include_order(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            fragments = root / "module_manifest"
            fragments.mkdir()
            (fragments / "later.cmake").write_text(
                "# L2 -- later\neve_declare_module(NAME later LAYER 2)\n",
                encoding="utf-8",
            )
            (fragments / "earlier.cmake").write_text(
                "# L1 -- earlier\neve_declare_module(NAME earlier LAYER 1)\n",
                encoding="utf-8",
            )
            entrypoint = root / "module_manifest.cmake"
            entrypoint.write_text(
                "include(${CMAKE_CURRENT_LIST_DIR}/module_manifest/earlier.cmake)\n"
                "include(${CMAKE_CURRENT_LIST_DIR}/module_manifest/later.cmake)\n",
                encoding="utf-8",
            )

            declarations = check_module_manifest.parse_manifest(entrypoint)

            self.assertEqual(["earlier", "later"], [item.name for item in declarations])

    def test_module_doc_includes_topic_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            overview = root / "graphics.md"
            topics = root / "graphics"
            topics.mkdir()
            overview.write_text("overviewBinding()\n", encoding="utf-8")
            (topics / "effects.md").write_text("topicBinding()\n", encoding="utf-8")

            text = check_bindings.doc_text(overview)

            self.assertIn("overviewBinding()", text)
            self.assertIn("topicBinding()", text)


if __name__ == "__main__":
    unittest.main()
