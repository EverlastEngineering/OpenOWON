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

| # | Defect | Severity | Status |
| --- | --- | --- | --- |
| 3 | [F5 is blank on the other screens](0003-f5-is-blank-on-the-other-screens.md) | major | planned (0038) |

Defect **1** — Clear was moved off F4 and the Buzz button took its place
— was **fixed on 2026-12-23** (decision
[0030](../logs/0030-clear-is-f4-again-and-buzz-is-an-f5-shortcut.md)):
CLEAR is F4 again and Buzz is one of the F5 shortcuts. Its file is
gone, as the rule says.

Defect **2** — the graph and histogram screens had no CLEAR, and F4
there opened the Buzz submenu invisibly — was **fixed on 2026-12-23**
(decision [0031](../logs/0031-the-graph-screens-have-a-clear-button.md)):
the button is on the screen and F4 claims it. Its file is gone too.

Defect **3** — the VIEW modal vanished when the view changed to the
graph or the histogram, but stayed live and kept taking the keys — was
**fixed on 2026-12-23** (decision
[0032](../logs/0032-the-view-modal-stays-up-and-visible-on-every-view.md)):
the modal stays up, it is drawn on every screen it can be on, and the
rule is the same for every view. Its file is gone too.

Defect **4** — the RANGE key closed the STEP modal without changing the
unit, so it took two presses to do the one thing it is there for — was
**fixed on 2026-12-23** (decision
[0033](../logs/0033-in-the-buzz-submenu-the-range-key-is-the-unit.md)):
in the Buzz submenu the RANGE key is the unit with the modal up, the
modal stays up and its ladder changes with the unit, and the hint and
the modal are shown together. Its file is gone too.

Defect **5** — the BUZZ AT POWER UP row read **ON**, which says the
option is enabled and not what is enabled — was **fixed on 2026-12-23**
(decision
[0034](../logs/0034-buzz-at-power-up-reads-recall.md)): the row's value
reads **RECALL** or **NO RECALL**, and the Link page's label says the
same. Its file is gone too.

The owner renumbered the defects from 1 on 2026-12-23, so the numbers
below are the new ones.

Defect **1** — adding a step **rounded** the threshold instead of
adding to it, so 1200 mV with a 1 V step went up to 2000 mV — was
**fixed on 2026-12-23** (decision
[0036](../logs/0036-the-threshold-adds-the-increment.md)): the increment
is added to the value the threshold has, in the submenu and in the
Utility menu alike. Its file is gone.

Defect **2** — the increment list was two lists of four that overlapped
by two, and the RANGE key changed the list's unit instead of closing it —
was **fixed on 2026-12-23** (decision
[0037](../logs/0037-one-step-ladder-and-the-range-key-is-ok.md)): one list
of six, the RANGE key is **OK** (it closes the list and the selection
goes back to Thres, and it leaves the submenu from any other row), and
the threshold's unit follows its value. Its file is gone.

Defect **3** — with Buzz as the F5 shortcut, the fifth button is blank
on every screen but DC volts — is **planned, not fixed** (decision
[0038](../logs/0038-the-buzz-alarm-on-every-screen.md)): the threshold
becomes per function, in that function's own unit; the ladder is one
table of six decades; the threshold's text uses the reading's own
formatter; the alarm compares in the same unit; and the settings record
grows from 65 to 96 bytes of 112. Three points are still the owner's to
decide. Its file stays, because the code is not touched until the plan
is agreed.

Defect **4** — the graph showed through the hint's text on the Num+Graph
and Num+Histogram screens — was **not fixed**: it was **superseded by
defect 2**, which takes the hint off those screens. The hint's code
stays, so the effect is recorded where the owner asked for it: in a
comment on the hint, with a pointer to the picture in
[`docs/screens/buzz/hint-over-graph.png`](../screens/buzz/hint-over-graph.png).
Its file is gone too.
