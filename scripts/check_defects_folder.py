#!/usr/bin/env python3
"""The gate on docs/current-defects/: only its README may survive a merge.

The folder is a working list of the defects in the work in progress. A
defect file is deleted when the defect is fixed, and a defect that is
allowed to remain becomes an upstream issue at the merge, so the folder
must hold nothing but its README when the work merges to main
(docs/current-defects/README.md).

This is that check, as a command. It passes when the folder holds only
README.md and fails, naming what is left, when it does not.

    python3 scripts/check_defects_folder.py [--allow N] [--ref REF]

--ref REF checks the tree of that commit or branch instead of the
working tree (the CI job uses HEAD, which on a pull request is the
merge result), and --allow N leaves N files there for a deliberate,
documented exception.
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FOLDER = "docs/current-defects"
README = "README.md"


def files_in_tree() -> list:
    """Every file in the folder, relative to it, sorted."""
    d = ROOT / FOLDER
    if not d.is_dir():
        return []
    return sorted(str(p.relative_to(d)) for p in d.rglob("*") if p.is_file())


def files_in_ref(ref: str) -> list:
    """Every file in the folder in another commit, relative to it."""
    try:
        out = subprocess.run(
            ["git", "ls-tree", "-r", "--name-only", ref, "--", FOLDER],
            cwd=ROOT, capture_output=True, text=True, check=True).stdout
    except (subprocess.CalledProcessError, FileNotFoundError):
        return []
    out = [line[len(FOLDER) + 1:] for line in out.splitlines() if line.strip()]
    return sorted(out)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--allow", type=int, default=0,
                    help="how many files may remain (a deliberate exception)")
    ap.add_argument("--ref", default=None,
                    help="check the tree of this commit or branch, not the working tree")
    args = ap.parse_args()

    if args.ref:
        left = files_in_ref(args.ref)
        where = args.ref
    else:
        left = files_in_tree()
        where = "the working tree"

    extra = [f for f in left if f != README]
    if len(extra) > args.allow:
        print(f"FAIL: {FOLDER} must hold only {README} when the work merges to main.")
        print(f"      {len(extra)} file(s) left in {where}:")
        for f in extra:
            print(f"        {f}")
        print("      Fix the defect, or file it as an upstream issue and say so in the")
        print("      pull request (docs/current-defects/README.md).")
        return 1
    if extra:
        print(f"ok: {len(extra)} file(s) left in {FOLDER} on purpose: {', '.join(extra)}")
    else:
        print(f"ok: {FOLDER} holds only {README}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
