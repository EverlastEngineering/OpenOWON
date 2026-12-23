# 0030 — Clear is F4 again, and Buzz is one of the F5 shortcuts

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0001](../current-defects/0001-clear-must-come-back-to-f4.md)
**Refines:** [0016](0016-the-buzz-submenu-replaces-the-column.md) and [0025](0025-the-hint-under-the-reading-says-what-the-keys-will-do.md)

## Decision

**CLEAR is the fourth softkey on the measure screen again**, in every
function, as it was before Buzz.

**Buzz is one of the F5 shortcuts**: Utility → **F5 KEY** gains a
**BUZZ** choice, and with it chosen the fifth softkey is **Buzz** in
plain DC volts, opening the Buzz submenu.

**Clear is not in the View modal's list any more.** The list is the five
view modes and nothing else.

**The stored value of the F5 shortcut keeps its number.** `F5_BUZZ` is
appended *after* `F5_OFF` in `app_f5_t`, so the older choices keep the
values the settings record already holds; the Utility menu cycles
through its own order (SPEED, BEEPER, THEME, BUZZ, OFF).

## Why

The owner's words:

> Critical: moving the clear button impacts other uses, specifically
> clearing math calculations, I didn't realize it was used there. We must
> move Clear back to a dedicated soft button. For now, we make the Buzz
> button one of the rotating buttons in the F5 slot, which is already
> configurable via the Utility menu.

CLEAR was not the Buzz button's to take. It clears the statistics —
MIN, MAX and AVG — and the graph, and the statistics are collected in
DC volts, which is exactly where Buzz put itself. With Buzz on F4 there
was **no way to clear the statistics in DC volts at all**. The
user guide documents `F4 | clear` on the graph screen too, so the button
the manual describes had gone from the screen.

The F5 slot is the right home for Buzz: it is already a rotating choice
from the Utility menu, it is the one softkey that no function needs for
itself, and a feature that is edited rarely does not belong on the
measure screen's most-used row.

Clear was also in the View modal's list, which put the same action in
two places with two ways in. With CLEAR back on its own softkey, the
modal lists only the views.

## Consequences

- `app_key()`'s `case KEY_F4` is `app_clear(a)` again, with no
  function-conditional Buzz.
- `app_build_view()`'s measure screen fills slot 3 with **CLEAR**, and
  slot 4 with the F5 shortcut's label and value — **Buzz** with the
  threshold and its sign when the alarm is armed.
- `f5_shortcut()` opens the Buzz submenu for `F5_BUZZ`, but **only in
  plain DC volts**: the alarm is for plain DC volts only
  ([0012](0012-the-alarm-is-plain-dc-volts-only.md)), so elsewhere the
  slot is left empty rather than offering a button that does nothing.
- The View modal lists five modes; `buzz_view_name[]` lost its **Clear**
  entry and the count went from six to five.
- `app_f5_t` gained `F5_BUZZ` **after** `F5_OFF`, because the value is
  stored in the settings record (byte 48) and the enum says "append
  only". A record written before this change holds 3 for OFF, and 3
  must keep meaning OFF.
- **The F5 shortcut's names are written in two places** — `lib/app/menu.c`
  for the Utility row and `lib/app/setreg.c` for the enum's option texts
  (which the Link page and `SYST:SETT:LIST?` show). Each carries a
  comment saying so. They should become one shared table, but a bug fix
  changes as little code as it can, so it is left for a later change.
- The bench card's steps 1, 2, 7, 8 and 12 were written against the old
  arrangement and were rewritten.
