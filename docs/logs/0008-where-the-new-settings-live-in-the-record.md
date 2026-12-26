# 0008 — Where the new settings live in the record

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The settings record in `lib/app/settings.c` grows from 56 to **62 bytes**,
with the new bytes appended at the end, as the record's own header
requires ("Bytes are only ever appended"):

| Byte | Meaning |
| --- | --- |
| 56..57 | threshold, 0.1 V steps (u16 LE) |
| 58 | increment index (0 = 0.1 V, 1 = 1 V, 2 = 10 V, 3 = 100 V) |
| 59 | polarity (0 = positive only, 1 = magnitude) |
| 60 | armed at power-up (0 = off, 1 = on) |
| 61 | the alarm itself (0 = off, 1 = armed) |

The record's version stays 1: the bytes are appended, and an older,
shorter record still loads and leaves the new fields at their defaults.

`SETTINGS_MAX_LEN` (112) is unchanged; the record uses 62 of it.

## Why

The record's own rule is that it only ever grows, and every field is
validated on load, so an old record cannot set a nonsense value.

Byte 61 holds the armed flag even though the power-up row governs it:
the flag is what the meter is doing now, and the power-up row says
whether that flag comes back. Storing it keeps the two separate, and the
power-up row is applied when the record is loaded, not when it is saved.

## Rejected

- **A new settings record or a version bump.** The record is one blob in
  one flash page; a second record means a second power-safe write path
  for two numbers.
- **Reusing an existing byte.** The bytes are positional; changing one
  would shift every field after it.
- **Not storing the armed flag.** Then "armed" would have to be inferred
  from the threshold, and a threshold of 5 V could not be remembered
  disarmed.

## Consequences

- `settings_pack()` writes 62 bytes and `settings_apply()` reads them
  back with `len >=` guards, as the other fields do.
- The Utility menu rows read and write the same fields.
- `SYST:SETT` gains names for the new settings, so the Link page can
  edit them.
