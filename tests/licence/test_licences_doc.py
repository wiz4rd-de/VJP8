"""AC-L4.1: docs/LICENSES.md lists every R-L4 entry."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def section(text, heading):
    m = re.search(r"^## " + re.escape(heading) + r"\s*$(.*?)(?=^## |\Z)", text, re.M | re.S)
    return m.group(1) if m else ""


class LicencesDoc(unittest.TestCase):
    def test_AC_L4_1_every_RL4_entry(self):
        text = (ROOT / "docs" / "LICENSES.md").read_text(encoding="utf-8")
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


if __name__ == "__main__":
    unittest.main()
