# 0027 — The Range key always changes the unit

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the Range key in [0020](0020-the-range-key-is-ok.md)

## Decision

In the Buzz submenu the Range key **always switches the unit** between
millivolts and volts, on every row. It never closes the submenu. The
submenu is left with the Back key (the fifth softkey), which is what
the column says.

The Range key keeps its other meanings: it is OK in a modal (it closes
it), and it toggles auto/manual ranging on the measure screen.

## Why

The owner's words: "the range button that closes a modal is excellent,
like the Step modal. However, when it THEN closes the sub menu for the
buzzer on step but not on thres, that's confusing, so let's make Range
always change the range."

A key that does one thing in one place and another thing two rows away
is a trap: the owner pressed it to switch the unit on the Step row and
found themselves back on the measure screen. One key, one job, in one
place.

The owner also asked, in the same round, for the Range key to be a
shortcut for Back in a submenu; that was the earlier round's rule
([0020](0020-the-range-key-is-ok.md)), and this decision replaces it:
Back is on the softkey that says Back, and the Range key is the unit.

## Consequences

- The Buzz submenu's fifth softkey is Back, and only that closes it.
- The unit switch applies to the threshold and the step ladder together:
  in millivolts the ladder is 1 mV, 10 mV, 100 mV, 1 V; in volts it is
  0.1 V, 1 V, 10 V, 100 V.
