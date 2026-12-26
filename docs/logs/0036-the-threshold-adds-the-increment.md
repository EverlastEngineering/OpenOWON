# 0036 — The threshold adds the increment, it does not snap to a grid

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0001](../current-defects/0001-adding-a-step-rounds-the-threshold.md)
**Refines:** [0026](0026-the-threshold-shows-the-value-it-has.md)

## Decision

**Adding a step adds it to the value the threshold has.** The threshold
is no longer put on the increment's grid before the step is added.

| Threshold | Increment | Up | Down |
| --- | --- | --- | --- |
| 1200 mV | 1 V | **2200 mV** | 200 mV |
| 995 mV | 10 mV | 1005 mV | **985 mV** |
| 90 mV | 1 V | 1090 mV | 0 mV |

The value is still clamped to zero and to the meter's top range
(1000 V).

**The display rule of decision 0026 is unchanged:** the threshold shows
the value it really has — 90 mV reads `0.09V`, not `0.0V` — and it is
now also the value that is stepped.

## Why

The owner's words:

> if I have the threshold set to 1200mV, and the step is 1V, pressing up
> with set the threshold to 2000mV. That is incorrect, it should always
> just add the values so the result should be 2200mV. This happens
> across all ranges and values, I believe, for example at 995mV and step
> of 10mV, going down produces 980mV which is wrong. It should result in
> 985mV.

The old rule put the threshold on the increment's grid first, so the part
of the value the increment could not show was thrown away before the step
was added. 1200 mV with a 1 V step became 1000 mV, and then 2000 mV.

The rule was chosen for a reason, and the reason is worth keeping: the
threshold is a number the owner sets by eye and then relies on, and a
value that drifts off the increment's grid is one the owner cannot
predict. **But the owner has now said what the value should be**, and it
is the value they set, plus the increment. The threshold does not have
to be a multiple of the increment to be useful: the increment is how
fast it moves, not what it must be.

The old rule also had an awkward consequence: 995 mV with a 10 mV step
**down** gave 980 mV, which is not "995 minus 10" by any reading, and it
was the same 5 mV of the value lost on the way down as on the way up.

### What is kept from decision 0026

The **display** rule: the threshold shows the value it really has. 90 mV
reads `0.09V`, not `0.0V`, and after a step it reads `1.09V` — the
value it has, not a grid-rounded approximation of it. The two rules were
joined in 0026; they are now separate. The display rule is the one the
owner asked for by name ("we should show the real value in V"), and it
is the one that keeps the setting honest.

## Consequences

- `buzz_thresh_move()` adds the increment to `a->buzz_th_mv` directly.
- The **Utility menu's** BUZZ THRESHOLD row already added the increment
  without snapping, so the two paths agreed only by accident before:
  the submenu snapped and the menu did not, and the owner's report was
  of the submenu. They now agree by construction. A new host test
  (`test_buzz_threshold_adds_the_step`) checks both.
- `test_buzz_threshold_precision` asserted the old rule (90 mV + 1 V =
  1.0 V) and now asserts the new one (90 mV + 1 V = 1.09 V). The
  display half of that test — 90 mV reads `0.09V` — is unchanged.
- The threshold's **stored value** is unchanged: it is still in
  millivolts, so a stored 5.0 V is still 5000 and a stored 12 mV is
  still 12. Nothing that was saved before this change reads differently
  after it; only the stepping does.
- Decision 0026 is not rewritten — the log is append-only — but it
  carries a note that its grid rule was superseded by this one.
