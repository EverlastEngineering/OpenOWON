# 0013 — The setup screen uses the owner's wording

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep
**Refines:** the screen text in [0002](0002-the-set-screen-is-first-run-only.md)

## Decision

The setup screen reads exactly what the owner wrote:

```
Use range keys to configure beep.
Beep At: 0.0V Increment: 0.1V
```

No space before the unit: `0.0V`, not `0.0 V`. The Utility menu's BEEP
THRESHOLD and BEEP STEP rows use the same spelling, so the two places
that show a value agree.

## Why

The owner gave the screen twice, in the same wording both times, and
asked for it to read that way. The meter's own menus write volts with a
space (`CONT THRESHOLD 50 Ω`, the range line's `5 V`), so this feature is
the exception; the owner's text wins on the screen the owner asked for,
and it is kept in one spelling so the setup screen and the menu cannot
drift apart.

The alternative — the meter's house style everywhere — would have put a
space in a line the owner quoted verbatim, and left the setup screen and
the menu showing the same number two ways.

## Consequences

- `app_beep_step_text[]` is `{"0.1V", "1V", "10V", "100V"}`.
- The setup screen's threshold is formatted `%u.%uV`.
- `menu_value()` for BEEP THRESHOLD formats `%u.%uV`.
