# 0014 — The feature is called Buzz

**Date:** 2026-12-22
**Feature:** B64, the DC volts threshold alarm
**Supersedes:** the name "beep" in [0001](0001-f2-becomes-the-beep-button.md) and [0002](0002-the-set-screen-is-first-run-only.md)

## Decision

The threshold alarm is called **Buzz**, not "beep": the softkey, the
Utility rows, the `SYST:SETT` names, the SCPI group, the C internals and
the documentation.

The **beeper** keeps its own name: `BEEPER`, `BEEP PITCH`, `BEEP VOLUME`,
`BEEP STYLE`, `SYST:BEEP:*` and the key click are the buzzer's sound, not
this feature.

## Why

The owner's words: "we'll change 'Beep' to 'Buzz' everywhere, to be more
standard". A buzz is the sound an alarm makes; "beep" is the meter's
general-purpose buzzer, and the two are different things — the meter's
beeper settings are about *how* a sound is made, Buzz is about *when* to
make one.

The split also removes an ambiguity the old name had: `BEEP THRESHOLD`
next to `BEEP VOLUME` in the same menu, meaning two unrelated things.

## Consequences

- `VOLTage:BEEP*` becomes `VOLTage:BUZZ*`, and the `SYST:SETT` names
  become `buzz_threshold`, `buzz_step`, `buzz_sign`, `buzz_powerup`. The
  Link page's settings drawer moves with them. The feature has not been
  released, so nothing outside this repository depends on the old names.
- The C internals are renamed with it (`beep_th_dv` → `buzz_th_dv`), so
  the code says what the feature is called.
- The persisted settings bytes are not renamed — they are positions, not
  names — and keep their layout (bytes 56..61).
