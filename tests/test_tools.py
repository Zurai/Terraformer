#!/usr/bin/env python3
"""The tools have to fail when something is wrong, above all verify.py without seeds."""
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import changelog  # noqa: E402


class Verify(unittest.TestCase):
    def run_it(self, *python):
        with tempfile.TemporaryDirectory() as folder:
            rom = pathlib.Path(folder) / "empty.sfc"
            rom.write_bytes(bytes(0x400000))        # no game in it: it is never that far
            return subprocess.run([sys.executable, *python, str(ROOT / "tools/rando/verify.py"), str(rom)],
                                  input="", capture_output=True, text=True)

    def test_no_seeds_is_an_error(self):
        self.assertNotEqual(self.run_it().returncode, 0)

    def test_refuses_to_run_without_asserts(self):
        done = self.run_it("-O")
        self.assertNotEqual(done.returncode, 0)
        self.assertIn("-O", done.stderr + done.stdout)


class Flags(unittest.TestCase):
    """data/flags.txt: terra_state.c skips or cuts what does not fit."""
    def test_names(self):
        page = (ROOT / "docs/flags.md").read_text(encoding="utf-8")
        last = -1
        for line in (ROOT / "data/flags.txt").read_text(encoding="utf-8").splitlines():
            if line.startswith("#"):
                continue
            with self.subTest(line=line):
                number, group, name = line.split("\t")
                self.assertGreater(int(number, 16), last, "sorted, and none twice")
                self.assertLess(int(number, 16), 0x840)
                self.assertTrue(0 < len(group.encode()) < 32 and 0 < len(name.encode()) < 64)
                self.assertIn(f"| {group}: {name} |", page, "run tools/re/flags.py")
                last = int(number, 16)


class Notes(unittest.TestCase):
    def errors(self, text):
        with tempfile.TemporaryDirectory(dir=ROOT / "changes") as folder:
            path = pathlib.Path(folder) / "note.md"
            path.write_text(text, encoding="utf-8")
            return changelog.parse(path)[2]

    def test_good_note(self):
        self.assertEqual(self.errors("runs: continue\n\n## Fixes\n- Something works again\n"), [])

    def test_bad_notes(self):
        self.assertTrue(self.errors("runs: maybe\n\n## Fixes\n- x\n"))
        self.assertTrue(self.errors("runs: continue\n\n## Nonsense\n- x\n"))


if __name__ == "__main__":
    unittest.main()
