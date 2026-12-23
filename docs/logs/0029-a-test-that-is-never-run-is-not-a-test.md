# 0029 — A test that is never run is not a test

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the round-4 fixes in [0024](0024-the-alarm-band-can-always-be-crossed.md) and [0026](0026-the-threshold-shows-the-value-it-has.md)

## Decision

The four round-4 regression tests are registered in the runner, and the
suite is checked for orphans: every `test_*` function defined in a test
file must have a `RUN_TEST(...)` line for it.

The alarm's own test now runs the board long enough to cover a display
window (3000 ms, not 800 ms).

## Why

`test_buzz_factory_defaults`, `test_buzz_alarm_always_stops`,
`test_buzz_threshold_precision` and `test_buzz_key_hint` were written
with the round-4 fixes and **never registered in the runner**. The
functions were in the file, so they compiled; the runner did not call
them, so they never ran. The latch fix, the threshold-precision fix, the
hint and the new defaults had therefore **never been executed** — the
build passed with them broken.

This is the same class of problem as the code-cave's
`extract-fonts.py` refusing to write an unconfirmed font: a thing that
looks checked is not checked. The difference is that a wrong table breaks
the display, while a test that never runs breaks nothing at all — it just
quietly stops being evidence.

The 800 ms run was a second, smaller instance of the same thing. The
alarm is judged at the display tick, so 800 ms was not long enough for
the tone to start at all: the test passed for the wrong reason. It was
caught by printing the app's state (the reading was still `-----` and the
tone had not begun), and the run was lengthened to cover a display
window.

## Consequences

- `test_buzz_alarm_always_stops` is meaningful: with both band clamps
  removed it fails at the "it stopped" assertion.
- The check for orphans is a one-liner over the test sources: the
  defined `test_*` functions against the `RUN_TEST(...)` calls.
- The rule for the future: a test is written in the same change as the
  fix it covers, and it is registered in the same change. A test that
  waits for a second change is a test that never runs.
