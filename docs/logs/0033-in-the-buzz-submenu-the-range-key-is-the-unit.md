# 0033 — In the Buzz submenu the Range key is the unit, and the hint and the list are shown together

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0004](../current-defects/0004-the-range-key-closes-the-step-modal.md)
**Refines:** [0020](0020-the-range-key-is-ok.md), [0025](0025-the-hint-under-the-reading-says-what-the-keys-will-do.md), [0027](0027-the-range-key-always-changes-the-unit.md) and [0032](0032-the-view-modal-stays-up-and-visible-on-every-view.md)

## Decision

**In the Buzz submenu the Range key is the unit, always — including
while the STEP modal is up. And the key hint and the list are shown
together, not one or the other.**

Two rules follow from this, and they replace the round-1 rule
([0020](0020-the-range-key-is-ok.md)) for the submenu's own modal:

| Where | What the Range key does |
| --- | --- |
| the Buzz submenu, **any row, any modal up** | switches mV ↔ V, and **the modal stays up** |
| a modal over the measure screen (VIEW, SPEED, THEME) | **OK** — closes it |
| the measure screen | auto ↔ manual range, as before |

And the layout:

- **The hint and the modal are drawn together.** The hint says what the
  arrows and the Range key will do with the selected row; the modal is
  the list of the values. They are not rivals, and neither hides the
  other.
- With the hint on, the modal moves **right of the hint's text**
  (`APP_BUZZ_MODAL_X_HINT`), so the two never cover each other. Without
  the hint it stays where it was (`APP_BUZZ_MODAL_X`), beside the key
  column.

## Why

The owner:

> Currently, with the modal showing while adjust the Step, pressing
> Range once hides the modal, shows the hints but doesn't actually change
> the range until you press it a second time. This is as designed, but a
> poor experience so let's change it. Instead lets do this: while
> adjusting step, the modal should show and the hints should display at
> the same time. Pressing range will instantly change the range and will
> show in the step modal.

Two rules were colliding. The round-1 rule gave the modal first refusal
on the Range key, so it closed the modal and the unit rule never got its
turn; the Range key then needed **two presses** to do the one thing it
is there for, and the first press looked like it did nothing. The
round-3 rule ([0027](0027-the-range-key-always-changes-the-unit.md)) had
already said the Range key is **always** the unit in the submenu.

The owner also asked for the hint and the modal together, because the
hint and the modal are two halves of the same control: the hint says
what the keys will do with the row that is selected, the modal is the
list of the values for that row. Showing one or the other leaves the
user guessing at half of it.

### Why only the submenu's own modal changes

The **VIEW, SPEED and THEME** modals are opened over the measure
screen, where there is no unit and no hint. The Range key is **OK**
there, and it still is: it closes the modal. That is the round-1 rule,
and it was right for those.

The submenu's **STEP** modal is different: it has a row of its own, and
the Range key is that row's unit switch. A list whose own row says
"mV / V" must do what it says when the key is pressed — the hint next to
the modal names the Range key and the unit on the same line. The modal
stays up because the change it made is **shown in the list**: the ladder
follows the unit, from (100V, 10V, 1V, 0.1V) to (1V, 100mV, 10mV, 1mV).

This is the same rule decision [0032](0032-the-view-modal-stays-up-and-visible-on-every-view.md)
settled for the VIEW list: **the user is never choosing from a list they
cannot see.** A list that closes on the very key press that changes one
of its values hides the change it just made.

### Why the modal moves rather than the hint

The hint's three lines sit at x = 12 (the key picture) and x = 76 (the
text), and the widest of them, "lower threshold", ends at about x = 207.
The screen is 480 wide and the key column starts at 388, so the room
right of the hint is 388 − 212 = 176 px.

That is narrower than the modal's usual 210 px, and the modal's widest
item ("Numeric + Histogram", 181 px at scale 2) would not fit in it.
That item is in the **VIEW** list, and the VIEW modal is opened over
the measure screen, where the hint is never on — so the narrow box is
only ever used by the **STEP** modal, whose items are the increments
("100mV" and the like) and are comfortably short. The rule is still
written generally, so a future list with a long name in the submenu
would need the item drawn at a smaller scale rather than a wider box.

Moving the **hint** instead would have meant moving the key pictures and
the three lines into the space under the reading, which is where the
reading's own sub-lines live (`v->sub`, `v->sub2`) and where the bar
graph sits. The hint is a fixed three-line block with a fixed place
(docs/logs/0025), and the modal is a popup that already has a place.

## Consequences

- `app_key()`'s Buzz-submenu branch sends the Range key to
  `buzz_menu_key()` **before** the modal sees it. The modals over the
  measure screen still get the Range key as **OK**.
- `draw_screen()` draws the hint whenever `v->hint_on` is set, and the
  modal on top of the screen's own content. The `!v->buzz_modal` guard
  now only covers the **sub-lines** (`v->sub`, `v->sub2`), which the
  modal does cover.
- `draw_buzz_modal()` takes its box from `v->hint_on`: the right-hand
  box when the hint is on, the usual one otherwise.
- The new geometry is in `app.h` as `APP_BUZZ_MODAL_X_HINT` and
  `APP_BUZZ_MODAL_W_HINT`, so a test can look at the same box the
  drawing code draws.
- The STEP modal's ladder already followed the unit
  (`buzz_modal_apply()` and the item list read `a->buzz_mv`), so the
  unit change reaching the modal was all that was needed for the list to
  change in front of the user.
- Two host tests asserted the old behaviour and were rewritten
  (`test_buzz_range_key`, `test_buzz_submenu_edits`); three new tests
  state the new rule: the unit changes with the modal up, the hint and
  the modal are together, and the Range key still closes the VIEW,
  SPEED and THEME modals over the measure screen.
- The hint is meant to be a **standard**, not a Buzz special
  (docs/logs/0025). The "modal and hint together" rule is now written
  into the drawing code as such: any submenu whose rows take the arrows
  or the Range key fills the same three lines, and any modal raised over
  that submenu moves to the same right-hand box.
