# 0021 — The threshold is in millivolts, with a mV/V unit

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the units in [0003](0003-threshold-units-and-increments.md)

## Decision

The threshold is stored in **millivolts** (a uint32), so 12.0 mV and
5.000 V are both exact, and the unit it is shown in — mV or V — is a
stored choice.

| Mode | The threshold reads | The increment ladder |
| --- | --- | --- |
| V | to 0.1 V: "5.0V" | 0.1 V, 1 V, 10 V, 100 V |
| mV | to 1 mV: "12.0mV" | 1 mV, 10 mV, 100 mV, 1 V |

The Range key, with *Thres* selected, switches the unit. The increment
is an index into the current ladder, so the two units have their own
four steps; switching the unit changes the step (0.1 V becomes 1 mV),
not the threshold.

## Why

The owner's words: "We need to account for mV vs V in the threshold. I
propose we allow the Range button when 'thres' is selected to switch
between mV / V, as well as show the selection as part of the output on
Thres and Step, for example showing 12.0mV on Thres and Step showing
1mV."

A pinout is often a logic level, not a rail: 1.8 V, 3.3 V, 12 mV. With
the threshold in 0.1 V steps, 12.0 mV was not even representable, and
the finest step (0.1 V) was a hundred times coarser than the value
being set. Millivolts fix both, and the unit choice lets the screen
show the number in the unit the owner is thinking in.

The ladder follows the unit because it is the unit's own decades: in
volts you want tenths, in millivolts you want units.

## Consequences

- The settings record grows to 64 bytes: the threshold takes four bytes
  (56..59), the step index 60, the sign 61, the power-up row 62 and the
  unit 63.
- `SYST:SETT buzz_threshold` is now in millivolts; the SCPI command
  `VOLT:BUZZ:THRE` still takes volts.
- The threshold's text always has one decimal ("5.0V", "12.0mV"); the
  increment's has none ("1mV", "0.1V"), as before.
