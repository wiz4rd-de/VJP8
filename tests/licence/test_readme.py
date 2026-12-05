"""AC-B1 (the part that runs without a build): every command README.md documents refers to something
that exists. The commands themselves run in CI on macOS, Windows, Ubuntu and with emcc (SPEC §15.1)."""
import json
import os
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def commands():
    text = (ROOT / "README.md").read_text()
    for block in re.findall(r"```sh\n(.*?)```", text, re.S):
        for line in block.splitlines():
            line = line.split("#", 1)[0].strip()
            if line:
                yield line


class Readme(unittest.TestCase):
    def test_AC_B1_readme_commands_refer_to_existing_files_options_and_scripts(self):
        cmds = list(commands())
        self.assertTrue(any(c.startswith("cmake --build") for c in cmds))
        options = set(re.findall(r"option\((VJP8_\w+)", (ROOT / "CMakeLists.txt").read_text()))
        self.assertEqual(options, {"VJP8_BUILD_PLUGIN", "VJP8_BUILD_WEB", "VJP8_BUILD_TESTS"})  # SPEC §15.1
        scripts = {
            "": json.loads((ROOT / "package.json").read_text())["scripts"],
            "ui": json.loads((ROOT / "ui" / "package.json").read_text())["scripts"],
        }
        targets = set()
        for f in [*ROOT.glob("*/CMakeLists.txt"), *ROOT.glob("tools/*/CMakeLists.txt")]:
            targets |= set(re.findall(r"add_executable\((\w+)", f.read_text()))
        for c in cmds:
            with self.subTest(command=c):
                words = c.split()
                for opt in re.findall(r"-D(VJP8_\w+)=", c):
                    self.assertIn(opt, options)
                first = words[0]
                if first in ("python3",):
                    first = words[1]
                if "/" in first and not first.startswith("<"):
                    path = ROOT / first
                    self.assertTrue(path.is_file(), f"{first} does not exist")
                    if words[0] != "python3":
                        self.assertTrue(os.access(path, os.X_OK), f"{first} is not executable")
                if first == "npm":
                    prefix = words[words.index("--prefix") + 1] if "--prefix" in words else ""
                    rest = [w for i, w in enumerate(words[1:], 1) if w != "--prefix" and words[i - 1] != "--prefix"]
                    if rest[0] == "run":
                        self.assertIn(rest[1], scripts[prefix], f"no npm script {rest[1]} in {prefix or '.'}")
                    elif rest[0] == "test":
                        self.assertIn("test", scripts[prefix])
                if "--target" in words:
                    self.assertIn(words[words.index("--target") + 1], targets)


if __name__ == "__main__":
    unittest.main()
