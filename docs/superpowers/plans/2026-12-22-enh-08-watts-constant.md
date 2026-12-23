# E08 — Watts from a fixed voltage or a fixed load

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §3 "Live Wattage & Power Calculator"
**Issue:** [`docs/issues/E08-watts-constant.md`](../../issues/E08-watts-constant.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

Lock in a known voltage (12.0 V) or a known load (8 Ω), and the meter
shows real watts on the second line while it measures the other half of
the pair: P = V²/R with the current measured, or P = V·I with the voltage
measured.

## What is there already

- The **power mode** (B21): with DC volts and DC current in the dual
  display, the second line is the real power, measured on both sides
  (`app_power_on()`, `lib/app/app.c`).
- The dual display, and the energy, charge and time counters that hang
  off it.

## The design

**The two modes.**

- **Fixed R**: the owner sets a load resistance; the meter measures the
  current and shows P = I²R (and the voltage it implies, I·R).
- **Fixed V**: the owner sets a voltage; the meter measures the current
  and shows P = V·I (and the implied resistance, V/I).

The existing power mode measures *both* sides, so it is the more accurate
one; the fixed-constant mode is for when one side cannot be measured (a
bench supply's output, or a speaker's impedance).

**The arithmetic** goes in the measure layer, next to the existing power
arithmetic, and it reuses the existing calibration of the current path.

**The keys.** The power mode already has a settings list (the mode is
opened from the dual display's POWER row and has its own rows), so the
constant is a row there: **CONST** with the value, and the RANGE key
switching between the fixed-voltage and the fixed-load reading of the same
number. One row, two meanings — which is the same trick the Buzz
threshold plays with mV and V.

**The display.** The second line shows the watts (as now) and, beside it,
what the constant was: `12.0 W  (12.0V)`. The big line keeps showing the
measured quantity.

**What it does not do.** It does not measure AC power (watts against VA,
with a power factor) — that is a different feature and the meter has no
way to get the phase.

## The work

1. The arithmetic in the measure layer: watts from a constant and a
   measurement, and the implied companion value.
2. The constant in the power mode's settings, and the row.
3. The display: the constant beside the watts.
4. The settings record and the SCPI name.

## The tests

- Fixed V = 12 V with a measured 0.5 A: 6.0 W.
- Fixed R = 8 Ω with a measured 12 V: 18 W.
- The implied value (the voltage for a fixed R, the resistance for a fixed
  V) is right.
- The mode is off by default and the existing power mode is unchanged.

## The risks

- **The implied value can be nonsense** at very small currents (V/I with
  a 1 mA reading is a huge resistance). The display should not show an
  implied value that is out of the meter's range.
- The owner may set a constant that does not match the circuit, and then
  the watts are wrong. The display shows the constant beside the number,
  so the mistake is visible.

## On the meter

**T-WATT**: a 12 V supply through a 8 Ω resistor (about 1.5 A): with the
constant set to 8 Ω, the meter reads 18 W. With the constant set to 12 V,
it reads 18 W as well (the same circuit, the other way round).

## Open questions

1. Does the fixed-constant mode replace the existing power mode's two
   measurements, or sit beside them?
2. Which constant is remembered: one, or one per function?
3. Should the constant be in the power mode's settings, or in the Utility
   menu?
