# 0006 — The armed state survives a power cycle only if asked

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

Whether the alarm is still armed after the meter is switched off and on
is a Utility row, **BEEP AT POWER UP**, with values ON and OFF.

- **ON** (the default): the alarm comes back armed after a power cycle,
  with the threshold it had.
- **OFF**: the alarm comes back disarmed, and the owner presses BEEP once
  to arm it. The threshold and the increment are still remembered, so the
  setup screen does not come back.

The threshold, the increment, the polarity and the power-up choice are
always remembered. Only the armed flag follows this row.

## Why

The owner asked for it as an option rather than a fixed rule: "also make
this an option in the utility menu, something like disable on power up
true / false".

ON by default, because the owner's use case — leaving the meter probing a
board while they work — breaks if the meter has to be re-armed after
every battery change, and the threshold is deliberately set to something
harmless before the meter is put down.

OFF exists for a meter that is shared, or one that is left switched on on
a bench, where a meter that starts sounding on its own is a nuisance.

## Rejected

- **Always armed after a power cycle.** No way to have a quiet meter.
- **Never armed after a power cycle.** The threshold would have to be
  re-armed every time, which is the friction the owner wanted to avoid.
- **Storing the armed flag at all.** It is one byte either way; storing
  it and gating it on the row keeps the two honest.

## Consequences

- `beep_powerup` is a stored bool, and `beep_armed` is not stored: it
  is recomputed at power-up as `beep_powerup && threshold != 0`.
- `settings_apply()` restores the threshold, increment and polarity, and
  sets `beep_armed` from the power-up row.
