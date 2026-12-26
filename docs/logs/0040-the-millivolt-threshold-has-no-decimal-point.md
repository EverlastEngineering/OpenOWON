# 0040 — The millivolt threshold has no decimal point

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0007](../current-defects/0007-mv-does-not-need-a-decimal-point.md)
**Refines:** [0021](0021-the-threshold-is-in-millivolts.md) and [0026](0026-the-threshold-shows-the-value-it-has.md)

## Decision

**In millivolts the threshold is written without a decimal point.**

| Threshold | Reads |
| --- | --- |
| 12 mV | `12mV` |
| 90 mV | `90mV` |
| 999 mV | `999mV` |
| 0 mV | `0mV` |
| 1 V and above | `5.0V`, `1.09V` — unchanged |

The volts keep their decimals: there the value is written to the
millivolt (decision 0026), so 1.09 V is a value the meter really has.

## Why

The owner's words:

> when i set the thres to a mV scale value, like 12mV, it shows 12.0mV
> but there is no way to set a 0.1mV. At the mV scale, we should not
> show a decimal place ever, I think.

The decimal point was promising a precision the meter cannot deliver.
The threshold is stored in millivolts, and the finest increment is
1 mV, so **0.1 mV is not a value the user can set**: a threshold of
12.0 mV and a threshold of 12 mV are the same number, and the display
made them look like two. A user reading "12.0mV" reasonably expects a
tenth of a millivolt to be meaningful; it is not.

The other half of the problem is the missing resolution. With the
finest increment at 1 mV, a threshold can only be set to a whole
millivolt, so the display should show a whole millivolt. The decimal
point is dropped for the same reason the step ladder starts at 1 mV:
that is the finest thing the setting can hold.

### Why the volts keep theirs

In volts the value is written **to the millivolt** (decision 0026), so
the decimals there are real precision the user can set and see: 1.09 V
is 1090 mV, and the meter can be set to 1090 mV. Dropping the decimals
there would throw away what decision 0026 was decided to keep. The rule
is not "the threshold has no decimal point" — it is "**the threshold
shows the precision it can hold**", and in millivolts that is a whole
millivolt.

### The rule in one line

**The unit's own resolution sets the number of decimals:** under 1 V
the unit is millivolts and the resolution is 1 mV, so no decimal point;
at 1 V and above the unit is volts and the value is written to the
millivolt.

## Consequences

- `buzz_thresh_text()` writes `%lumV` under 1 V, instead of `%lu.0mV`.
  The volts are unchanged.
- The **Utility menu's** BUZZ THRESHOLD row read the threshold in volts
  with its own code, which wrote `0.0V` for anything under 1 V — the
  same complaint, in the other unit. It now calls the same function as
  the submenu, so the two rows always agree and the menu row shows
  `12mV` too.
- The stored value is unchanged: the threshold is still in millivolts.
  Nothing that was saved before this change reads differently after it;
  only the text does.
- Decisions 0021 and 0026 are not rewritten — the log is append-only —
  but 0026's "in millivolts it is exact: `90.0mV`" is superseded by
  this one.
- Two host tests (`test_buzz_millivolts` and
  `test_buzz_millivolts_have_no_decimal_point`) check the new text.
- `docs/features.md` and the bench card (`docs/test-plan.md`, step 5)
  say so.
