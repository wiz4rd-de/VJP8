"""AC-B1: the README's build and test commands are the ones CI runs on macOS, Windows, Ubuntu and
with emcc (SPEC §15.1). Every command line in README.md's shell blocks, except the few that only
make sense on a developer's machine, appears verbatim in a run step of .github/workflows/ci.yml,
and everything the commands name exists."""
import json
import os
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Interactive or developer-only lines: getting the code, the dev server, the hardware capture tool.
LOCAL_ONLY = ("git clone ", "cd ", "npm run web", "python3 tools/capture/", "cmake --build build --config Release --target vjp8_capture")


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def readme_commands():
    for block in re.findall(r"```sh\n(.*?)```", read("README.md"), re.S):
        for line in block.splitlines():
            line = " ".join(line.split("#", 1)[0].split())
            if line:
                yield line


def ci_commands():
    """The shell lines of every run step in ci.yml (single-line and block scalars)."""
    lines = read(".github/workflows/ci.yml").splitlines()
    out = []
    i = 0
    while i < len(lines):
        m = re.match(r"^(\s*)(?:- )?run:\s*(.*)$", lines[i])
        if m:
            indent, rest = len(m.group(1)), m.group(2).strip()
            if rest in ("|", ">"):
                i += 1
                while i < len(lines) and (not lines[i].strip() or len(lines[i]) - len(lines[i].lstrip()) > indent):
                    if lines[i].strip():
                        out.append(" ".join(lines[i].split()))
                    i += 1
                continue
            out.append(" ".join(rest.split()))
        i += 1
    return out


class Readme(unittest.TestCase):
    def test_AC_B1_readme_build_and_test_commands_are_the_ci_commands(self):
        ci = set(ci_commands())
        self.assertIn("cmake --build build --config Release --parallel 4", ci)
        checked = 0
        for c in readme_commands():
            if c.startswith(LOCAL_ONLY):
                continue
            checked += 1
            with self.subTest(command=c):
                self.assertIn(c, ci, "README command not run by CI")
        self.assertGreaterEqual(checked, 15)

    def test_AC_B1_readme_commands_refer_to_existing_files_options_and_scripts(self):
        options = set(re.findall(r"option\((VJP8_\w+)", read("CMakeLists.txt")))
        self.assertEqual(options, {"VJP8_BUILD_PLUGIN", "VJP8_BUILD_WEB", "VJP8_BUILD_TESTS"})  # SPEC §15.1
        scripts = {
            "": json.loads(read("package.json"))["scripts"],
            "ui": json.loads(read("ui/package.json"))["scripts"],
        }
        targets = set()
        for f in [*ROOT.glob("*/CMakeLists.txt"), *ROOT.glob("tools/*/CMakeLists.txt")]:
            targets |= set(re.findall(r"add_executable\((\w+)", f.read_text(encoding="utf-8")))
        for c in readme_commands():
            with self.subTest(command=c):
                words = c.split()
                for opt in re.findall(r"-D(VJP8_\w+)=", c):
                    self.assertIn(opt, options)
                for w in words:
                    if re.match(r"^(tools|web)/[\w./-]+\.(sh|py|mjs)$", w):
                        path = ROOT / w
                        self.assertTrue(path.is_file(), f"{w} does not exist")
                        if w.endswith(".sh"):
                            self.assertTrue(os.access(path, os.X_OK), f"{w} is not executable")
                if words[0] == "npm":
                    prefix = words[words.index("--prefix") + 1] if "--prefix" in words else ""
                    rest = [w for i, w in enumerate(words) if w != "--prefix" and words[i - 1] != "--prefix"][1:]
                    if rest[0] == "run":
                        self.assertIn(rest[1], scripts[prefix], f"no npm script {rest[1]} in {prefix or '.'}")
                    elif rest[0] == "test":
                        self.assertIn("test", scripts[prefix])
                if "--target" in words:
                    self.assertIn(words[words.index("--target") + 1], targets)


if __name__ == "__main__":
    unittest.main()
