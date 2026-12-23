# 0001 — Clear must come back to F4, and Buzz moves to the F5 slot

**Status:** open, on `feature/beep-threshold`
**Severity:** critical — a button the firmware has always had is gone
from a whole function, with no replacement.

## Where

- `lib/app/app.c` — `app_key()`'s `case KEY_F4`, and `app_build_view()`'s
  key column.
- `lib/app/app.h` — `app_f5_t`.

## What happens

On the measure screen in **DC volts** (not dual, not power), the fourth
softkey is **Buzz**, and the **CLEAR** button is gone.

Before Buzz, the fourth softkey was **CLEAR** everywhere on the measure
screen. It cleared the statistics and the graph:

```c
case KEY_F4: stats_reset(a); graph_reset(a); if (a->power) app_power_clear(a); break;
```

That is what makes the **statistics** (MATH → STATS: MIN, MAX, AVG) and
the **mini trend / mini histogram** start afresh. With Buzz in the way,
in DC volts there is **no way to clear the statistics at all** — the
button the firmware has always had, in the function where the statistics
are collected, is simply absent.

The owner found this the hard way:

> Critical: moving the clear button impacts other uses, specifically
> clearing math calculations, I didn't realize it was used there. We must
> move Clear back to a dedicated soft button.

### Confirmed in the host test

On the measure screen in DC volts, with the statistics collected
(`app.st_n == 4`):

```
DCV  F4 label=Buzz
stats: st_n=4
after F4: st_n=4 buzz_menu=1
```

The fourth softkey reads **Buzz**, F4 opens the Buzz submenu, and the
statistics are **not** cleared. There is no other way to clear them in
DC volts.

## What should happen

**CLEAR goes back to F4**, on the measure screen, in every function, as
it was.

**Buzz moves to the F5 slot**, as one of the rotating buttons the
**Utility → F5 KEY** row already offers (SPEED, BEEPER, THEME, and now
BUZZ). That slot is configurable, it is already a modal-opening shortcut,
and it is the one softkey that is not needed by the function it is on.

## Cause

`app_key()`'s `case KEY_F4` was made function-conditional to give Buzz a
home on the measure screen:

```c
case KEY_F4: if (a->fn == MEAS_DCV && !a->dual && !a->power) {
                   buzz_button(a);                    /* B64: the Buzz button */
                   break;
               }
               app_clear(a); if (a->power) app_power_clear(a); break;
```

and `app_build_view()` gave the column slot 3 to Buzz in the same
condition, with CLEAR as the fallback. The condition is not the problem;
**taking a softkey that other features depend on** is.

## Fix

1. `app_key()`: `case KEY_F4` goes back to `app_clear(a)` always.
2. `app_build_view()`: slot 3 is **CLEAR** again, always.
3. Add `F5_BUZZ` to `app_f5_t`, and the label "BUZZ" to the Utility →
   **F5 KEY** row's list. The F5 shortcut's handler opens the Buzz
   submenu when the shortcut is `F5_BUZZ`, like it opens the speed and
   theme modals.
4. The F5 slot's value shows the Buzz threshold when the alarm is armed,
   the way the old button did, so the state is visible without opening
   the submenu.
5. Buzz is DC-volts only, so in other functions the F5 slot offers the
   other shortcuts (as it does now) and Buzz is simply not among them.

## Tests

- A host test that F4 on the measure screen in DC volts **clears the
  statistics** and does **not** open the Buzz submenu: `app.buzz_menu`
  stays false, `app.st_n` goes back to 0.
- A host test that the fourth softkey of the measure screen in DC volts
  reads **CLEAR**, not **Buzz**.
- A host test that Utility → **F5 KEY** cycles through SPEED, BEEPER,
  THEME, BUZZ, OFF, and that choosing BUZZ puts **Buzz** on the fifth
  softkey and opens the submenu when it is pressed.
- **Bench:** the statistics clear from F4 in DC volts; the Buzz submenu
  opens from the F5 softkey when the shortcut is set to BUZZ.

The bench card **T-BEEP-ALARM** in `docs/test-plan.md` is written
against the present arrangement, so steps 1, 2, 7, 8 and 12 have to be
rewritten when this is fixed:

- step 1 says "The fourth button on the measure screen reads **Buzz**,
  and its value **Off**" — it becomes the F5 softkey, and only when the
  shortcut is set to BUZZ;
- step 2 says "Press **Buzz**: the whole right column becomes Buzz /
  Thres / Step / Sign / Back" — the way in changes;
- steps 7 and 8 talk of "the **Buzz** (F1)" inside the submenu and "the
  Buzz button shows the threshold with its sign" — the second one names
  a button that is no longer on the measure screen;
- step 12 says "the button on the measure screen follows (+5.0V)".

The card should also gain a step for **CLEAR in DC volts** clearing the
statistics, since that is what this defect is about.

## The user guide

`docs/features.md` documents the present arrangement, so it changes with
the fix:

- the softkey table's **F4** row, which now reads "**Buzz** in DC volts
  (below); elsewhere, clear the statistics and the graph", goes back to
  "clear the statistics and the graph";
- the **F5** row gains **Buzz** as one of the shortcut choices;
- the Buzz section's opening, "**Off** while the alarm is off, and the
  threshold itself once it is armed ... Press it and the whole right-hand
  column becomes the Buzz submenu", has to say **which** button opens it
  — the F5 softkey, when the shortcut is set to BUZZ.

## Notes

- **The F5 label list is written in two places**, and both have to change:
  `lib/app/menu.c` (the Utility row's value) and `lib/app/setreg.c`
  (the enum's option texts, which the Link page and `SYST:SETT:LIST?`
  show):

  ```c
  static const char *const f5[] = { "SPEED", "BEEPER", "THEME", "OFF" };
  ```

  They should become one shared table, or the two will drift.
- `f5_key` is already an `SR_ENUM` setting exposed to the Link page and
  through `SYST:SETT`, so a new choice needs no new plumbing — but the
  stored value is an index, so **adding a choice in the middle renumbers
  the ones after it**. A record written before the change would then mean
  something else. Put **BUZZ** at the end (before OFF), or bump the
  record's version.
- The owner's notes also ask for the function symbols (⎓ DC, ∿ AC, Ω,
  continuity, diode) on the function display. That is a **separate
  change**, not part of this fix, and it is not in this folder.
- The F5 slot is already configurable per the owner's own request, so
  making Buzz one of its choices needs no new setting machinery: only a
  new entry in `app_f5_t`, its label, and its handler.
- `app_f5_t` is stored in the settings record, so a new value has to be
  read with a range check, like the others
  (`lib/app/settings.c`). A record written by an older firmware holds a
  smaller index and must still load.
