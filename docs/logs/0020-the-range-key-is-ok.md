# 0020 — The Range key is OK, and Back in a submenu

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)

## Decision

The panel's physical Range key means, by context:

| Where | What it does |
| --- | --- |
| a modal is open | **OK** — closes it |
| the Buzz submenu, with *Thres* selected | switches mV ↔ V ([0021](0021-the-threshold-is-in-millivolts.md)) |
| the Buzz submenu, any other row | **Back** |
| the measure screen | auto ↔ manual range, as before |

F5 is still Back in the Buzz submenu, so the submenu can always be left.

## Why

The owner: "I also love the Range button becomes an 'OK' button to close
the modal; I clicked it without even thinking!" and "Let's make Range
also a shortcut to the 'back' button for when we're in a sub menu".

OK is the natural meaning of a key that is not part of the list it
dismisses, and it is the one big key on the panel that is free while a
popup is up. Back as a shortcut means the submenu can be left with
either hand's most-used key.

The mV/V switch shares the key because it is the only one left that
makes sense for it, and it only applies to the row it belongs to: with
*Thres* selected the Range key changes the unit, elsewhere it leaves.

## Consequences

- The Range key's job is decided by the mode, in one place, before the
  normal key handling.
- A modal is always closable with the Range key, with F5 or with any
  other key.
