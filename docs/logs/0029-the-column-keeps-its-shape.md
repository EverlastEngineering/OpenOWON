# 0029 — The column keeps its shape

**Date:** 2026-12-22
**Feature:** the enhancements review
**Context:** the softkey layouts in [`docs/enhancements.md`](../enhancements.md)

## Decision

The measure screen's softkey column keeps **stock's shape** —
`REL | RANGE | VIEW | <feature> | <shortcut>` — and the enhancements
file's root layouts (which replace REL and RANGE with feature keys) are
**not** adopted.

Two patterns carry the new features instead:

- **A feature with more than one setting takes the column for itself
  while it is open**, and F5 is Back — the Buzz sub-menu.
- **A feature with one setting opens a modal on its own key** — the VIEW
  and SPEED keys.

The **F5 shortcut** is where the next feature goes when the column has
no room: it is already a modal that can hold SPEED, THEME or BEEPER.

## Why

The layouts in the file are, in the file's own words, "naively designed
out of context". They were drawn before the column was settled, and they
drop two keys the meter has had since stock: **REL** and **RANGE**.
Dropping RANGE would be a regression — the dedicated range key on the
panel and the RANGE softkey are how a bench worker changes range
without looking.

The sub-menu pattern the layouts describe *is* what ships: four softkeys
and F5 for BACK ✓. So the disagreement is only about the root layout,
and the root layout is the one the meter already has.

The app builds the column per function already (`app_build_view()`), so
a function-specific column is cheap: the ideas that apply to one
function (the bin matcher in ohms, the logic levels in volts) can have
their own key there, without touching the others.

## Consequences

- The layouts' row sets are kept as the *content* of the sub-menus the
  plans describe (the BIN rows, the ZERO LEADS rows, the FILTER rows).
- The root row order in the file's tables is not a specification; the
  plans name the row each setting lives on and leave the slot to the
  column that has room.
- REL stays where it is, in every function.
