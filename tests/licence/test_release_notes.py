"""D-112: tools/ci/release_notes.sh prints CHANGELOG.md's section for a version as the GitHub
release notes, and fails for a version without a dated section."""
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools" / "ci" / "release_notes.sh"

SAMPLE = """# Changelog

Intro.

## 0.3.0 (unreleased, on `develop`)

- Not yet.

## 0.2.0 (January 2, 2027)

**Summary.**

### Changed

- One.

## 0.1.0 (December 5, 2026)

- First.
"""


# The script runs only on CI's Ubuntu runners (tag job, Release workflow). On Windows, "bash" may be
# WSL's, which cannot read Windows paths, so the tests that call it are skipped there.
ON_WINDOWS = os.name == "nt"


def run(version, changelog=None):
    env = dict(os.environ)
    if changelog is not None:
        env["VJP8_CHANGELOG"] = str(changelog)
    args = ["bash", str(SCRIPT)] + ([version] if version else [])
    return subprocess.run(args, env=env, capture_output=True, text=True)


class ReleaseNotes(unittest.TestCase):
    def setUp(self):
        if ON_WINDOWS and self._testMethodName != "test_repository_changelog_has_the_current_version":
            self.skipTest("release_notes.sh runs only on Linux CI")
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.changelog = Path(tmp.name) / "CHANGELOG.md"
        self.changelog.write_text(SAMPLE, encoding="utf-8")

    def test_section_without_heading(self):
        r = run("0.2.0", self.changelog)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(r.stdout, "**Summary.**\n\n### Changed\n\n- One.\n")

    def test_last_section(self):
        r = run("0.1.0", self.changelog)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(r.stdout, "- First.\n")

    def test_unreleased_section_fails(self):
        r = run("0.3.0", self.changelog)
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("unreleased", r.stderr)

    def test_missing_section_fails(self):
        for version in ("0.4.0", "0.2", "0.1.0.1"):
            self.assertNotEqual(run(version, self.changelog).returncode, 0, version)

    def test_repository_changelog_has_the_current_version(self):
        """CHANGELOG.md has a dated section for VERSION, unless develop is ahead of the last release
        (then the release pull request adds it, and CI's tag job checks it there)."""
        version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
        text = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
        self.assertIn(f"## {version} (", text)
        heading = next(l for l in text.splitlines() if l.startswith(f"## {version} ("))
        if "unreleased" not in heading and not ON_WINDOWS:
            r = run(version)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertTrue(r.stdout.strip())


if __name__ == "__main__":
    unittest.main()
