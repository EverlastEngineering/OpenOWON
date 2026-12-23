# E10-ghost-voltage — Feature: warn about a ghost voltage (a capacitively coupled reading)

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: warn about a ghost voltage (a capacitively coupled reading)

**Labels:** enhancement

---

**What it would do**

Warn that a wire which reads "live" is probably only picking up
capacitive coupling: a `? GHOST` badge next to the reading, when the
reading looks like stray coupling rather than a driven rail.

**Why**

From the XDM1241 feature list, after the Fluke 117: a high-impedance meter
picks up ghost voltages on unconnected wires, so "live" can be an illusion.

**What the firmware already has**

- The range, and the reading at each range.
- The ability to read the same point on two ranges — the app already
  changes range on demand (the RANGE key), and the DC volts ranges are
  500 mV, 5 V, 50 V.

**The heuristic, and why it might work**

A **driven** source reads the same on two ranges (within the resolution),
because the meter's input impedance (10 MΩ) is the same on both. A
**capacitively coupled** ghost is a divider: the coupling capacitance and
the input resistance, with the meter's 500 mV range presenting a much
lower impedance than the 50 V range, so the ghost reads roughly a tenth
of the value on the higher range.

So: read on two ranges, and if the reading changes by more than the
resolution allows, the source is not driving the input.

**What it would take**

- Bench data first: a table of ghost readings against driven readings,
  with the range pairs that tell them apart, and the false-positive rate
  (a long, high-impedance wire into a real circuit is exactly the case
  that must not warn wrongly).
- Then the comparison, and the badge.

**Open questions**

- Which range pair? (500 mV and 50 V? the two the board can do quickly?)
- How many readings does the comparison need — the meter would have to
  change range, read, and change back, which is visible to the user.
- What is the false-positive rate, and is a warning that is sometimes
  wrong still useful?

**Related**

- The read-out-protection and hardware notes in `docs/hardware.md`; the
  manual ranging in `docs/features.md`.
