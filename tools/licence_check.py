#!/usr/bin/env python3
"""Licence check (SPEC R-L3).

Fails if any git-tracked first-party file contains the full title of the GPL or
of the AGPL: see PATTERNS below for the exact phrases. Excluded: the JUCE submodule, docs/, SPEC.md,
KICKOFF.md and vendored third-party sources under third_party/.

The titles are only named here in pieces joined at run time, so that this file
does not trip the check itself.
"""
import re
import subprocess
import sys
from pathlib import Path

GNU = "G" + "NU"
GPL_PHRASE = " ".join(["General", "Public", "License"])
AFFERO = "Aff" + "ero"

# The licence prefix, an optional "Lesser"/"Library", then the three title words;
# or the prefix directly followed by the AGPL word.
PATTERNS = [
    re.compile(GNU + r"\W+(?:(?:Lesser|Library)\W+)?" + GPL_PHRASE.replace(" ", r"\W+"), re.IGNORECASE),
    re.compile(GNU + r"\W+" + AFFERO, re.IGNORECASE),
]

EXCLUDED_PREFIXES = ("third_party/", "docs/")
EXCLUDED_FILES = {"SPEC.md", "KICKOFF.md"}


def tracked_files(root: Path):
    out = subprocess.run(["git", "ls-files", "-z"], cwd=root, check=True, capture_output=True).stdout
    for name in out.decode("utf-8", "replace").split("\0"):
        if name:
            yield name


def check(root: Path):
    hits = []
    for name in tracked_files(root):
        if name in EXCLUDED_FILES or name.startswith(EXCLUDED_PREFIXES):
            continue
        path = root / name
        if not path.is_file():
            continue
        try:
            text = path.read_bytes().decode("utf-8", "replace")
        except OSError:
            continue
        for pat in PATTERNS:
            if pat.search(text):
                hits.append(name)
                break
    return hits


def main():
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent
    hits = check(root)
    if hits:
        for h in hits:
            print(f"licence check: forbidden licence title in {h}", file=sys.stderr)
        return 1
    print("licence check: passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
