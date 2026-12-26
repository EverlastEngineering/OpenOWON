# 0007 — The alarm follows the value on screen

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The alarm compares the **filtered reading as displayed** — the value the
owner sees in the big digits — against the threshold. It fires when the
reading is at or above the threshold and stops when it falls below.

Two consequences of that choice:

- A **REL** offset counts: the reading on screen is the one compared, so
  the alarm follows what the owner is reading.
- A **hysteresis band** of one increment (the same step the arrows move
  the threshold by) stops the tone chattering on and off when the reading
  sits exactly on the threshold. The alarm stops only once the reading
  is a full increment below the threshold.

## Why

The owner wants the alarm to agree with the screen: a pinout is judged
by what the meter shows. If the alarm used a different number (a raw
sample, or a reading before REL), it would disagree with the digits and
the owner would not trust it.

The hysteresis is not in the owner's brief, but a threshold alarm
without it is unusable: on a steady 5.0 V rail with a 5.0 V threshold,
the filtered value dithers around the threshold and the tone stutters.
The band is one increment, so it is invisible at the reading's own
resolution.

## Rejected

- **Comparing the raw sample.** Noisy, and it would disagree with the
  digits.
- **No hysteresis.** The tone stutters on and off at the threshold, which
  sounds like a fault in the meter.
- **A fixed 1% band.** Arbitrary, and it is not a number the owner can
  relate to. One increment is a step they have seen on screen.

## Consequences

- The alarm is evaluated on each sample, but against the last filtered
  value, so the comparison is stable while the reading is steady.
- The hysteresis band is derived from the increment table, so it follows
  the increment the owner chose.
