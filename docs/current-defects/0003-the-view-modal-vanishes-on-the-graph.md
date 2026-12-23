# 0003 — The VIEW modal vanishes when the view changes, but stays live

**Status:** open, on `feature/beep-threshold`
**Severity:** critical — the user is shown a list, the list disappears,
and the keys keep acting on a list they cannot see.

## Where

- `lib/app/app.c` — `buzz_modal_apply()` → `buzz_view_set()`, and
  `draw_screen()`'s handling of `SCREEN_GRAPH`.
- `lib/app/app.c` — `app_key()`'s `case KEY_F3` (the VIEW key).

## What happens

The **VIEW** key opens a modal listing the view modes: Numeric, Numeric
+ Graph, Numeric + Histogram, Graph, Histogram, Clear. UP/DOWN move
through it and **the view changes as they go** (docs/logs/0017,
docs/logs/0022).

When the selection reaches **Graph** or **Histogram**, the meter switches
to the full-screen graph or histogram. Those screens draw their own
column and their own layout, and **the modal is not drawn** — the modal
is drawn by the measure screen's `draw_screen()` path, which the graph
screen returns out of before reaching it.

But the modal is **still open**: `a->buzz_modal` is still true, the
selection is still live, and the keys are still handled by the modal.
So:

- the list vanishes from the screen;
- the selection cannot be seen;
- pressing DOWN moves to the next view **silently** (from Graph to
  Histogram, and the screen changes again with no list to show it);
- the graph screen's own keys — SPAN, SCALE, PAUSE — are **not** reached,
  because the modal handles the key press first.

The owner:

> Critical. When using the new modal menu for View, when you get to graph
> or histogram the overall view changes so the modal itself disappears,
> though it acts as it if it's still open with regards to the buttons being
> pressed.

### Seen in the simulator

`docs/current-defects/repro/repro-view-modal.sim` reproduces it:

```sh
make -s -C tools sim && ./build/meter-sim docs/current-defects/repro/repro-view-modal.sim
```

- `build/dbg-d3-numeric.bmp` — the modal, with the six modes and
  **Numeric** highlighted, over the measure screen.
- `build/dbg-d3-graph.bmp` — after DOWN to **Graph**: the full-screen
  graph, **no modal anywhere**, and the rail showing the graph screen's
  own keys.
- `build/dbg-d3-after-down.bmp` — after one more DOWN: the
  **histogram**, again with no modal. The key press was consumed by a
  modal the user cannot see.

## What should happen

Either:

- the modal stays **visible** over the graph and histogram screens, with
  the selection still shown; or
- the modal **closes** when the view changes to a full-screen one, and
  the graph screen's own keys take over.

The second is the simpler rule and the one that matches the rest of the
firmware: a screen that draws its own column owns its own keys. But the
**first** is closer to what the owner asked for in the round-2 decision
(docs/logs/0017): the list is live, the value follows it, and there is
no Cancel, so the user always sees what they are choosing.

Whichever is chosen, **the rule must be the same for every mode in the
list**, and the graph and histogram screens must never be driven by a
modal the user cannot see.

## Cause

`buzz_view_set()` switches `a->screen` to `SCREEN_GRAPH` **while the
modal is open**, because the modal's selection is applied live:

```c
static void buzz_view_set(app_t *a, uint8_t idx)
{
    ...
    else { a->screen = SCREEN_GRAPH; a->mini = 0; a->graph_hist = (idx == 4); }
}
```

`draw_screen()` returns early for the graph screen:

```c
if (a->screen == SCREEN_GRAPH) {
    ...
    screen_plot(f, th, &a->trace, title, v->unit, keys, UI_NKEYS, fx ? fixed : NULL);
    return;                       /* <-- the modal is never drawn */
}
```

and `app_key()` checks the modal **before** the screen's own key
handling:

```c
if (a->buzz_modal) {                 /* a modal over the measure screen */
    if (k == KEY_LEFT) { buzz_modal_hide(a); return; }
    if (buzz_modal_key(a, k)) return;
}
if (a->screen == SCREEN_MEASURE && dual_key(a, k)) return;
if (a->screen == SCREEN_GRAPH && graph_key(a, k)) return;
```

So the modal keeps the keys while the graph screen hides it.

## Fix

The fix has to decide what the VIEW modal means on a full-screen view.
Two parts:

1. **The modal must be drawn on the graph and histogram screens**, or
   **closed** when the view changes to one of them. Whichever is
   decided, `draw_screen()` must not return before the modal is drawn
   while the modal is open, and `app_key()` must not let an invisible
   modal take the keys.
2. **The view modes that are full-screen need a way back.** With the
   modal closed by the view change, the user is on the graph screen with
   the graph screen's keys — and the way back to Numeric is what the
   VIEW key is for. That already works (F3 on the graph screen opens the
   VIEW modal), and it must keep working.

A third part, if the first is chosen (the modal stays visible): the
modal is drawn at a fixed place, `mx = 176, my = 150`, which is **inside
the graph's plotting area**. Over a graph it has to be drawn opaquely
and it must not cover the trace's scale labels — the same rule the
modal already follows on the measure screen, where it starts below the
big digits.

## Tests

- A host test that the VIEW modal, moved to **Graph**, is still drawn:
  `app.view.buzz_modal` is true and the view still names the modes. If
  the second rule (close it) is chosen instead: `app.buzz_modal` is
  false once the view is Graph, and F3 opens it again.
- A host test that on `SCREEN_GRAPH` with the modal open, **F1 changes
  the span** (the graph screen's own key) — or, if the modal keeps the
  keys, a host test that says so explicitly.
- **Bench:** open VIEW, walk down to Graph and Histogram, and check that
  the screen does not silently change further under a key press with no
  list visible.

## Notes

- The existing host test `test_buzz_view_and_speed_modals` **asserts the
  present behaviour**: it walks the list down to Graph, presses DOWN
  again, and checks that the view became Histogram — with no check that
  the modal was visible. The test will have to be rewritten to state
  the rule that is chosen. It is a test of the mechanism, not of the
  design, so changing it is not a weakening of the coverage.
- The same question applies to the **mini** modes (Numeric + Graph and
  Numeric + Histogram): those stay on the measure screen, so the modal
  over them is drawn as it is now.
- The **record** screen and the **saved** screen also draw their own
  columns, but the VIEW modal is never opened over them.
