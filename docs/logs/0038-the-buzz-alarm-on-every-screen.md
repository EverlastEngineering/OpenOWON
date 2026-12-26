# 0038 — The Buzz alarm on every screen: the plan

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Fixes:** the defect in [docs/current-defects/0003](../current-defects/0003-f5-is-blank-on-the-other-screens.md)
**Refines:** [0012](0012-the-alarm-is-plain-dc-volts-only.md), [0016](0016-the-buzz-submenu-replaces-the-column.md) and [0037](0037-one-step-ladder-and-the-range-key-is-ok.md)

**This is a plan, not a change.** The owner's defect file says: "We need
to formulate a plan to allow it to be more agnostic so it will easily
work on all screens." The code is not touched until the plan is agreed.

## The problem

With **Buzz** as the F5 shortcut, the fifth button is blank on every
screen except DC volts, because the alarm was built as DC-volts-only:
the threshold is in millivolts, the ladder is the volt decade, and
three places in the code say `a->fn == MEAS_DCV`.

The owner wants the alarm to work on the other screens, and wants the
code **agnostic**: a table of the steps, the unit and whatever else each
screen needs, and one implementation that looks up the specifics.

The screens and what each needs:

| function | the reading's unit | a sensible ladder |
| --- | --- | --- |
| DC volts | volts | 1 mV .. 100 V |
| AC volts | volts | 1 mV .. 100 V |
| DC current | amps | 1 µA .. 100 A |
| AC current | amps | 1 µA .. 100 A |
| ohms | ohms | 1 Ω .. 100 kΩ |
| capacitance | farads | 1 nF .. 100 µF |
| frequency | hertz | 1 Hz .. 10 kHz |
| temperature | °C | 0.1 °C .. 1000 °C |

Continuity, diode and 4-wire ohms have no alarm of their own: continuity
is a beep at a fixed level and diode is a voltage with no threshold to
set. So **eight** functions have a threshold.

## The plan

### 1. The threshold is per function, in that function's own base unit

The threshold stops being "millivolts" and becomes **a count in the
function's base unit**. The base unit is in the code, not in the record:

| function | the stored number counts | the largest the meter reaches |
| --- | --- | --- |
| DC volts | millivolts | 1 000 000 (1000 V) |
| AC volts | millivolts | 750 000 (750 V) |
| DC current | microamps | 10 000 000 (10 A) |
| AC current | microamps | 10 000 000 (10 A) |
| ohms | ohms | 50 000 000 (50 MΩ) |
| capacitance | nanofarads | 50 000 000 (50 mF) |
| frequency | hertz | 1 000 000 (1 MHz) |
| temperature | tenths of a degree | 10 000 (1000 °C) |

Every one of them is a **uint32** with room to spare.

### 2. The ladder is per function, from one table

Every function gets the **same six values in its own unit** — the
decades of that unit:

| index | 0 | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- | --- |
| the increment | ×1 | ×10 | ×100 | ×1000 | ×10000 | ×100000 |

So the ladder is **one table of six exponents** (0, 1, 2, 3, 4, 5) and
the function's base unit, not six tables. The increment for a function is
`10^exponent` counts of that function's base unit.

**The ladder is per function but the table is one.** That is the owner's
"a table of the steps range, the unit, and anything else we need, to
reuse the code across all the screens".

The one thing the DC-volts ladder has that the others do not is the
**0.1 V** step, which is not in the six (decision 0037). For the other
functions it never was.

### 3. The threshold's text uses the reading's own formatter

The threshold must read "12.0mV" in DC volts and "4.7 kΩ" in ohms. That
formatting **already exists**: `readout_value_ex()` and `readout_unit()`
in `lib/app/readout.c` format any function's value and unit, and they
are what the big digits use.

So the threshold's text calls them, with the function and the range —
**one implementation, looked up per screen**, which is exactly what the
owner asked for. There is no second copy of the unit rules.

The threshold is not on a range the meter is on, so it needs its own
"range" for the formatter: the unit's exponent comes from the function's
**base** unit, and the number of decimals follows the same rule the
reading uses.

### 4. The alarm is evaluated in the function's own unit

`buzz_over()` compares the reading with the threshold. Today it divides
the threshold by 1000 to get volts. It becomes: **the reading in the
function's base unit, against the stored count** — one comparison, no
unit conversion at all, because both sides are in the same unit.

The **band** (the hysteresis, decision
[0024](0024-the-alarm-band-can-always-be-crossed.md)) is a percent of the
threshold with a floor and a ceiling. The floor was 2 mV, which is
DC-volts-specific; it becomes **one percent of the threshold**, with the
floor in the function's own unit (2 counts at the finest step).

### 5. The F5 button and the alarm's gating

Three places say `a->fn == MEAS_DCV`:

- **the button's label** (`app_build_view()`): it shows the threshold
  with its sign. It becomes the threshold of **the function on screen**,
  in that function's unit.
- **the shortcut** (`f5_shortcut()`): it opens the submenu. It opens it
  on every function except the three with no alarm.
- **the alarm** (`app_beeping()`): it is evaluated on every function
  except the three.

The dual display and power mode keep the alarm silent, as they do now.

### 6. The storage

| | bytes |
| --- | --- |
| the record today | 65 |
| less the nine Buzz bytes (one threshold, one step, the sign, the power-up row, the armed flag, the unit) | −9 |
| plus a threshold per function: 8 × 4 bytes | +32 |
| plus a step exponent per function: 8 × 1 byte | +8 |
| **the record** | **96** of 112 — 16 free |

**The store's record size does not change.** It cannot: the record
carries a CRC over its payload, so a record written at 256 bytes cannot
be validated against a 128-byte layout, and every meter's settings would
be lost. The 96 bytes fit in the 112-byte payload, so nothing has to
move.

### 7. The migration

The record's byte 64 carries the marker, as it does now (decision
0037). The old record has **one** threshold, in millivolts, and the
threshold was for DC volts. On load, an old record's DC-volts threshold
becomes the new DC-volts threshold, and the other seven functions get
their defaults.

The old step index moves as it does now.

## What is decided here, and what is left

**Decided:** the threshold is per function, in the function's base unit,
as a uint32; the ladder is one table of six decades; the text uses
`readout_value_ex()`; the alarm compares in the base unit; the record
grows to 96 bytes of 112 and the store's record size does not change.

**Left to the owner:**

1. **The default threshold per function.** DC volts keeps 5 V. The
   others need a default: 5 V of what? A sensible default is **the
   middle of the function's range**, or a fixed count in its base unit
   (5 000 mV for volts and current, 500 Ω for ohms, 5 nF for
   capacitance, 1 000 Hz for frequency, 100 °C for temperature). A
   default of zero would be wrong: a threshold of zero means "always
   beep".
2. **Whether the alarm on AC volts and AC current should use the same
   threshold as DC.** It does now (the plan gives AC its own, but they
   are the same unit).
3. **Whether the frequency screen gets an alarm at all.** A frequency
   threshold is useful (a clock's edge), but the reading is a rate and
   the "value on screen" is not a level.

## Consequences if it is done

- `app_buzz_step_mv[]` and `app_buzz_step_text[]` (the DC-volts ladder)
  are replaced by a table of six exponents and a table of the eight
  functions' base units.
- `buzz_th_mv` becomes `buzz_th[8]`, one count per function.
- `buzz_step` becomes `buzz_step[8]`, one exponent per function.
- `buzz_thresh_text()` calls `readout_value_ex()` and `readout_unit()`.
- `buzz_over()` compares two numbers in the same unit.
- The F5 button, the shortcut and the alarm's gating all read one table
  of "which functions have an alarm".
- The settings record grows from 65 to 96 bytes.
- The bench card needs a new section: the alarm on each function, with
  a reference part for each.
