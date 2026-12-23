# E09 — A logic-level readout (HIGH / LOW / FLOAT)

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §3 "Logic-Level Visualizer"
**Issue:** [`docs/issues/E09-logic-level.md`](../../issues/E09-logic-level.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

In DC volts, pick a logic family and the meter says HIGH, LOW or FLOAT
beside the reading: an instant logic probe.

## What is there already

- The DC volts reading, with its range and resolution.
- The "below the floor" test (`meas_below_floor()`), which knows when a
  reading is too small to be real — AC uses it for the LOW badge
  (issue #71).
- The status line beside the reading, where a badge belongs.

## The design

**The families.** A modal with the list: 1.8 V CMOS, 3.3 V LVTTL, 5 V TTL,
and OFF. Each family has a **HIGH** threshold and a **LOW** threshold,
and the band between them is *neither* — which is the useful part of the
idea: a signal sitting between V_IL and V_IH is not a valid logic level,
and the meter should say so rather than round it.

| Family | LOW below | HIGH above |
| --- | --- | --- |
| 1.8 V CMOS | 0.65 V | 1.35 V |
| 3.3 V LVTTL | 0.8 V | 2.0 V |
| 5 V TTL | 0.8 V | 2.0 V |

(the numbers are the usual ones; the owner may want to change them, which
would make the family's two thresholds settings of their own — a second
cut).

**FLOAT.** An unconnected probe reads a small noisy value through the
meter's 10 MΩ input. FLOAT is "the reading is below the floor of the
range" — the same test AC uses for its LOW badge. In DC volts the floor
has to come from measurements (the input's own noise), not from theory:
the plan starts with the floor the measure layer already computes for AC
and checks it against the meter's own DC noise.

**The display.** A badge beside the reading, in the status line, where the
AC LOW badge goes: `HIGH`, `LOW`, `FLOAT`, or `VIL-VIH` for the band in
between. The reading itself is untouched.

**The keys.** The family is a setting, so it belongs on the column of the
DC volts screen — but the column has five slots and three are taken
(decision [0029](../../logs/0029-the-column-keeps-its-shape.md)), so it
goes in the F5 shortcut's modal for a first cut, or in a sub-menu of its
own with the thresholds.

**What it does not do.** It does not change the reading, and it does not
work in AC (a logic signal is DC).

## The work

1. The family table and the test (the measure layer: a verdict from the
   reading and the range).
2. The FLOAT floor for DC volts, from measurements.
3. The badge on the status line, and the setting.
4. The settings record and the SCPI name.

## The tests

- 3.3 V on a 3.3 V family: HIGH.
- 0.2 V: LOW.
- An open probe: FLOAT.
- 1.5 V on a 3.3 V family: the band verdict (neither HIGH nor LOW).

## The risks

- **A floating probe is not always below the floor**: near a live circuit
  it can read a volt or two, and the meter would say LOW when it should
  say FLOAT. The floor has to be measured on the real meter.
- The thresholds are conventions; a family that the owner does not agree
  with will be wrong for his circuits.

## On the meter

**T-LOGIC**: on a 3.3 V family: a 3.3 V logic HIGH is HIGH, a logic LOW
is LOW, and the probes in the air are FLOAT. A 1.5 V input (between the
thresholds) shows the band verdict.

## Open questions

1. Are the thresholds the family's V_IL/V_IH, or a single mid-point?
2. How is FLOAT decided: below a floor, or "not stable"?
3. Should the family list include more families (1.2 V, 2.5 V, 12 V)?
