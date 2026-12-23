#!/usr/bin/env python3
"""Every test function is registered, and every registered test exists.

A test that is written but never handed to the runner compiles, passes
the build and runs never: the build says the feature is covered when it
is not. Four of the Buzz round-4 regressions sat in the file like that
(docs/logs/0029). This is the check that catches the next one."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# a test function may be static or not: the runner reaches either
DEF = re.compile(r"^(?:static )?void (test_\w+)\(void\)", re.M)
RUN = re.compile(r"RUN_TEST\((\w+)\)")


class TestRegistry(unittest.TestCase):
    def _files(self):
        return sorted((ROOT / "test").rglob("test_*.c"))

    def test_every_test_file_is_covered(self):
        files = self._files()
        self.assertTrue(files, "no test files found")

    def test_no_test_is_left_unregistered(self):
        for f in self._files():
            src = f.read_text()
            defined = set(DEF.findall(src))
            run = set(RUN.findall(src))
            orphan = sorted(defined - run)
            self.assertEqual([], orphan, f"{f.relative_to(ROOT)}: defined but never run")
            ghost = sorted(run - defined)
            self.assertEqual([], ghost, f"{f.relative_to(ROOT)}: run but not defined")

    def test_no_test_is_registered_twice(self):
        for f in self._files():
            run = RUN.findall(f.read_text())
            seen, dup = set(), set()
            for r in run:
                if r in seen:
                    dup.add(r)
                seen.add(r)
            self.assertEqual(set(), dup, f"{f.relative_to(ROOT)}: registered twice")


if __name__ == "__main__":
    unittest.main()
