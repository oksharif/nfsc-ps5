import json
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "package_native.py"


class NativePackageTests(unittest.TestCase):
    def test_stages_folder_zip_and_excludes_game_data(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            inputs = root / "inputs"
            inputs.mkdir()
            values = {
                "eboot.bin": b"test-native-binary-placeholder",
                "libc.prx": b"test-runtime-module-placeholder",
                "icon0.png": b"test-icon-placeholder",
                "README.txt": b"test-install-readme",
            }
            paths = {}
            for name, data in values.items():
                path = inputs / name
                path.write_bytes(data)
                paths[name] = path

            licenses = inputs / "licenses"
            licenses.mkdir()
            (licenses / "NOTICE.txt").write_text("Third-party notice\n")
            output = root / "dist"
            command = [
                sys.executable, str(SCRIPT),
                "--title-id", "PPSA12345",
                "--content-id", "UP9000-PPSA12345_00-NFSCPS5PORT00001",
                "--version", "01.000.000",
                "--eboot", str(paths["eboot.bin"]),
                "--libc-prx", str(paths["libc.prx"]),
                "--icon", str(paths["icon0.png"]),
                "--readme", str(paths["README.txt"]),
                "--licenses", str(licenses),
                "--output", str(output),
            ]
            subprocess.run(command, check=True, capture_output=True, text=True)

            app = output / "PPSA12345"
            self.assertTrue((app / "eboot.bin").is_file())
            self.assertTrue((app / "sce_module" / "libc.prx").is_file())
            param = json.loads((app / "sce_sys" / "param.json").read_text())
            self.assertEqual(param["titleId"], "PPSA12345")
            self.assertEqual(param["contentId"], "UP9000-PPSA12345_00-NFSCPS5PORT00001")

            archive = output / "PPSA12345-01.000.000.zip"
            with zipfile.ZipFile(archive) as zf:
                self.assertIsNone(zf.testzip())
                names = set(zf.namelist())
                self.assertIn("PPSA12345/eboot.bin", names)
                self.assertIn("PPSA12345/sce_sys/param.json", names)
                self.assertIn("PPSA12345/licenses/NOTICE.txt", names)
                self.assertFalse(any(name.lower().endswith((".iso", ".xbe")) for name in names))
                self.assertFalse(any("/game/" in name for name in names))

            receipt = json.loads((output / "PPSA12345-package-verification.json").read_text())
            self.assertFalse(receipt["game_data_included"])
            self.assertFalse(receipt["console_tested"])

    def test_rejects_mismatched_title_and_content_id(self):
        result = subprocess.run(
            [sys.executable, str(SCRIPT),
             "--title-id", "PPSA12345",
             "--content-id", "UP9000-PPSA54321_00-NFSCPS5PORT00001",
             "--eboot", "missing", "--libc-prx", "missing",
             "--icon", "missing", "--readme", "missing"],
            capture_output=True, text=True,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Content ID must match", result.stderr)


if __name__ == "__main__":
    unittest.main()
