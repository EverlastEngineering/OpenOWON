# 0023 — VIEW and the F5 shortcut open modals

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Extends:** the value-selector modal in [0017](0017-the-value-selector-modal.md)

## Decision

Every list-valued control on the measure screen opens the same
value-selector modal:

| Key | The modal lists |
| --- | --- |
| VIEW | Numeric, Numeric + Graph, Numeric + Histogram, Graph, Histogram, Clear |
| the F5 shortcut, set to SPEED | High, Medium, Low, Very low, Ultra low |
| the F5 shortcut, set to THEME | the eight themes |
| the F5 shortcut, set to BEEPER | nothing: two states, so it toggles |

The modal opens in the same place every time — beside the key column,
below the big digits — so the title is always at the top, and the
popup never runs off the screen.

## Why

The owner's words: "we'll add modal to View and Speed to standardize the
experience", and "Let's try to add a modal for Speed with full language
used in the modal".

One widget for every list makes the panel predictable: the same key
opens the same kind of box, the same arrows work in it, and the same key
closes it.

The fixed place answers the owner's objection about the lower keys: "any
modal becomes challenging because the 'title' of the modal will be at
the bottom if we want it to align". Aligning the popup to the key would
put the title at the bottom for the lower rows; keeping one place for
all of them keeps the title at the top and the popup on screen. The
cost is that the popup is not directly beside the key that opened it —
the trade the owner was weighing.

The speed names are spelled out because the abbreviations (LOW, MID,
HIGH, VLO, ULO) are for the softkey's value box, not for a list the
owner is reading.

## Consequences

- The popup grows to 210 px wide, so "Numeric + Histogram" fits at the
  normal size.
- The View key no longer cycles; it opens the modal, and the modal's
  arrows change the view.
