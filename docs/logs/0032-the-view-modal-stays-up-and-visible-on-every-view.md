# 0032 — The VIEW modal stays up, and visible, on every view

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0003](../current-defects/0003-the-view-modal-vanishes-on-the-graph.md)
**Refines:** [0017](0017-the-value-selector-modal.md), [0022](0022-a-modal-lists-its-values-in-descending-order.md) and [0023](0023-view-and-speed-open-modals.md)

## Decision

**One rule, for every view in the list: the VIEW modal stays up when
the view changes, it is drawn on the screen the view changed to, and
it keeps the keys while it is up.**

- The modal is drawn in the **same place on every screen it can be
  on** — beside the key column, below the big digits — so the list
  never moves under the user's eyes.
- While the modal is up, **UP and DOWN move the selection** and the
  view changes with it. The **RANGE key closes it**. Any other key
  closes it and then does its usual job.
- The graph and histogram screens therefore **never** get their own
  keys while the modal is up. The user closes the modal (RANGE) and
  the graph screen's keys are there again.

## Why

The owner:

> Critical. When using the new modal menu for View, when you get to
> graph or histogram the overall view changes so the modal itself
> disappears, though it acts as it if it's still open with regards to
> the buttons being pressed.

The defect file offered two ways out: the modal stays visible, or it
closes. **The first is chosen**, for the reason decision
[0017](0017-the-value-selector-modal.md) gave: the list is live, the
value follows it, and there is no Cancel, so the user always sees
what they are choosing.

The second rule — close it — would be simpler, but it changes the
meaning of the list. The VIEW list is a *cycle*, and a cycle that
closes as soon as you reach the end of it is not a list at all: from
Graph, DOWN would take you to the histogram with no list on screen and
no way back except pressing VIEW again and walking back up. The list
would be a sequence of separate screens rather than one control.

The **same rule for every mode** is what the defect file required, and
this rule is the one the modal already had on the measure screen: the
arrows move the selection, RANGE closes it, any other key closes it
and then acts. The graph and histogram screens now follow it like the
others.

### Why the modal is drawn over the graph

The full-screen graph and histogram draw their own layout and their
own key column, and they returned out of `draw_screen()` before the
modal was reached. The modal is now drawn on those screens too.

It covers the **middle of the trace**, which is the one cost of
this. It does not cover the scale labels: they sit at the top left
and the bottom left of the plot, and the box runs from the middle
down. The histogram's MEAN/SD/N line is at the top left of the plot,
clear of the box, and the mean's vertical line runs behind it.

The alternative — moving the box for the graph screens — was
rejected: the modal must be in the same place every time, so the
title is always at the top and the popup never runs off the screen
(decision [0023](0023-view-and-speed-open-modals.md)).

## Consequences

- `draw_screen()`'s `SCREEN_GRAPH` branch draws the modal over the
  graph and over the histogram. The modal's drawing is in one
  function, `draw_buzz_modal()`, called from all three places it can
  be drawn from.
- The modal's geometry is in `app.h` as `APP_BUZZ_MODAL_X`,
  `APP_BUZZ_MODAL_Y`, `APP_BUZZ_MODAL_W`, `APP_BUZZ_MODAL_HEAD` and
  `APP_BUZZ_MODAL_ROW`, so the test can look at the same box the
  drawing code draws.
- The modal is drawn **over** the graph, so the graph screen's own
  keys are not reachable while it is up. This is the rule, not an
  accident: the user sees the list, so the list is what the keys act
  on.
- `test_buzz_view_and_speed_modals` now states the rule instead of
  the old behaviour, and two new tests state it in full: the modal is
  visible on every view, and the rule is the same on every view.
