# 0034 — BUZZ AT POWER UP reads RECALL, not ON

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0005](../current-defects/0005-buzz-at-power-up-should-read-recall.md)
**Refines:** [0009](0009-the-armed-flag-is-stored.md) and [0016](0016-the-buzz-submenu-replaces-the-column.md)

## Decision

The Utility menu row reads:

```
BUZZ AT POWER UP        RECALL
```

or, when the armed state is not to come back:

```
BUZZ AT POWER UP        NO RECALL
```

**Only the wording on the screen changes.** The setting's **name**
stays `buzz_powerup` in `SYST:SETT` and in the settings record, and
its **stored value** stays 0 or 1.

## Why

The owner:

> Buzz at Power Up option should read "Recall" not "On"

The label asks **when**; the value answers it with **what**. "ON" says
the option is enabled — which is true of every boolean row in the
Utility menu, and says nothing about what is enabled. "RECALL" says
what happens: the alarm comes back as it was.

The pair reads as a sentence, which is what a menu row should do:

- **BUZZ AT POWER UP: RECALL** — when the meter powers up, the Buzz
  alarm is recalled.
- **BUZZ AT POWER UP: NO RECALL** — and the other way round.

### Why "NO RECALL" and not "OFF"

The defect file left the second state open: **RECALL** / **OFF**, or
**RECALL** / **NO RECALL**. **NO RECALL** is the pairing that keeps
the row a sentence in both states. "OFF" would leave the row reading
"on" for the wanted case and "off" for the unwanted one — two different
grammars in one row, and "OFF" is the word every other switch in the
menu uses, so this one would look like every other switch and say
something none of them say.

The value column has room for it: **NO RECALL** is 110 px at scale 2,
and the column is 388 − 22 = 366 px wide. The label **BUZZ AT POWER
UP** is 191 px, so the pair (191 + 110 = 301 px) fits on one line.

## Consequences

- `menu_value()`'s `MI_BUZZ_PWR` case returns the two words. The
  toggle itself, `menu_step()`'s `MI_BUZZ_PWR` case, is unchanged.
- The **Link page's** settings drawer shows the same setting, and its
  label now reads **"Buzz at power up (recall the armed state)"**, so
  the two say the same thing about the same switch.
- The setting's **name** (`buzz_powerup`) and its stored value (0 or 1)
  do not change: renaming it would break the Link page's stored
  settings and any script that uses it. Only the wording moves.
- `test_buzz_settings_persist` asserted the old **ON** and was
  rewritten; a new test, `test_buzz_powerup_row_reads_recall`, states
  the two wordings, checks that the new one cannot be confused with
  the other on/off rows (F5 KEY, LOW BATT OFF, BEEPER), and checks
  that the setting's name and stored value are untouched.
- The **behaviour** does not change with the label: the armed state
  comes back when the row says RECALL and stays disarmed when it says
  NO RECALL.
