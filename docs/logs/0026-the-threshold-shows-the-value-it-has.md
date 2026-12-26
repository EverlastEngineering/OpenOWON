# 0026 — The threshold shows the value it has, and the defaults

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)

## Decision

**The threshold shows the value it really has.** In volts it is written
to the millivolt: 90 mV reads `0.09V`, not `0.0V`. In millivolts it is
exact: `90.0mV`.

> **Superseded in part** by
> [0040](0040-the-millivolt-threshold-has-no-decimal-point.md) (2026-12-23):
> in millivolts the threshold is written **without a decimal point** —
> `90mV`, not `90.0mV` — because the finest increment is 1 mV and a
> tenth of a millivolt cannot be set. The rule in volts — the value is
> written to the millivolt — is unchanged and still stands.

**Stepping drops what the increment cannot show.** The threshold is first
put on the increment's grid, then the step is added: 90 mV with a 1 V
step goes up to 1.0 V, not to 1.09 V.

> **Superseded in part** by
> [0036](0036-the-threshold-adds-the-increment.md) (2026-12-23): the
> threshold now **adds** the increment to the value it has, so 90 mV with
> a 1 V step goes up to **1.09 V**. The display rule above — the
> threshold shows the value it really has — is unchanged and still
> stands.

**A new meter starts with a threshold of 5 V, a step of 1 V, the positive
sign and the buzzer off.**

## Why

The owner's words: "if I select 90mV and switch to V, it shows 0.0V. is
it REALLY 0 or is it 0.09V? there is a rounding error, we should show
the real value in V, so show more precision, then truncate the least
significant digit if the user adjusted, so going up 1V from 0.09V would
go to 1.0V and drop the 90mV from the calculation."

The threshold is a number the owner sets by eye and then relies on; a
display that rounds it away makes the setting a lie. Writing the value
to the millivolt shows what is stored, and putting the value on the
increment's grid before stepping keeps the arithmetic honest: the
increment is the step, so the value moves by whole steps.

The defaults come from the owner's words: "the default Threshold on new
installs should be 5V, 1V step, sign as + and buzzer off." A threshold
of 5 V is the one a bench worker wants first ("be doing a PINOUT
without looking to find Voltage on a circuit"), and the buzzer starts
off, because an alarm nobody asked for is a nuisance.

## Consequences

- `buzz_thresh_text()` writes up to three decimals: `5.0V`, `0.09V`,
  `12.34V`.
- The millivolt ladder (1 mV, 10 mV, 100 mV, 1 V) still shows `12.0mV`
  style, because in millivolts the value is exact.
- The threshold never carries a part of the step it cannot show.
