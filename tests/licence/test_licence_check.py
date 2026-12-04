"""AC-L1.1: the licence check passes on the repo, and fails when a test plants
the GNU GPL title (joined at run time, R-L3) in a first-party file."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHECK = ROOT / "tools" / "licence_check.py"


def run(root):
    return subprocess.run([sys.executable, str(CHECK), str(root)], capture_output=True, text=True)


class LicenceCheck(unittest.TestCase):
    def test_AC_L1_1_passes_on_repo(self):
        r = run(ROOT)
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_AC_L1_1_fails_on_planted_title(self):
        title = " ".join(["G" + "NU", "General", "Public", "License"])
        affero = " ".join(["G" + "NU", "Aff" + "ero", "General", "Public", "License"])
        for planted in (title, affero):
            with tempfile.TemporaryDirectory() as tmp:
                tmp = Path(tmp)
                subprocess.run(["git", "init", "-q"], cwd=tmp, check=True)
                (tmp / "core").mkdir()
                (tmp / "core" / "x.cpp").write_text("// licensed under the " + planted + "\n")
                (tmp / "docs").mkdir()
                (tmp / "docs" / "ok.md").write_text(planted + "\n")
                subprocess.run(["git", "add", "-A"], cwd=tmp, check=True)
                r = run(tmp)
                self.assertNotEqual(r.returncode, 0)
                self.assertIn("core/x.cpp", r.stderr)
                self.assertNotIn("docs/ok.md", r.stderr)


if __name__ == "__main__":
    unittest.main()
