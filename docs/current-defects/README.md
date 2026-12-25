# Current defects

**A defect file in this folder is an open bug in the work in progress.**
Each file describes one defect that is known, is not yet fixed, and is
being worked on now.

The folder is a working list, not an archive. Its rules:

- **A defect file stays here until the defect is fixed.** When it is
  fixed, the file is **deleted** — the fix is the record, and the commit
  message and the decision log say what was wrong and why.
- **A defect that is allowed to remain** — a deliberate decision to ship
  with the defect known — is filed as a **GitHub issue on the upstream
  repository** at the time of the merge. The pull request must say so,
  name the issue, and point at this file. The file then moves out of this
  folder, because the upstream issue is now the record.
- **The folder must hold nothing but this README when the work merges to
  `main`.** An empty folder (this README alone) means: every defect found
  was either fixed or turned into an upstream issue before the merge.

The check above is mechanical, so it is automated: **`scripts/check_defects_folder.py`**
is the gate, and a **CI job** runs it on every pull request and every
push to `main`.

```sh
python3 scripts/check_defects_folder.py            # the working tree
python3 scripts/check_defects_folder.py --ref HEAD # a commit or branch
```

It passes when the folder holds only this README and fails, naming
every file left, when it does not. `--allow N` lets N files through,
for a deliberate exception that the pull request must name.

The job runs on the pull request's own head, so a defect file still
open in the branch is caught there, not only at the merge.

## The folder's shape

```
docs/current-defects/
  README.md                       this file, always
  NNNN-short-slug.md              one per open defect
  repro/                          the simulator scripts that show a defect
```

The `repro/` folder holds the scripts that reproduce a defect on the
host, so the evidence is not a claim but a command:

```sh
make -s -C tools sim && ./build/meter-sim docs/current-defects/repro/repro-view-modal.sim
```

The shots land in `build/` and are not committed. A defect's file says
which script shows it and what to look at in the pictures.

**The gate** is: no file in `docs/current-defects/` other than
`README.md`, and no directory under it, at the merge. The `repro/` folder
therefore goes when its last defect is fixed — or, if a defect is
allowed to remain and becomes an upstream issue, the script goes with
the defect file and the issue carries the description.

## Naming

`NNNN-short-slug.md`, numbered in the order the defects were filed, so
the numbers stay stable and the folder can be read in order. The number
is not the defect's identity in the tracker: once a defect is fixed and
its file deleted, the number is never reused.

Each file has the same shape:

| Section | What it holds |
| --- | --- |
| **Status** | open, and the branch it was found on |
| **Severity** | critical, major or minor, and why |
| **Where** | the files and the functions involved |
| **What happens** | the steps to reproduce it |
| **What should happen** | the expected behaviour |
| **Cause** | why it happens, in the code |
| **Fix** | the approach, and anything it depends on |
| **Tests** | the host test that will fail before the fix and pass after, and the bench step |
| **Notes** | anything else the fixer needs to know |

## The list

**There is no list here.** The folder's files are the list: one file per
open defect, numbered in the order the defects were filed, and read in
order. A defect that is still open has its file here; a defect that is
fixed has its file deleted, and the decision log in
[`docs/logs/`](../logs/README.md) is what says what was wrong, what the
fix was and why.
