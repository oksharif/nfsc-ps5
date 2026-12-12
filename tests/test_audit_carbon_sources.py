import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audit_carbon_sources import PINNED_COMMIT, audit

class CarbonAuditTests(unittest.TestCase):
    def make_checkout(self, root: Path) -> None:
        for rel in (
            "src/main.c", "src/recomp_manual.c", "tools/regen.sh",
            "xboxrecomp/CMakeLists.txt", "xboxrecomp/LICENSE",
            "xboxrecomp/NOTICE", "xboxrecomp/src/platform/xbox_winnt.h",
            "xboxrecomp/src/platform/win32_compat.c",
            "xboxrecomp/src/apu/apu_core.c",
        ):
            path = root / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("test", encoding="utf-8")

    def test_classifies_without_copying_source(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self.make_checkout(root)
            result = audit(root)
            self.assertEqual(result["expected_upstream_commit"], PINNED_COMMIT)
            self.assertEqual(result["result"], "audit_only_no_source_reuse_authorized")
            self.assertIn("xboxrecomp/src/platform/xbox_winnt.h",
                          result["groups"]["portable_headers_candidate_only"])
            self.assertIn("xboxrecomp/src/apu/apu_core.c",
                          result["groups"]["audio_runtime_audit_and_device_replace"])
            self.assertIsNone(result["licensing"]["repository_root_license_found"])

    def test_missing_notice_fails_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self.make_checkout(root)
            (root / "xboxrecomp/NOTICE").unlink()
            result = audit(root)
            self.assertEqual(result["result"], "incomplete")

if __name__ == "__main__":
    unittest.main()
