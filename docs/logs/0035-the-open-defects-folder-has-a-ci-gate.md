# 0035 — The open-defects folder has a CI gate

**Date:** 2026-12-23
**Feature:** the process around B64, Buzz (the DC volts threshold alarm)

## Decision

**`docs/current-defects/` must hold nothing but its README when the work
merges to `main`, and a CI job checks it.**

- `scripts/check_defects_folder.py` is the gate: a command that passes
  when the folder holds only `README.md` and fails, naming every file
  left, when it does not.
- A second job in `.github/workflows/check.yml` runs it on **every pull
  request** and **every push to `main`**, against the pull request's
  own head — so a defect file still open in the branch is caught there,
  not only at the merge.
- `--allow N` lets N files through, for a deliberate exception that the
  pull request has to name.
- `scripts/test_check_defects_folder.py` tests the gate on **both**
  sides: it passes on the repository's own state, and it fails, naming
  the leftovers, on a branch that still has them.

## Why

The owner set the rule when the folder was made:

> If we decide to allow a defect to remain, it gets opened as a GH issue
> upstream when merging and the PR should note this and track it. So,
> the folder must be empty save for the readme when merging to main. […]
> In the readme state that later a gate could be placed on merging to
> main if any files other than readme persist.

The README already described the gate as "a good candidate for a later
change". This is that change.

The rule was easy to keep by hand while there were two or three defect
files and one person watching. It is not easy to keep across a branch
with a dozen commits, a rebase, and a week of work: the check that
"the folder is empty" is the kind that gets forgotten, and the merge
that carries an open defect file into `main` is the moment the rule
matters most. A command that fails the build is the only check that
does not depend on somebody remembering.

### Why the gate runs on the pull request, not only on the merge

A gate on the merge alone catches the mistake at the worst moment: the
merge is ready, the work is done, and the check says there is a defect
file still there. Running it on the pull request's own head catches it
at the point where the fix belongs, while the branch is still being
worked on.

The check is against the **head**, not against `main`: the folder's
contents in the branch are what the author is responsible for.

### Why `--allow` exists

The rule has one deliberate escape: a defect the owner decides to ship
with, known, becomes an upstream issue at the merge. The gate must be
able to let that through without being edited — a gate that has to be
edited to be used is a gate that gets edited wrongly. `--allow N` says
"these N files are on purpose", and the pull request names them.

## Consequences

- The gate is a **separate CI job**, so a failure says "the defects
  folder is not empty" rather than "make check failed", and it does
  not slow the (much longer) `make check` job.
- `scripts/check_defects_folder.py` is a plain command: it runs on the
  working tree by default and on a commit or branch with `--ref`, so
  it can be run locally before a push.
- The README in `docs/current-defects/` now describes the gate as
  present, not as a later idea, and the developer guide says what the
  rule is at the merge.
