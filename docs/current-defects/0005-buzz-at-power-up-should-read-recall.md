# 0005 — BUZZ AT POWER UP should read RECALL

**Status:** open, on `feature/beep-threshold`
**Severity:** major — a wording change, but it is the difference between a
label that describes the behaviour and one that does not.

## Where

- `lib/app/menu.c` — the menu label table and `menu_value()`.

## What happens

The Utility menu row reads:

```
BUZZ AT POWER UP        ON
```

The owner:

> Buzz at Power Up option should read "Recall" not "On"

## What should happen

The row's **value** should read **RECALL** (or **ON**, depending on the
final wording — the owner's word is "Recall"), not the bare **ON**.

The label **BUZZ AT POWER UP** is a question about *when*; the value
answers it with *what*. "ON" says the option is enabled, which is true of
every row in the Utility menu and says nothing about what is recalled.
"RECALL" says what happens: the alarm comes back as it was.

Read as a pair, the row becomes:

```
BUZZ AT POWER UP        RECALL
```

which says: when the meter powers up, the Buzz alarm is recalled.

## Cause

The value follows the pattern of every other boolean row in the menu:

```c
case MI_BUZZ_PWR:  snprintf(out, cap, "%s", a->buzz_powerup ? "ON" : "OFF"); break;
```

which is right for rows like **BAR GRAPH** or **HIRES**, and wrong for
this one, because this row is not a switch on a feature that is running
— it is a statement about what the **armed state** does at power-up.

## Fix

The value becomes the two states **RECALL** and **—** (or **NO
RECALL**). Which pair is chosen has to fit the column: the Utility
menu's value column is narrow, and the owner should be asked whether
**RECALL** / **NO RECALL** fits, or whether the second state should be
**OFF** as it is now.

Two things have to follow the wording:

- the row's **label** may want to change with it, so the pair reads
  well: **"BUZZ AT POWER UP"** / **"RECALL"** is the obvious pairing.
- **The Link page's settings drawer** shows the same setting, and its
  label comes from `esp32/web/js/app.js`:

  ```js
  buzz_powerup: 'Buzz armed at power up',
  ```

  It must be changed to match, or the two will say different things
  about the same switch.

## Tests

- A host test that the Utility menu row `MI_BUZZ_PWR` reads **RECALL**
  when `buzz_powerup` is set, and the other state when it is not.
- A host test that the F5 KEY row and the BUZZ AT POWER UP row still
  have distinct values, so the new wording cannot be confused with the
  other "on/off" rows.
- **Bench:** Utility shows the new wording; the Link page's settings
  drawer shows the same.

The bench card **T-BEEP-ALARM**, step 15, reads:

> 15. Utility → **BUZZ AT POWER UP**: OFF makes the alarm come back
>     disarmed after a power cycle, ON brings it back as it was.

It has to be reworded with the new value's wording, and it must still
test the **behaviour** — the armed state coming back or not — which does
not change with the label.

## Notes

- The setting's **name** stays `buzz_powerup` in `SYST:SETT` and in the
  settings record (`lib/app/setreg.c`, `lib/app/settings.c`): renaming
  it would break the Link page's stored settings and any script that
  uses it. Only the **displayed** wording changes.
- `docs/features.md` says: "The armed state is remembered across a
  power cycle when this is on. The switch is in the Utility menu, on is
  Utility → **BUZZ AT POWER UP**." That sentence has to be reworded
  with the new wording.
- The **bench card** (T-BEEP-ALARM, step 15) refers to the row by its
  label, so it follows the label's change.
