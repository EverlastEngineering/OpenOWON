# 0002 — The graph and histogram screens have no Clear, and F4 opens the Buzz submenu invisibly

**Status:** open, on `feature/beep-threshold`
**Severity:** critical — a key press has an effect the user cannot see,
on two of the meter's main screens.

## Where

- `lib/app/app.c` — `app_key()`'s key routing, and `app_build_view()`'s
  key column for `SCREEN_GRAPH`.
- `lib/app/app.c` — `graph_key()`.

## What happens

The full-screen **graph** and **histogram** have their own key column:

| Slot | Label |
| --- | --- |
| F1 | SPAN |
| F2 | SCALE |
| F3 | VIEW |
| F4 | *(empty)* |
| F5 | PAUSE |

Two things are wrong.

**The Clear button is gone from them.** These screens show the graph and
the histogram, which are drawn from the trace — and the trace is what
**CLEAR** resets. `docs/features.md` says of the mini trend and
histogram: "Both use the graph's readings and span; **CLEAR (F4)** starts
them afresh." On the full-screen graph the F4 slot is now empty, so the
trace cannot be started afresh from the screen that shows it. The
documented button is gone.

**F4 opens the Buzz submenu invisibly.** `graph_key()` handles F1, F2
and F5 and returns `false` for everything else, so **F4 falls through**
to the measure screen's handler. On the graph screen in DC volts that
handler is now "open the Buzz submenu". The submenu is up — but the
graph screen draws its own column, so the Buzz column is **not drawn**,
and the hint under the reading is not drawn either, because the graph
screen never draws that area.

The result: pressing F4 on the graph screen **does something** — the
meter is now in the Buzz submenu — and **shows nothing at all**. The
next key press is then handled by the Buzz submenu instead of the graph
screen, so the graph screen's own keys (SPAN, SCALE, PAUSE) stop
working, with no visible reason.

The owner:

> Critical. The graph and histogram full screen seem to "overlay" the
> usual screen, so the clear button is gone from their fullscreen views,
> but the button itself is really performing the buzz sub-menu "behind
> the scenes". This regression will be gone when we fix #1 but need to be
> sure to include this view when testing.

### Against the user guide

`docs/features.md` documents the graph screen's keys, and it says:

```
| F3 | the histogram (below) |
| F4 | clear |
| F5 | pause the graph; the reading carries on |
```

and of the histogram: "SPAN, PAUSE and **CLEAR** work as on the graph."

So the graph screen's **F4 = clear** is documented, and the manual
describes a button that is not on the screen. The fix restores the
documented behaviour; the guide needs no change here.

### Seen in the simulator

`docs/current-defects/repro/repro-graph-clear.sim` reproduces it:

```sh
make -s -C tools sim && ./build/meter-sim docs/current-defects/repro/repro-graph-clear.sim
```

- `build/dbg-d2-graph.bmp` — the full-screen graph. Its fourth softkey
  slot is **empty**: there is no CLEAR.
- `build/dbg-d2-after-f4.bmp` — after F4: the screen looks identical,
  because the Buzz submenu is up but the graph screen draws its own
  column. The key press had an effect the user cannot see.

## What should happen

- **CLEAR (F4) is on the graph and histogram screens**, as it was, so the
  trace and the statistics can be started afresh from the screen that
  shows them.
- **No key press on the graph screen opens the Buzz submenu.** Whatever
  the fourth key does there, it does something **visible** on that
  screen.

## Cause

Two separate things, both from the same move of the F4 key:

1. `app_build_view()`'s graph branch fills slots 0, 1 and 4 and leaves
   slot 3 empty. It always did: before Buzz, the graph screen's F4 was
   empty too — but the *measure* screen's F4 was CLEAR, and the graph
   screen inherits the measure screen's key handling for the keys its own
   handler does not claim. So F4 on the graph screen used to clear.
2. `graph_key()` returns `false` for F4, so the key falls through to the
   measure screen's `case KEY_F4`, which is now Buzz in DC volts.

## Fix

Fixed by #1 (Clear returns to F4), **and** by making the graph screen's
own key handling explicit:

- `graph_key()` should handle **F4** as CLEAR, so the graph screen never
  falls through to the measure screen's F4 for that key.
- The graph screen's column should show **CLEAR** on F4, so the button
  is visible and not just working.

## Tests

- A host test that on `SCREEN_GRAPH` the fourth softkey reads **CLEAR**.
- A host test that F4 on `SCREEN_GRAPH` **clears** the trace and the
  statistics, and does **not** set `app.buzz_menu`.
- A host test that F4 on `SCREEN_GRAPH` in DC volts leaves the graph
  screen's other keys working (F1 still changes the span).
- **Bench:** on the graph screen, F4 clears the trace and the F4 slot
  reads CLEAR.

## Partly fixed by defect 0001

The **behaviour** half of this defect went with 0001: F4 on the graph
screen used to fall through to the measure screen's handler, and that
handler opened the Buzz submenu invisibly. Now it clears, as the user
guide says it should.

**What is left** is the **visible** half: the graph screen's fourth
softkey slot is still **empty**, so the CLEAR button the manual
describes is still not on the screen. The fix is in `app_build_view()`'s
`SCREEN_GRAPH` branch, which fills slots 0, 1 and 4 and leaves 3 empty:

```c
key(v, 0, "SPAN", b1);
key(v, 1, "SCALE", a->graph_fixed ? "RANGE" : "AUTO");
key(v, 4, "PAUSE", a->graph_paused ? "ON" : "OFF");
```

It needs a `key(v, 3, "CLEAR", "")`, and `graph_key()` should claim F4
so the graph screen never falls through to the measure screen's handler
for that key.

## Notes

- This defect is a **consequence** of #1, but it is filed separately
  because it needs its own check: fixing #1 alone (putting CLEAR back on
  the measure screen) restores the *behaviour* here, but the graph
  screen's F4 slot would still be **empty**, so the button would still
  be invisible there. The owner asked for this view to be included in the
  testing — the graph and histogram screens are a separate view and must
  be checked, not assumed to follow the measure screen.
- The histogram screen (`SCREEN_GRAPH` with `a->graph_hist` set) draws
  its own column the same way and has the same problem.
- The **record** screen (`SCREEN_RECORD`) draws its own column too, but
  it has never had a CLEAR and it is a different screen; it is not in
  scope here.
