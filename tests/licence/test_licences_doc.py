"""AC-L4.1 / L5.1: docs/LICENSES.md lists every R-L4 entry, and the forbidden
names of R-L5 never appear in ui/src, plugin/ or the built plugin metadata."""
import os
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def section(text, heading):
    m = re.search(r"^## " + re.escape(heading) + r"\s*$(.*?)(?=^## |\Z)", text, re.M | re.S)
    return m.group(1) if m else ""


class LicencesDoc(unittest.TestCase):
    def test_AC_L4_1_every_RL4_entry(self):
        text = (ROOT / "docs" / "LICENSES.md").read_text()
        shipped = section(text, "Shipped components")
        tools = section(text, "Build and test tools (not shipped)")
        self.assertTrue(shipped and tools, "shipped components and build/test tools are separate sections")
        rows = {r.split("|")[1].strip(): r for r in shipped.splitlines() if r.startswith("| ") and "---" not in r}

        def row(name):
            for key, r in rows.items():
                if key.startswith(name):
                    return r
            self.fail(f"{name} missing from shipped components")

        self.assertIn("Starter", row("JUCE"))
        self.assertIn("MIT", row("VST3 SDK"))
        self.assertIn("MIT", row("Svelte"))
        self.assertIn("Open Font License", row("Barlow Condensed"))
        self.assertIn("Open Font License", row("Oswald"))
        for tool in ("Catch2", "Vite", "Vitest", "Playwright", "pluginval"):
            self.assertIn(tool, tools)


FORBIDDEN = re.compile(r"roland|jupiter|jp-8", re.IGNORECASE)


def scan(paths):
    hits = []
    for base in paths:
        if not base.exists():
            continue
        files = [base] if base.is_file() else [Path(d) / f for d, _, fs in os.walk(base) for f in fs]
        for f in files:
            if "node_modules" in f.parts:
                continue
            try:
                data = f.read_bytes().decode("utf-8", "replace")
            except OSError:
                continue
            if FORBIDDEN.search(data):
                hits.append(str(f.relative_to(ROOT)))
    return hits


class Branding(unittest.TestCase):
    def test_AC_L5_1_no_forbidden_names(self):
        targets = [ROOT / "ui" / "src", ROOT / "plugin"]
        # Built plugin metadata, where a build exists (Info.plist, moduleinfo.json, ...).
        for build in ROOT.glob("build*/plugin/VJP8_artefacts"):
            targets += [p for p in build.rglob("*") if p.name in ("Info.plist", "moduleinfo.json", "PkgInfo")]
        self.assertEqual(scan(targets), [])


if __name__ == "__main__":
    unittest.main()
