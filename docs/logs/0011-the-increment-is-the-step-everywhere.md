# 0011 — The increment is the step everywhere

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep
**Refines:** [0003](0003-threshold-units-and-increments.md)

## Decision

The increment moves the threshold in **both** places the threshold is
edited: the setup screen's arrows and the Utility menu's BEEP THRESHOLD
row. The increment is picked in the setup screen (the Range key) and in
the Utility menu's BEEP STEP row.

## Why

0003 said the menu row would step in 0.1 V units so that the menu and
SCPI would agree. The units do agree — the value is 0.1 V units either
way, and SCPI sets it exactly. But *stepping* by 0.1 V means 500
presses to reach 50 V, and the owner already asked for a step size
precisely because they wanted to reach a value in a few presses.

One rule everywhere is easier to explain than two: the increment is the
step, and choosing a bigger one is the same press in both places.

## Consequences

- `menu_adjust()` for BEEP THRESHOLD moves by `app_beep_step_dv[]`.
- SCPI's `SYST:SETT:BEEP_THRESHOLD` still takes an exact value in 0.1 V
  units, so a program can set 5.00 V precisely.
