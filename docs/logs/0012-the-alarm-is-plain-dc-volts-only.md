# 0012 — The alarm and its button are for plain DC volts only

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The BEEP button replaces RANGE on the measure screen in DC volts, and
the alarm is evaluated there — but only in plain DC volts: not in the
dual display and not in the power display. In those, the second button
keeps its RANGE / AUTO-MAN job and the alarm stays silent.

## Why

In the dual display the big digits may show the *other* reading (the
owner can swap them), and in the power display they show watts. The
alarm's promise is that it follows the value on screen — and in those
modes the DC volts reading is not on screen in the big digits at all.

Keeping the button out of those modes also keeps the meaning of the
second button stable: it is BEEP when the meter is measuring DC volts
and RANGE everywhere else, rather than changing meaning with the
display mode.

## Consequences

- `beep_button()` and the alarm test `a->fn == MEAS_DCV && !a->dual &&
  !a->power`.
- The DC volts reading is still shown on the second line in the dual
  display, so the threshold is not lost there — it just does not sound.
