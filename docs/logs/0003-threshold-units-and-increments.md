# 0003 — Threshold units and the increment steps

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The threshold is held in **0.1 V steps** in a `uint16_t`
(`beep_th_dv`), so 5.0 V is 50 and 1000.0 V is 10000. Zero means "not
set yet".

The increment is one of four values, held as an index into a table
(`beep_step`):

| Index | Increment | In 0.1 V units |
| --- | --- | --- |
| 0 | 0.1 V | 1 |
| 1 | 1 V | 10 |
| 2 | 10 V | 100 |
| 3 | 100 V | 1000 |

The threshold cannot go above **1000.0 V**, the meter's top DC volts
range, and cannot go below 0.1 V (the smallest increment): a threshold of
0 V would mean "always beep", which is not a threshold.

## Why

0.1 V steps are the finest the meter can show on its 500 mV range and
cost nothing in memory: 1000.0 V needs 10000, which fits a `uint16_t`
with room to spare. The meter has no range above 1000 V, so a threshold
there could never be reached.

The four increments are the owner's list, unchanged: "The valid increment
values are 0.1V, 1V, 10V, 100V". A table of four is small enough to draw
as text.

## Rejected

- **Volts in a float.** The settings record is bytes, and a float would
  cost four bytes and a rounding rule; 0.1 V steps are exact integers.
- **More increments (0.01 V, 0.5 V).** The meter's finest DC volts
  resolution is 0.1 V on the low ranges; finer steps would set a
  threshold the meter cannot resolve.
- **A maximum of 100 V.** The meter reads 1000 V, and a pinout alarm on
  a 400 V bus is a real use.

## Consequences

- `app_beep_step_dv[]` and `app_beep_step_text[]` hold the table; the
  menu and the setup screen read the same one.
- The threshold row in the Utility menu steps in the same 0.1 V units, so
  the menu and SCPI agree.
