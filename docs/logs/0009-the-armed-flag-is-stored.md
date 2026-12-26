# 0009 — The armed flag is stored; the power-up row decides

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep
**Supersedes:** the "Consequences" paragraph of [0006](0006-armed-state-survives-a-power-cycle-only-if-asked.md)

## Decision

Two bytes hold the alarm's state:

- **the armed flag** (byte 61): whether the alarm is sounding right now.
- **the power-up row** (byte 60): whether that flag is restored after a
  power cycle.

At power-up the alarm comes back armed only when the power-up row is on
**and** the flag was armed; otherwise it comes back disarmed and the
owner presses BEEP once to arm it.

## Why

0006 said the armed flag was not stored but recomputed at power-up as
"the power-up row and a threshold set". That made the owner's own
question — "does the armed state survive a power cycle?" — unanswerable:
the flag could not survive, because it was never kept.

The owner asked for the survival to be the option. So the flag is kept,
and the row decides whether it is honoured. The row then means exactly
what it says: **BEEP AT POWER UP: ON** — the alarm comes back as it was
left (armed stays armed, disarmed stays disarmed); **OFF** — it always
comes back disarmed.

## Consequences

- `beep_armed` is written to the record and read back.
- `beep_powerup` is read back first, then the armed flag is applied
  through it.
- The armed flag is cleared whenever the threshold is cleared, so an
  alarm without a threshold never comes back armed.

The record grows to 62 bytes, as [0008](0008-where-the-new-settings-live-in-the-record.md)
already described.
