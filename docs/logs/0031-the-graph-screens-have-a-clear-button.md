# 0031 — The graph and histogram screens have a CLEAR button

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0002](../current-defects/0002-the-graph-screens-have-no-clear.md)
**Refines:** [0030](0030-clear-is-f4-again-and-buzz-is-an-f5-shortcut.md)

## Decision

The full-screen **graph** and **histogram** have a **CLEAR** button on
their fourth softkey, and **F4 is claimed by the graph screen's own key
handler**, so it clears and never falls through to the measure screen's
handler.

## Why

The user guide documents the graph screen's keys:

```
| F4 | clear |
```

and of the histogram: "SPAN, PAUSE and CLEAR work as on the graph."

So the button was documented and not on the screen: `app_build_view()`'s
`SCREEN_GRAPH` branch filled slots 0, 1 and 4 and left slot 3 empty.

Worse, the empty F4 fell through to the measure screen's handler. When
Buzz was on that key, **F4 on the graph screen opened the Buzz
submenu invisibly** — the graph screen draws its own column, so the Buzz
column and the hint were never drawn, and the graph screen's own keys
stopped working. The key press had an effect the user could not see.

The owner:

> Critical. The graph and histogram screens seem to "overlay" the usual
> screen, so the clear button is gone from their fullscreen views, but
> the button itself is really performing the buzz sub-menu "behind the
> scenes".

Defect 0001 (decision
[0030](0030-clear-is-f4-again-and-buzz-is-an-f5-shortcut.md)) already
fixed the *behaviour* — F4 on the graph screen clears again, because the
measure screen's F4 clears. What was left was the *button*: the slot was
still empty, so the manual described a button that was not there.

## Consequences

- `graph_key()` handles `KEY_F4` with `app_clear(a)`. The graph screen
  now owns that key outright.
- `app_build_view()`'s `SCREEN_GRAPH` branch fills slot 3 with
  **CLEAR**. The histogram screen goes through the same branch, so it
  gets the button too.
- `app_clear()` clears the statistics and the graph. On the graph screen
  that is the trace and the statistics — what the guide says CLEAR does
  there.
