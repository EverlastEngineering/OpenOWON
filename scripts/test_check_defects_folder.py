#!/usr/bin/env python3
"""The gate on docs/current-defects/ works: it passes when only the
README is left, and fails, naming what is left, when it is not.

The rule is in docs/current-defects/README.md: the folder holds a file
per open defect, a fixed defect's file is deleted, and a defect that is
allowed to remain becomes an upstream issue at the merge. The folder
must be empty save for its README when the work merges to main.

A gate that passes when it should fail is worse than no gate, so it is
tested here on both sides.
"""
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "scripts" / "check_defects_folder.py"


def run(*args):
    return subprocess.run([sys.executable, str(SCRIPT), *args],
                          cwd=ROOT, capture_output=True, text=True)


def has_ref(ref):
    return subprocess.run(["git", "rev-parse", "--verify", ref], cwd=ROOT,
                          capture_output=True).returncode == 0


class DefectsFolderGate(unittest.TestCase):
    def test_it_exists(self):
        self.assertTrue(SCRIPT.is_file(), "the gate script is missing")

    def test_it_passes_when_the_folder_is_empty_save_for_its_readme(self):
        # The repository's own state: the folder holds only its README.
        r = run()
        self.assertEqual(0, r.returncode, r.stdout + r.stderr)

    def test_it_names_a_leftover_file(self):
        # A branch of this repository that still had the defect files:
        # feature/beep-threshold is where they all lived.
        ref = "feature/beep-threshold"
        if not has_ref(ref):
            self.skipTest(f"{ref} is not here")
        r = run("--ref", ref)
        self.assertNotEqual(0, r.returncode, "the gate passed with defect files left")
        self.assertIn("0005", r.stdout)
        self.assertIn("repro", r.stdout)

    def test_allow_lets_a_documented_exception_through(self):
        ref = "feature/beep-threshold"
        if not has_ref(ref):
            self.skipTest(f"{ref} is not here")
        r = run("--ref", ref, "--allow", "8")
        self.assertEqual(0, r.returncode, r.stdout + r.stderr)

    def test_the_readme_is_never_named_as_a_leftover(self):
        ref = "feature/beep-threshold"
        if not has_ref(ref):
            self.skipTest(f"{ref} is not here")
        r = run("--ref", ref)
        self.assertNotEqual(0, r.returncode)
        # The README is in that folder, and it is not named as a leftover:
        # only the lines under the file list count.
        listed = [ln.strip() for ln in r.stdout.splitlines()
                  if ln.strip().endswith(".md") or ln.strip().endswith(".sim")]
        self.assertTrue(listed, r.stdout)
        for name in listed:
            self.assertNotEqual("README.md", name)


if __name__ == "__main__":
    unittest.main()