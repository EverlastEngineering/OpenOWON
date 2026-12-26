# 0017 — The value-selector modal

**Date:** 2026-12-22
**Feature:** B64, the DC volts threshold alarm

## Decision

A row whose value is one of a **list** opens a **value-selector modal**
when it is pressed: a box drawn beside the key, with a header naming the
setting and the options listed under it, the current one in reverse
video.

- It is drawn by the app, immediately left of the softkey rail
  (x 236…386), bottom aligned with the slot of the key that opened it and
  clamped so it never reaches the big digits.
- UP/DOWN move the selection, and the value changes with it.
- Pressing the key again cycles to the next option and keeps the modal
  open. Any other key closes it.
- The bar graph and the line under the reading are suppressed while it is
  up; the modal is opaque and covers the unit's line.

A row with only **two** choices does **not** open a modal: it toggles.
The rule is a property of the row, not of the widget, so a two-state row
can still be given a modal when it needs more explanation.

## Why

The owner asked for it and named the model: "a submenu 'value selector'
modal would be ideal, as is the standard for most scopes with complex
interfaces… it also shows the levels in a small submenu box that is drawn
beside the button, with the current value highlighted by making the text
reverse", with a photo of a Rigol scope's "Coupling" popup.

The Rigol paradigm is worth copying because it puts the *options* next to
the value they change: the owner can see what else the row can be, not
just what it is now, and can pick from the list instead of counting
presses.

The modal is drawn by the app rather than by `lib/ui` for one reason: the
big digits are drawn in vertical strips and only changed cells are
redrawn, so anything over them is at the mercy of that fast path. The
modal is kept clear of them, and the two things it does cover (the bar
graph and the line under the reading) are already drawn by the app, so
the app can hide them for the duration.

The Rigol popup has a circular-arrow icon in its corner. This one has
nothing to point at: with live changes there is no previous value to
return to, and the firmware has no Cancel anywhere else either.

## Consequences

- The modal is new UI: a mode flag, a box to draw, and the reverse-video
  current entry.
- Two-state rows (Buzz, Sign) toggle in place and never open it.
- The threshold row has no list — it is a number, not a set of options —
  so it is edited with UP/DOWN directly, by the Step.
