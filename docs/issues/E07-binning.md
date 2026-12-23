# E07-binning — Feature: a component binning and tolerance matcher

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: a component binning and tolerance matcher

**Labels:** enhancement

---

**What it would do**

Set a target value and a tolerance (10 kΩ ±1%), and the meter says PASS
or FAIL — in colour, in a word, and in a sound — while you work through a
pile of unmarked parts. It counts the passes and the failures, so a batch
of 100 resistors is sorted by ear and by eye.

**Why**

From the XDM1241 feature list: "as you tap through a pile of unmarked
resistors or capacitors, flash the screen green or red and play a pass/fail
tone to sort parts in seconds".

**What the firmware already has**

- The app's mode machinery: a mode with its own settings and its own
  display (MATH's dB reference, the Buzz's threshold) — the pattern a
  matcher would follow.
- The softkey column is built per function (`app_build_view()`), so a
  matcher that only makes sense in ohms and capacitance can have its own
  key there.

**What it would take**

- A mode with a target, a tolerance and two counters.
- A pass/fail test on the displayed value, with the REL offset applied or
  not (the owner must decide: a matcher measures the part, not the part
  plus the leads).
- A display: PASS/FAIL beside the reading, with the counters.
- A sound: a pass chime and a fail buzz, or one tone and another.

**Open questions**

- Which functions: resistance only, or resistance and capacitance too?
- Is the target entered in the same unit as the reading, or does the owner
  set it in Ω and the meter shows kΩ?
- Does REL count towards the reading, or is it ignored while the matcher
  is on?

**Related**

- REL, the Buzz threshold alarm (B64) and the sound settings
  (Utility → BEEP ...).
