# 0030 — Every value is edited with the arrow keys

**Date:** 2026-12-22
**Feature:** the enhancements review
**Context:** the layouts in [`docs/enhancements.md`](../enhancements.md)

## Decision

There is **no numeric entry**: no typing, no digit fields, no "OK to
confirm" on a typed value. Every value in the firmware is edited with
the **UP and DOWN arrows**, one increment at a time, and the **RANGE key**
switches the unit where a unit exists.

Where a value needs a finer step than the function's own increment, the
increment is a row of its own (the Buzz sub-menu's **Step** row), so the
owner chooses the step first and then moves the value.

## Why

The meter has nineteen keys and no keyboard. The panel's keys are a
function key, four arrows, RANGE, HOLD, REL and the function keys — and
the arrow keys are the only sensible way to change a number.

The enhancements file's layouts show "inline edit" rows with the arrows,
which is the same rule; but they also write things like "type a value"
and "OK to confirm", and a modal that can be confirmed implies a Cancel
that does not exist. The shipped Buzz sub-menu solved this: there is no
Cancel, the value is live as it moves, and **Back** is both the OK and
the way out.

## Consequences

- A setting with a wide range (a target resistance, a multiplier, a
  tolerance) is edited in coarse steps, or in the unit the owner picks
  first — the RANGE key's job.
- The plans never propose a typed value, and never propose a Cancel.
- The softkey values stay short: the column's value box is 92 px wide,
  so a value is a number and a unit, nothing more.
