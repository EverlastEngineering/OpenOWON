# 0019 — The measure screen's column, and Clear in the View modal

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the key layout in [0016](0016-the-buzz-submenu-replaces-the-column.md)

## Decision

The measure screen's column is back to stock's shape:

| Slot | Key | Does |
| --- | --- | --- |
| 1 | REL | unchanged |
| 2 | RANGE | auto ↔ manual range |
| 3 | VIEW | opens the View modal |
| 4 | Buzz | opens the Buzz submenu |
| 5 | the shortcut | SPEED (default), BEEPER or THEME |

**Clear** moves into the View modal, after the view modes, and does what
the key used to: clear the statistics and the graph.

## Why

The owner's words: "Let's bring the Range button back and move Buzz to
where Clear is on the main screen", and "add the now missing 'Clear'
into that modal".

RANGE was on the screen for a reason — the panel has a dedicated Range
key, but the screen's own button is stock's and people expect it. Taking
it away for Buzz was a bigger change than the feature needed; putting
Buzz in the fourth slot, next to the other reading-side controls, keeps
the column recognisable and leaves a slot free for the View modal.

Clear is the odd one out: it is an action, not a value, and it is the
only one of the five that has no setting of its own. It has no business
holding a slot next to four value-bearing keys, and the View modal is
where an action belongs — it is another way of looking at the same
screen.

## Consequences

- The physical Range key keeps its auto/manual job on the measure screen.
- The View key opens a modal instead of cycling; the modal's list holds
  the modes and Clear.
