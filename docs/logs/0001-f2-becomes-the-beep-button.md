# 0001 — The on-screen RANGE button becomes BEEP

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

In DC volts the second button down on the measure screen (F2) reads
**BEEP**, not RANGE. Its value line shows one of:

| Value | Meaning |
| --- | --- |
| `SET` | no threshold stored yet: a press opens the setup screen |
| `OFF` | a threshold is stored but the alarm is not armed |
| `ON` | armed: the meter sounds while the reading is at or above the threshold |
| `SAVE` | the setup screen is open: a press stores the values and arms it |

In every other function F2 keeps its RANGE / AUTO-MAN job.

The physical Range key (KEY_LEFT, PB7 x PB3) still does auto/manual in
every function, as before.

## Why

The owner asked for the threshold alarm to live on the RANGE button: "The
RANGE button is redundant thanks to a dedicated range key, so we can
repurpose the Range button, the second button down on screen".

The code agrees that it is redundant: `app_key()` in `lib/app/app.c`
handled `KEY_LEFT` and `KEY_F2` in the same case, both toggling
`a->autorange`, and the range is already shown on screen as
`AUTO 5 V` / `5 V` (`v->range`). Nothing is lost by the button changing.

F2 is the right slot because it is next to REL, the other reading-side
switch, and the alarm is a reading-side switch.

## Rejected

- **A new key or a menu-only feature.** The owner wants the alarm one
  press away while probing a board, not buried in the Utility menu.
- **Replacing the button in every function.** The threshold is a DC volts
  feature to start with; changing F2 everywhere would take the range
  control away from every other function for no gain.
- **Keeping RANGE on the screen next to BEEP.** There is room for one
  label per slot, and the range is already drawn above the reading.

## Consequences

- `app_build_view()` picks the F2 label by function.
- `app_key()` routes F2 in DCV to the alarm instead of auto/manual.
- The auto/manual state stays visible in the range label, so nothing is
  lost from the screen.
