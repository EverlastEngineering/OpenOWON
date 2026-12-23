# 0028 — The enhancements are reviewed, and each one gets a plan

**Date:** 2026-12-22
**Feature:** the enhancements review
**Context:** [`docs/enhancements.md`](../enhancements.md)

## Decision

The brainstorming file is **reviewed against the code as it stands**, and
each of its sixteen ideas becomes:

- one **plan** in [`docs/superpowers/plans/`](../superpowers/plans/), and
- one **issue draft** in [`docs/issues/`](../issues/README.md), ready to
  paste into the upstream tracker.

The review itself is [`docs/enhancements-review.md`](../enhancements-review.md).

**Nothing is built until the owner picks an order.** The plans are
proposals; the order is the owner's.

## Why

The file is a brainstorming session's output: sixteen ideas and a set of
layouts, "naively designed out of context". Some of the ideas are
already in the firmware (the threshold buzz is done; the power mode, the
dBm reference, the lead trim and MIN/MAX are partly there), and some of
the layouts conflict with what the meter already has.

Writing them up one by one does three things: it says what each idea
really costs, it stops the same idea being planned twice, and it leaves
the choice of order with the person who owns the meter.

The issue drafts are files rather than filed issues because there is no
way to reach the tracker from this environment (no `gh`, no token, and
the browser is not available to the agent). The drafts are in the
repository's own style, so they can be pasted as they are.

## Consequences

- The plans are numbered `E01` to `E15` (the sixteenth idea, the
  threshold buzz, is done) and the issue drafts carry the same numbers.
- A plan that needs the bench says so in its first line, and puts the
  experiment before the code.
- The owner's order is recorded in the review when it comes.
