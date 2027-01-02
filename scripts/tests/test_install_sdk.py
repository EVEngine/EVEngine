"""SDK install rules must ship the agent knowledge pack with the zip."""

from __future__ import annotations

import unittest
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


class InstallSdkAgentPackTests(unittest.TestCase):
    def test_install_rejects_missing_resolved_module_inventory(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "CMakeLists.txt").write_text(
                "cmake_minimum_required(VERSION 3.21)\nproject(SdkInventory NONE)\n"
                "set(EVENGINE_MAJOR_VERSION 1)\nset(EVENGINE_MINOR_VERSION 0)\n"
                "set(EVENGINE_PATCH_VERSION 0)\nset(EVENGINE_TP_INSTALL_PREFIX deps)\n"
                f'include("{(ROOT / "cmake/install_sdk.cmake").as_posix()}")\n',
                encoding="utf-8",
            )
            result = subprocess.run(["cmake", "-S", str(root), "-B", str(root / "build")],
                                    capture_output=True, encoding="utf-8", check=False)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("SDK install requires resolved EVE_ENABLED_MODULES", result.stderr)

    def test_install_sdk_ships_binding_catalog_and_skill(self) -> None:
        text = (ROOT / "cmake" / "install_sdk.cmake").read_text(encoding="utf-8")
        self.assertIn("share/eve/ai", text)
        self.assertIn("eve-api.json", text)
        self.assertIn("eve-api.d.ts", text)
        self.assertIn('.cursor/skills/"', text)
        self.assertIn("PATTERN \"SKILL.md\"", text)
        self.assertIn("cmake/sdk/llms.txt", text)
        self.assertIn("tools/eve-mcp", text)

    def test_sdk_llms_txt_points_at_installed_paths(self) -> None:
        text = (ROOT / "cmake" / "sdk" / "llms.txt").read_text(encoding="utf-8")
        self.assertIn("share/eve/ai/SKILL.md", text)
        self.assertIn("share/eve/ai/eve-api.json", text)
        self.assertIn(".cursor/skills/README.md", text)
        self.assertIn("eve-agent-loop", text)
        self.assertIn("eve_api_search", text)
        self.assertNotIn("docs/dev/", text)

    def test_paradigm_skills_exist_with_frontmatter(self) -> None:
        skills_root = ROOT / ".cursor" / "skills"
        expected = (
            "evescript",
            "eve-agent-loop",
            "eve-game-loop",
            "eve-arpg",
            "eve-rpg",
            "eve-rts",
            "eve-action-guide",
            "eve-verify-game",
            "eve-input-receipt",
            "eve-console-triage",
            "eve-binding-lookup",
            "eve-spec-lookup",
        )
        for name in expected:
            path = skills_root / name / "SKILL.md"
            self.assertTrue(path.is_file(), msg=f"missing {path}")
            text = path.read_text(encoding="utf-8")
            self.assertTrue(text.startswith("---\n"), msg=f"{path} needs YAML frontmatter")
            self.assertIn(f"name: {name}", text)
            self.assertIn("description:", text)
        readme = (skills_root / "README.md").read_text(encoding="utf-8")
        for name in expected:
            self.assertIn(name, readme)


if __name__ == "__main__":
    unittest.main()
