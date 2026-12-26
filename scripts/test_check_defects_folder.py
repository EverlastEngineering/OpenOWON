#!/usr/bin/env python3
"""The gate on docs/current-defects/ works: it passes when only the
README is left, and fails, naming what is left, when it is not.

The rule is in docs/current-defects/README.md: the folder holds a file
per open defect, a fixed defect's file is deleted, and a defect that is
allowed to remain becomes an upstream issue at the merge. The folder
must be empty save for its README when the work merges to main.

A gate that passes when it should fail is worse than no gate, so it is
tested here on both sides. The test builds its own small repository, so
it does not depend on this checkout's state (which holds open defects
while the work is in progress) nor on any branch being present.
"""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "scripts" / "check_defects_folder.py"


def make_repo(tmp: str, files: list) -> Path:
    """A repository with docs/current-defects/ holding the given files."""
    repo = Path(tmp) / "repo"
    (repo / "scripts").mkdir(parents=True)
    shutil.copy(SCRIPT, repo / "scripts" / SCRIPT.name)
    (repo / "docs" / "current-defects").mkdir(parents=True)
    for name in files:
        p = repo / "docs" / "current-defects" / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text("a file\n")
    env = {"PATH": "/usr/bin:/bin", "HOME": tmp}
    for cmd in (["git", "init", "-q"], ["git", "add", "-A"],
                ["git", "-c", "user.email=t@t", "-c", "user.name=t",
                 "commit", "-qm", "files"]):
        subprocess.run(cmd, cwd=repo, env=env, check=True,
                       capture_output=True)
    return repo


def run(repo: Path, *args):
    return subprocess.run([sys.executable, str(repo / "scripts" / SCRIPT.name), *args],
                          cwd=repo, capture_output=True, text=True,
                          env={"PATH": "/usr/bin:/bin", "HOME": str(repo)})


class DefectsFolderGate(unittest.TestCase):
    def test_it_exists(self):
        self.assertTrue(SCRIPT.is_file(), "the gate script is missing")

    def test_it_passes_when_the_folder_is_empty_save_for_its_readme(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md"])
            r = run(repo)
            self.assertEqual(0, r.returncode, r.stdout + r.stderr)
            self.assertIn("README", r.stdout)

    def test_it_fails_when_a_defect_file_is_left(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md", "0001-a-defect.md"])
            r = run(repo)
            self.assertNotEqual(0, r.returncode, "the gate passed with a defect file left")
            self.assertIn("0001-a-defect.md", r.stdout)

    def test_it_fails_when_a_repro_script_is_left(self):
        # The gate is about the whole folder: a script under repro/ is a
        # leftover too.
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md", "repro/a-defect.sim"])
            r = run(repo)
            self.assertNotEqual(0, r.returncode, "the gate passed with a repro script left")
            self.assertIn("repro/a-defect.sim", r.stdout)

    def test_it_names_every_leftover(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md", "0001-a.md", "0002-b.md"])
            r = run(repo)
            self.assertNotEqual(0, r.returncode)
            self.assertIn("0001-a.md", r.stdout)
            self.assertIn("0002-b.md", r.stdout)

    def test_allow_lets_a_documented_exception_through(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md", "0001-a.md", "0002-b.md"])
            r = run(repo, "--allow", "2")
            self.assertEqual(0, r.returncode, r.stdout + r.stderr)

    def test_the_readme_is_never_named_as_a_leftover(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md", "0001-a.md"])
            r = run(repo)
            self.assertNotEqual(0, r.returncode)
            listed = [ln.strip() for ln in r.stdout.splitlines()
                      if ln.strip().endswith(".md") or ln.strip().endswith(".sim")]
            self.assertTrue(listed, r.stdout)
            for name in listed:
                self.assertNotEqual("README.md", name)

    def test_it_checks_a_ref_when_asked(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(tmp, ["README.md", "0001-a.md"])
            env = {"PATH": "/usr/bin:/bin", "HOME": tmp}
            subprocess.run(["git", "rm", "-q", "docs/current-defects/0001-a.md"],
                           cwd=repo, env=env, check=True, capture_output=True)
            subprocess.run(["git", "-c", "user.email=t@t", "-c", "user.name=t",
                            "commit", "-qm", "the fix"], cwd=repo, env=env,
                           check=True, capture_output=True)
            # The working tree is clean now, so only --ref can find it.
            r = run(repo, "--ref", "HEAD")
            self.assertEqual(0, r.returncode, r.stdout + r.stderr)
            r = run(repo, "--ref", "HEAD~1")
            self.assertNotEqual(0, r.returncode, "the gate passed on a ref with a defect file")
            self.assertIn("0001-a.md", r.stdout)


if __name__ == "__main__":
    unittest.main()
