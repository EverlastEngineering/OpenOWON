# 0004 — Polarity defaults to magnitude

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The alarm fires on the **magnitude** of the reading by default: at a 5.0 V
threshold, both -5.0 V and +5.0 V sound the alarm.

A Utility row, **BEEP POLARITY**, switches it to **positive only**, in
which case only readings at or above the threshold sound it.

## Why

The owner asked for it as an option, not as a fixed rule: "make it an
option — default = unsigned/magnitude threshold so either -5 or +5
triggers; changeable in the Utility menu".

Magnitude is the right default because the owner's use is a pinout: you
are checking that a rail is present, and a rail that has come up
backwards is just as wrong as one that is too high.

## Rejected

- **Positive only by default.** Then a probe on the wrong pin of a
  reversed battery is silent, which is the failure the feature is for.
- **Two separate thresholds, one per sign.** Two numbers to set and two
  to keep straight on a menu row; the polarity switch covers the real
  cases.
- **Absolute value always, with no switch.** A meter that is also used
  for a signed measurement wants to know which side of zero it is on.

## Consequences

- `beep_any_polarity` is a bool: true (default) means magnitude.
- The comparison is `fabs(v) >= threshold` or `v >= threshold`.
- The row reads `MAGNITUDE` or `POSITIVE`.
