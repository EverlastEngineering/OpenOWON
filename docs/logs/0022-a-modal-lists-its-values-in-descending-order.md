# 0022 — A modal lists its values in descending order

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the value-selector modal in [0017](0017-the-value-selector-modal.md)

## Decision

A modal's list runs from the largest value to the smallest, so **DOWN is
down in the value and down in the list**: the speeds read High, Medium,
Low, Very low, Ultra low, and the increment ladder reads 100 V, 10 V,
1 V, 0.1 V.

The View list is in the order the VIEW key cycles (Numeric, Numeric +
Graph, Numeric + Histogram, Graph, Histogram), with Clear last, since
those are a cycle rather than a scale.

## Why

The owner's words: "values in a modal should be in descending numeric
order, so 'down' on the arrow keys goes 'down' in value and 'down' in
the modal selection. Because the sort is ascending now in Step, it's
technically correct but feels super wrong, as you click down to see the
menu selection go UP to the lower value."

With the list ascending, DOWN moved the selection down the list *and*
the value up — the two disagreed, and the disagreement was felt. The
list's order is what the arrows follow, so it should agree with what
the arrows mean.

## Consequences

- The Step modal's list is the ladder in descending order.
- The Speed modal's list is descending by rate.
- The row's own key still cycles to the next *larger* value, as it did
  before, while the arrows follow the list.
