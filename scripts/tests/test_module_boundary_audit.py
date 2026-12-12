"""Evidence grading for the report-only module boundary audit."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import module_boundary_audit as audit  # noqa: E402


class BoundaryAuditTests(unittest.TestCase):
    def test_audit_scans_the_same_composed_manifest_as_the_build_gate(self):
        expected = {entry.name for entry in audit.check_module_manifest.parse_manifest()}
        actual = {module.name for module in audit.parse_manifests()}
        self.assertEqual(expected, actual)
        self.assertIn("graphics_raytracing", actual)

    def test_manifest_block_reader_keeps_quoted_values_and_true_core_root(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "engine/core (probe)#fixture").mkdir(parents=True)
            manifest = root / "manifest.cmake"
            manifest.write_text(
                'eve_declare_module (CORE NAME test_core LAYER -1 DIR "core (probe)#fixture"\n'
                '    OPTIONAL_DEPS timer audio # graphics\n'
                '    GROUP minimal)\n',
                encoding="utf-8",
            )
            with patch.object(audit, "SRC", root):
                [module] = audit.parse_manifests(manifest)
            self.assertEqual("test_core", module.name)
            self.assertEqual("-1", module.layer)
            self.assertEqual(["timer", "audio"], module.optional_deps)
            self.assertEqual(root / "engine/core (probe)#fixture", module.root)

    def test_nested_exclusions_skip_exact_module_roots_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            main = audit.Module("main", root=root / "main")
            facet = audit.Module("facet", root=root / "main/nested/facet")
            files = [
                root / "main/public.cpp",
                root / "main/nested/peer.cpp",
                root / "main/other/nested/public.cpp",
                root / "main/nested/facet/owned.cpp",
            ]
            for path in files:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("// fixture", encoding="utf-8")
            excludes = audit.nested_excludes([main, facet])
            with patch.object(audit, "REPO", root):
                self.assertEqual(set(files[:3]), {src.path for src in audit.load_sources(main, excludes["main"])})
                self.assertEqual({files[3]}, {src.path for src in audit.load_sources(facet, excludes["facet"])})

    def test_lexical_signals_ignore_comments_and_literals_but_preserve_raw_keys(self):
        source = audit.SourceFile(Path("probe.cpp"), "probe.cpp", r'''const char quote = '"'; // cap::query<IBogus>();
const char* regular = "Observer<bool> cap::query<IBogus>()";
const char* raw = R"test(
    struct IBogus { static constexpr auto capabilityName = "bogus"; };
    cap::detail::provideRaw("bogus", nullptr);
    SSQ_TABLE
)test";
struct IProbe { static constexpr auto capabilityName = "probe.key"; };
notcap::query<IBogus>();
cap::detail::queryRaw("probe.key");
cap::query<IBroken>();
''')
        module = audit.Module("probe")
        audit.collect_declarations(module, [source])
        audit.scan_module(module, [source], {"IProbe"}, {"probe.key": {"IProbe"}})
        self.assertEqual({"IProbe": "probe.key"}, module.capability_keys)
        self.assertEqual({"IProbe": ["probe.cpp"]}, module.consumes)
        self.assertEqual(["probe.cpp:11 query<IBroken>"], module.unresolved_caps)
        self.assertFalse(module.provides)
        self.assertFalse(module.observers)
        self.assertFalse(module.script_binds)

    def test_owned_registry_alias_and_direct_uses_count_only_admission_and_acquisition(self):
        source = audit.SourceFile(Path("probe.cpp"), "probe.cpp", """
using Registry = eve::cap::OwnedProviderRegistry<caps::IProbe>;
Registry::provide(id, provider);
cap::OwnedProviderRegistry<caps::IProbe>::acquire(id);
Registry::unload(handle);
cap::revoke<ITeardown>();
cap::removeListener<ITeardown>();
cap::detail::queryRaw("probe.id");
""")
        module = audit.Module("probe")
        audit.scan_module(module, [source], {"IProbe", "ITeardown"}, {"probe.id": {"IProbe"}})
        self.assertEqual({"IProbe": ["probe.cpp"]}, module.provides)
        self.assertEqual({"IProbe": ["probe.cpp", "probe.cpp"]}, module.consumes)
        self.assertFalse(module.unresolved_caps)

    def test_cost_annotation_cannot_leak_across_another_declaration(self):
        source = audit.SourceFile(Path("probe.h"), "probe.h", """class Probe {
public:
    /** @brief Expensive.
     * @cost Linear in returned size.
     */
    std::vector<int> covered();
    std::vector<int> missing();
};
""")
        self.assertEqual(["probe.h:7 missing"], audit.cost_candidates(source))

    def test_source_contracts_do_not_require_retired_catalogue(self):
        module = audit.Module("probe", root=audit.REPO / "src")
        module.links = ["probe.cpp:1 registerLinkKind"]
        module.ecs = ["probe.cpp:2 ProbeSystemContract"]
        module.optional_deps = ["audio"]
        findings = dict(audit.findings(module, {}))
        self.assertEqual({"E3-LINK", "E3-ECS", "E2-OPT"}, set(findings))
        self.assertNotIn("catalogue", " ".join(findings.values()))
        self.assertEqual("UNVERIFIED", audit.finding_status("E2-OPT"))
        self.assertEqual("CANDIDATE", audit.finding_status("E3-LINK"))
        self.assertEqual("CANDIDATE", audit.finding_status("E3-ECS"))

    def test_missing_scan_edge_is_not_proof_of_dead_or_absent_capability(self):
        module = audit.Module("probe", root=audit.REPO / "src")
        module.declares["IPlugin"] = ["probe.h:1"]
        module.provides["IPlugin"] = ["probe.cpp:2"]
        matrix = {"IPlugin": {"provided_by": [], "consumed_by": [], "declared_by": ["probe"]}}
        findings = dict(audit.findings(module, matrix))
        for check_id in ("E2-ORPHAN", "E1-DEAD"):
            self.assertIn(check_id, findings)
            self.assertEqual("CANDIDATE", audit.finding_status(check_id))
        self.assertNotIn("恒缺席", findings["E2-ORPHAN"])

    def test_unresolved_source_root_is_a_mechanically_confirmed_failure(self):
        self.assertEqual([("B0", "manifest 声明了模块，但找不到对应源码目录")],
                         audit.findings(audit.Module("missing"), {}))
        self.assertEqual("FAIL", audit.finding_status("B0"))


if __name__ == "__main__":
    unittest.main()
