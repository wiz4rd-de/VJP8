"""AC-L4.1 / L5.1 (branding part): "Roland", "JUPITER", "Jupiter-8" and "JP-8" (any case) never
appear in ui/src, plugin/ or the built plugin metadata (R-L5). The plugin build is found through
VJP8_BUILD_DIR (set by ctest); without a plugin build the metadata part reports itself as skipped."""
import os
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FORBIDDEN = re.compile(r"roland|jupiter|jp-8", re.IGNORECASE)


def scan(files):
    hits = []
    for f in files:
        try:
            data = f.read_bytes().decode("utf-8", "replace")
        except OSError:
            continue
        if FORBIDDEN.search(data):
            hits.append(str(f))
    return hits


def walk(base):
    return [Path(d) / n for d, _, names in os.walk(base) for n in names]


class Branding(unittest.TestCase):
    def test_AC_L5_1_sources(self):
        for sub in ("ui/src", "plugin"):
            base = ROOT / sub
            self.assertTrue(base.is_dir(), f"{sub} is missing")
            files = walk(base)
            self.assertGreater(len(files), 3, sub)
            self.assertEqual(scan(files), [], sub)

    def test_AC_L5_1_built_metadata(self):
        build = os.environ.get("VJP8_BUILD_DIR")
        arts = Path(build) / "plugin" / "VJP8_artefacts" if build else None
        if not arts or not arts.is_dir():
            self.skipTest("no plugin build in VJP8_BUILD_DIR")
        meta = [p for p in walk(arts) if p.name in ("Info.plist", "moduleinfo.json", "PkgInfo") or p.suffix == ".rsrc"]
        self.assertGreater(len(meta), 0, "no plugin metadata found")
        self.assertEqual(scan(meta), [])


if __name__ == "__main__":
    unittest.main()
