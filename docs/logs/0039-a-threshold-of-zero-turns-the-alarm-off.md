# 0039 — A threshold of zero turns the alarm off

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0006](../current-defects/0006-buzz-stuck-on.md)
**Refines:** [0021](0021-the-threshold-is-in-millivolts.md)

## Decision

**A threshold of zero turns the alarm off.**

The threshold is clamped at zero, and zero was already "no threshold":
there is nothing to sound, so the alarm could never be armed at zero and
the Buzz row could not be turned on. What was missing was the other
half — the alarm stayed **armed** when the threshold was stepped down to
zero, so the row read **ON** with nothing behind it, and **Buzz** (F1)
toggled a flag that had nothing to sound.

The rule is now: **stepping the threshold to zero disarms the alarm.**
The row reads **Off**, the alarm is silent, and the alarm can always be
turned off again — by pressing **Buzz** while it is armed, or by
stepping the threshold down to zero.

The same rule already existed on the other paths that set the threshold
(the Utility menu's row, `SYST:SETT buzz_threshold` and
`VOLTage:BUZZ:THREshold`): they all cleared the armed flag when the
threshold went to zero. The submenu's own path did not, so the rule was
in the code in four places and in the submenu in none. It is now in the
submenu too, and the four paths agree.

## Why

The owner's words:

> when you have Buzz on and set thres to 0, you cannot turn buzz off.
> expected behaviour; setting threshold to 0 turns buzz off.

The alarm cannot be on with a threshold of zero — there is no level to
compare the reading against, and `buzz_over()` already returns false
when the threshold is zero. So the armed flag was claiming an alarm
that could not sound: the row said **ON**, the tone never came, and the
only way to make the row read **OFF** was to press F1, which toggled a
flag whose off state looked exactly like its on state.

That is a display that lies about its own state, and it is worse than
that: because the flag was armed but the alarm silent, the user could
not tell from the screen whether the alarm was on, and could not tell
from the sound whether it was working.

### Why zero and not a separate off switch

A separate switch would be a second thing to keep in step with the
threshold: a threshold of zero with the alarm armed would be a state the
meter could be in and would have to explain. **Zero means off** has
one rule and no extra state, and it is what the owner asked for.

The threshold cannot go below zero, so zero is reachable and reachable
only from above: the user steps the threshold down to it deliberately.
There is no way to get to zero by accident.

## Consequences

- `buzz_thresh_move()` clears `buzz_armed` when the threshold reaches
  zero, as the Utility menu's row and the two remote paths already did.
- The **Buzz** row (F1) still toggles the alarm, and it still does
  nothing at a threshold of zero — there is nothing to sound, so the
  row reads **Off** and stays off until the threshold is set again.
- The stored value is unchanged: the threshold is still in millivolts,
  and the armed flag is still the flag it was. A meter whose threshold
  was already at zero and whose alarm was armed now comes back
  disarmed, which is the honest state.
- A new host test (`test_buzz_zero_threshold_turns_the_alarm_off`)
  checks that the alarm comes off with the threshold, that the row
  reads **Off**, and that the alarm can be turned on and off again
  afterwards.
- `docs/features.md` and the bench card (`docs/test-plan.md`, step 7b)
  say so.
