# 0004 — The Range key closes the Step modal without changing anything

**Status:** open, on `feature/beep-threshold`
**Severity:** critical — a key press has no effect the first time, and
the modal and the hint can never be seen together.

## Where

- `lib/app/app.c` — `app_key()`'s `case KEY_LEFT` handling of the
  Buzz submenu, and `buzz_modal_key()`.
- `lib/app/app.c` — `buzz_menu_key()`'s `case KEY_LEFT`.

## What happens

In the Buzz submenu, on the **Step** row:

1. The **STEP** modal opens, listing the increments (100V, 10V, 1V,
   0.1V).
2. The owner presses the **RANGE** key, expecting the unit to change
   (docs/logs/0027: "the Range key always changes the unit").
3. **The modal closes.** The unit does **not** change. The hint appears
   ("raise step / mV / V / lower step").
4. Pressing **RANGE** a **second** time changes the unit — but the modal
   is closed by then, so the change is not shown in the modal's list.

So the RANGE key needs **two presses** to do the one thing it is there
for, and the first press appears to do nothing.

The owner:

> Currently, with the modal showing while adjust the Step, pressing Range
> once hides the modal, shows the hints but doesn't actually change the
> range until you press it a second time. This is as designed, but a
> poor experience so let's change it. Instead lets do this: while
> adjusting step, the modal should show and the hints should display at
> the same time. Pressing range will instantly change the range and will
> show in the step modal.

### Seen in the simulator

`docs/current-defects/repro/repro-step-modal.sim` reproduces it:

```sh
make -s -C tools sim && ./build/meter-sim docs/current-defects/repro/repro-step-modal.sim
```

- `build/dbg-d4-step-modal.bmp` — the submenu with the STEP modal up.
  The hint is **not** shown: the modal is drawn over the area the hint
  would use, and the drawing code is exclusive (`if (v->buzz_modal)
  {...} else { if (v->hint_on) {...} }`).
- `build/dbg-d4-after-left.bmp` — after one RANGE press: the modal is
  gone, the hint is there, and the threshold still reads **5.0V**
  (volts): the unit has not changed.
- `build/dbg-d4-after-left2.bmp` — after the second press: the unit has
  changed, but the modal that would have shown it is long closed.

## What should happen

- **The modal and the hint are shown at the same time.** The hint says
  what the arrows and the RANGE key will do with the selected row; the
  modal is the list of the values. They are not rivals.
- **The RANGE key changes the unit immediately**, even with the modal
  up — one press, one effect.
- **The change is visible in the modal**: the ladder changes with the
  unit, from (100V, 10V, 1V, 0.1V) to (1V, 100mV, 10mV, 1mV).
- The modal must still close on a key that is not its own, so the
  submenu's other keys (Buzz, Thres, Sign, Back) keep working.

## Cause

Two separate rules collide.

**The RANGE key closes the modal.** `app_key()` gives the modal first
refusal on the RANGE key:

```c
if (a->buzz_menu) {
    if (a->buzz_modal) {
        if (k == KEY_LEFT) { buzz_modal_hide(a); return; }    /* OK */
        if (buzz_modal_key(a, k)) return;
    }
    buzz_menu_key(a, k);
    return;
}
```

This is the round-1 rule (docs/logs/0020): the RANGE key is **OK** in a
modal. The round-3 rule (docs/logs/0027) then made the RANGE key **the
unit** in the submenu. The two cannot both hold on the same key press:
the modal's rule runs first and returns, so the unit rule never gets
its turn.

**The hint and the modal are mutually exclusive.** `draw_screen()`
draws one or the other:

```c
if (!v->buzz_modal) {                /* the modal covers these while it is up */
    if (v->hint_on) { ...the hint... }
    else { ...the sub-lines... }
}
```

and the modal is drawn at `mx = 176, my = 150`, which is where the hint's
lines are (`y = 160, 184, 208`).

## Fix

The owner's rule, which resolves both halves:

1. **In the Buzz submenu, the RANGE key is the unit — always**, including
   while a modal is up. The "RANGE closes the modal" rule applies to the
   modals that are *not* the submenu's own: the VIEW, SPEED and THEME
   modals, which are opened over the measure screen. The submenu's own
   STEP modal has a row of its own (Step), and the RANGE key is that
   row's unit switch.
2. **The STEP modal's ladder follows the unit** — it already does
   (`buzz_modal_apply()` and the item list read `a->buzz_mv`), so with
   the unit change reaching the modal, the list updates in front of the
   user.
3. **The hint and the modal are drawn together.** The modal moves to
   the right, clear of the hint's three lines, or the hint moves up
   under the reading and the modal to the right of it. The modal is 210
   px wide and the screen is 480: the hint's text starts at x = 76 and
   runs to about x = 210, so the two need the width between them.

The size of the STEP modal matters here: with the hint beside it, the
modal has to fit in the space left of the rail (388 px) and clear of the
hint.

## Tests

- A host test that in the Buzz submenu with the **STEP modal open**, one
  **RANGE** press changes the unit (`app.buzz_mv` flips) **and** the
  modal is **still open** (`app.buzz_modal` is true).
- A host test that the STEP modal's items change with the unit: in
  millivolts the list is (1V, 100mV, 10mV, 1mV).
- A host test that the hint is on (`app.view.hint_on`) **while** the
  modal is up.
- A host test that the RANGE key still closes the VIEW, SPEED and THEME
  modals over the measure screen.
- **Bench:** in the submenu, on the Step row, open the modal and press
  RANGE once: the unit changes at once and the list changes with it.

## The user guide

`docs/features.md` says, of the Buzz submenu:

> **The RANGE key** under the display is the **OK** of a list: it closes
> one. In the Buzz submenu it switches the threshold between **mV** and
> **V**, on every row of the submenu.

and, of the lists in general:

> **Lists beside the keys.** ... the **RANGE key** closes the list.

Both sentences have to change: in the Buzz submenu the RANGE key is the
unit **even with a list up**, and the list is shown **beside** the hint
rather than instead of it.

## Notes

- The existing host test `test_buzz_range_key` asserts the present
  behaviour — that the RANGE key closes the modal and *then* changes the
  unit on a second press. It will have to be rewritten to the new rule.
- The decision log needs a new entry that supersedes docs/logs/0020 for
  the submenu's own modal: the RANGE key is OK in the modals over the
  measure screen, and the unit in the Buzz submenu.
- The owner also wants the hint to be a **standard**, not a Buzz special
  (docs/logs/0025). Any submenu whose rows take the arrows or the RANGE
  key fills the same three lines, so the "modal and hint together" rule
  has to be general, not special-cased for the STEP modal.
