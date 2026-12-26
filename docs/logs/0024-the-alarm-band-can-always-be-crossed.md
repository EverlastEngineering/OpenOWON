# 0024 — The alarm's band can always be crossed

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the band in [0010](0010-the-alarm-band-is-a-percent-of-the-threshold.md)

## Decision

The hysteresis band is a percent of the threshold (1 %), with a floor of
**2 mV** and a ceiling of **25 %** of the threshold. The band is therefore
always narrower than the threshold, so the alarm can always be stopped:

    band = clamp(threshold * 1 %, 2 mV, threshold * 25 %)

## Why

The owner's words: "Bug: when sign is +/- the buzzer doesn't stop buzzing
once triggered."

The band decides when an alarm that has started stops again: the reading
has to fall below `threshold - band`. The old band had a floor of
0.05 V, so for any threshold at or below 50 mV the stop level was zero or
negative, and `|reading| < 0` is never true — the tone latched on for
good. The "+" sign rule hid it, because a negative reading cleared the
alarm on the way past; with the "±" rule the reading stays negative and
the latch shows.

The ceiling is the other half of the same rule. A band of a quarter of
the threshold is wide enough to stop the chatter of a noisy reading and
narrow enough that the alarm can still be stopped; the floor of 2 mV is
the resolution of the millivolt threshold, so a threshold below it is
still usable.

The threshold text follows the same idea (see [0026](0026-the-threshold-shows-the-value-it-has.md)):
the value shown is the value in force.

## Consequences

- A 12 mV threshold has a 2 mV band: the alarm stops below 10 mV.
- The band never exceeds a quarter of the threshold, so the alarm always
  has somewhere to stop.
