# 0016 — The Buzz submenu replaces the whole right column

**Date:** 2026-12-22
**Feature:** B64, the DC volts threshold alarm
**Supersedes:** the setup screen in [0002](0002-the-set-screen-is-first-run-only.md) and [0013](0013-the-setup-screen-uses-the-owner-s-wording.md)

## Decision

Pressing the Buzz key on the measure screen in DC volts replaces **all
five slots** of the softkey rail with the Buzz submenu:

| Slot | Label | Value |
| --- | --- | --- |
| F1 | Buzz | Off / On |
| F2 | Thres | the threshold |
| F3 | Step | the increment |
| F4 | Sign | the sign rule |
| F5 | Back | — |

**Back** closes it and returns to the measure screen with everything as it
was. While it is up the column belongs to it, so REL, VIEW, CLEAR and the
F5 shortcut are not reachable.

The setup screen — the modal one, with the flashing value and the two
lines under the reading — is gone. The submenu is the only panel place the
values are edited.

## Why

The owner's words: "upon pressing the button, we would change the entire
right menu to have all configuration options in this submenu", with the
list they drew.

The mechanism already exists in the firmware: the dual display's "pick a
second reading" menu does exactly this — a mode flag, an early-return
branch in `app_build_view()` that fills the five label/value slots, and a
handler consulted before the main key switch. The Buzz submenu copies it.

Replacing the whole column (rather than adding a row to the Utility
menu) puts the settings where the meter is being used, and it removes the
split the feature had grown into: a modal setup screen for the first run
and a Utility menu for afterwards. One list, one way in.

## Consequences

- The setup screen's state, its two instruction lines and the flashing
  value go away with it, and so do the SET / SAVE button states.
- **Buzz is F2 on the measure screen** (it took RANGE's place) and **F1
  inside the submenu** — the owner's chosen order.
- BUZZ AT POWER UP has no slot in the submenu: it stays in the Utility
  menu, and the other three Utility rows move into the submenu. They
  remain in `SYST:SETT` for the Link page and SCPI.
