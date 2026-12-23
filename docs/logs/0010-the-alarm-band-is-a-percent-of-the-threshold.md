# 0010 — The alarm's hysteresis band is a percent of the threshold

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep
**Supersedes:** the band rule in [0007](0007-the-alarm-follows-the-value-on-screen.md)

## Decision

The alarm stops when the reading falls **1% of the threshold** below it,
and never less than 0.05 V.

## Why

0007 proposed a band of one increment. The increment is the owner's
*stepping* size for setting the threshold (0.1 V, 1 V, 10 V, 100 V), and
the owner picks it for convenience — 100 V for a 400 V bus, 0.1 V for a
bench. A band of one increment would then be 100 V: the tone would keep
going a hundred volts below the threshold it was set for, which is not a
hysteresis band but a different threshold.

A band proportional to the threshold keeps the same meaning at every
scale: 0.05 V at 5 V, 0.5 V at 50 V, 10 V at 1000 V. The floor of
0.05 V covers the small thresholds, where the reading's own resolution
is 0.1 mV.

## Consequences

- `APP_BEEP_BAND_PCT` (1) and `APP_BEEP_BAND_MIN` (0.05 V) in `app.h`.
- The band does not depend on the increment, so changing the increment
  never changes when the tone stops.
