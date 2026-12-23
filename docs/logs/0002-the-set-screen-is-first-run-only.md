# 0002 — The SET screen is the first-run setup

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The setup screen (the owner's "SET mode") is opened by pressing BEEP when
**no threshold is stored yet** — the first run. It is not a permanent
mode you can fall back into.

Once a threshold exists:

- BEEP is a plain OFF / ON toggle of the alarm.
- The values are edited from the Utility menu: **BEEP THRESHOLD** and
  **BEEP STEP** rows.

The setup screen itself offers, on the two free lines under the reading:

```
Use range keys to configure beep.
Beep At: 0.0V Increment: 0.1V
```

- The **up and down arrows** change the threshold by the increment.
- The **physical Range key** switches the edit to the increment, which
  then flashes instead of the threshold.
- The value being edited **flashes** (500 ms on, 500 ms off).
- The BEEP button reads **SAVE** while the screen is up; a press stores
  the values, arms the alarm and returns to the reading.

## Why

The owner was asked how the setup screen should be reached again once a
threshold was saved, and chose the Utility-menu rows: the menu is where
the meter's settings live, it is reachable in every function, and it
gives the values a home for the whole firmware's life. A second way into
the setup screen would mean two places to keep in step.

The owner's own words for the button were "When BEEP is off, pressing it
once goes ON if there is already a value stored. If not or the value is 0,
then it goes to SET." That is exactly this: no value means SET, a value
means a toggle.

## Rejected

- **A long press, or the button held down, to reach the setup screen.**
  The panel has no hold detection, and the owner did not ask for one.
- **A Utility row that opens the setup screen.** The rows already edit
  the two values; an extra row that only opens a screen would be a third
  way to do the same thing.
- **Keeping the setup screen permanent.** The owner chose the menu rows
  for later edits.

## Consequences

- `beep_th_dv == 0` means "not set yet", and the button reads SET.
- The setup screen has its own state (`beep_setup`, `beep_setup_field`)
  and is drawn over the measure screen, not as a new screen.
- The Utility rows and the setup screen share one increment table, so the
  two agree.
