# 0037 — One step ladder, and the RANGE key is OK

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0002](../current-defects/0002-the-steps-menu-is-unintuitive.md)
**Supersedes:** the RANGE key's job in the Buzz submenu, from [0020](0020-the-range-key-is-ok.md) and [0027](0027-the-range-key-always-changes-the-unit.md), and [0033](0033-in-the-buzz-submenu-the-range-key-is-the-unit.md)
**Also supersedes:** the defect in [docs/current-defects/0004](../current-defects/0004-the-graph-shows-through-the-hint.md), by taking the hint off those screens

## Decision

**There is one increment ladder of six values, and the RANGE key is OK.**

The ladder, in millivolts, smallest first:

| Index | 0 | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- | --- |
| the increment | 1 mV | 10 mV | 100 mV | 1 V | 10 V | 100 V |

The STEP modal lists all six, largest first (the list runs from the
largest value down, per decision
[0022](0022-a-modal-lists-its-values-in-descending-order.md)):
**100V, 10V, 1V, 100mV, 10mV, 1mV**.

**The keys:**

| Where | What the RANGE key does |
| --- | --- |
| the STEP modal, in the Buzz submenu | **OK**: it closes the list and the focus goes back to the **Thres** row, so UP and DOWN edit the threshold again |
| the Buzz submenu, any other row | **Back**: the submenu closes, as the F5 Back softkey does |
| a modal over the measure screen (VIEW, SPEED, THEME) | **OK**: it closes it, as before |

**The threshold's unit follows its value**, so no key switches it: under
1 V it reads in millivolts ("12.0mV"), at 1 V and above in volts
("5.0V").

**The key hint is not drawn on the Buzz screens.** Its code stays, for a
future use of it.

## Why

The owner's words:

> the steps modal works well enough, but i keep clicking the range button
> anticipating it will be like clicking "ok" but in fact, it changes the
> range of the steps selection.
>
> Looking closer at the steps ranges, they overlap by two values, so
> there is actually only six overall values.
>
> I propose we put all 6 into a single step modal. at that point, the
> Threshold doesn't need a Range function either, so the range can
> return to being the exit button instead of changing the range of the
> threshold. it is currently solely a change of the UI when Range is
> "changed" so it's much simpler without a range change at all, I
> anticipate.
>
> When the step modal is open, up / down work and range becomes up /
> down and ok. When you click ok, "focus" should return to the Thres so
> that the user knows up / down will again edit the Thres. When a user
> presses Range while Thres is selected, it acts the same as the Back
> button on F5.

### Why one ladder

The two ladders were the millivolt decade (1 mV, 10 mV, 100 mV, 1 V) and
the volt decade (0.1 V, 1 V, 10 V, 100 V). They overlap at **1 V**, so
there were six values in all and eight entries to choose from — two
ways of naming two of the same numbers.

The unit switch existed only to pick between the two ladders, and the
ladder picked by the unit was the one the owner wanted anyway. With one
ladder there is nothing for the switch to do.

**Nothing is lost.** The old volt decade was 0.1 V, 1 V, 10 V, 100 V and
the old millivolt decade was 1 mV, 10 mV, 100 mV, 1 V; the two overlap
at **1 V**, so there were six values in all. **100 mV is the 0.1 V step**,
so the new ladder holds every value the two old ladders held:
1 mV, 10 mV, 100 mV (= 0.1 V), 1 V, 10 V, 100 V.

### Why the RANGE key is OK

The RANGE key was the unit (decision
[0027](0027-the-range-key-always-changes-the-unit.md)), and before that it
was OK (decision [0020](0020-the-range-key-is-ok.md)). The two collided:
the modal's rule ran first and closed the list without changing
anything, so the key took two presses to do the one thing it was there
for (decision [0033](0033-in-the-buzz-submenu-the-range-key-is-the-unit.md)).

**With one ladder the unit rule has nothing to do**, so the RANGE key
can be what the owner expected it to be: OK. The owner reached for it as
an OK every time, and it was never one.

### Why the focus goes back to Thres

The owner asked for it, and for a good reason: **UP and DOWN edit
whatever row is selected**, so a list closed on the Step row would leave
the arrows pointing at the step, and the next UP press would change the
step rather than the threshold. The focus going back to Thres says, in
the only way the screen can, "the arrows are on the threshold now".

### Why the threshold's unit follows the value

With the RANGE key free to be OK, nothing was left to switch the unit
with. The unit has to be decided by something else, and the **value** is
the obvious thing: a pinout threshold is often a logic level (1.8 V,
3.3 V) or a signal (12 mV), and the unit that reads it best is the one
its magnitude calls for.

It also matches what the owner asked to see: "showing 12.0mV on Thres".

### Why the hint comes off

> As much as I love the UI around the up, down and Range buttons, they
> interfere with the graph as well, and we won't need them. I propose we
> keep them in the code for future use if needed, but remove them from
> these screens.

The hint sat over the mini graph and the mini histogram, where the trace
runs straight through the text and makes it hard to read — the defect in
[0004](../current-defects/0004-the-graph-shows-through-the-hint.md), whose
picture is in
[`docs/screens/buzz/hint-over-graph.png`](../screens/buzz/hint-over-graph.png).
The hint also described the RANGE key as the unit, which is no longer
true, so it was wrong on those screens anyway.

The hint's **code stays**, as the owner asked: the text is still built in
`app_build_view()`, `buzz_key_pic()` still draws the arrows and the word
RANGE, and `draw_screen()` still knows how to draw the three lines. A
comment on the hint records the graph problem and points at the picture.

## Consequences

- `APP_BUZZ_STEP_N` is **6**. The one ladder replaces the two:
  `app_buzz_step_mv[]` (1, 10, 100, 1000, 10000, 100000 mV) and
  `app_buzz_step_text[]` ("1mV" … "100V"). The volt ladder and the
  millivolt ladder are gone.
- The **stored step index moves**, so the settings record needs a
  migration. Byte 64 was the threshold's unit and is now unused, so it
  carries the marker: **2** means "written after this change", 0 or 1
  mean the old ladder. On load, a record in millivolts keeps its index
  (the millivolt decade, 1 mV .. 1 V, is the bottom of the new ladder)
  and a record in volts moves up by two (the volt decade, 0.1 V ..
  100 V, is the top of it, and 0.1 V is the new ladder's 100 mV). The
  record's **length does not change**.
- The **default** step is index **3** (1 V), as before.
- `buzz_mv` is **gone** from the app's state: the unit follows the
  value, so there is nothing to store.
- The modal's **bottom edge is fixed** (`APP_BUZZ_MODAL_BOTTOM`), so a
  longer list grows upward and never runs into the footer. The STEP
  list, with six rows, is 132 px tall and would otherwise have reached
  the footer.
- `buzz_modal_ok()` is the new **OK** for the submenu's own modal: it
  closes the list and puts the focus on Thres.
- The **Utility menu's** BUZZ STEP row shows the same six values, and
  `SYST:SETT buzz_step` has six options ("1mV/10mV/100mV/1V/10V/100V").
- The threshold's text is written by `buzz_thresh_text()` with one
  argument now: the unit is decided there, from the value.
