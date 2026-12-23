# E01 — Pitch that follows the reading

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §1 "Geiger-Counter Pitch Scaling"
**Issue:** [`docs/issues/E01-geiger-pitch.md`](../../issues/E01-geiger-pitch.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

The beeper's pitch follows the measured value. In ohms, the pitch falls as
the resistance rises, so a short is the high, loud end of the scale and the
owner can follow the trace by ear.

## What is there already

- The sound layer produces a pitch and a level on every tick
  (`sound_tick()`, `lib/app/app.c`) and the board takes a pitch
  (`hal_tone()`, `lib/hal/hal.h`).
- The beep's pitch, volume, style and pattern are settings
  (Utility → BEEP ...).
- The Buzz alarm (B64) already holds a tone while a condition is true.

## The design

**The mapping.** The pitch comes from the reading's position **within its
range**, not from its absolute value: 0 % of the range is the top of the
scale and 100 % is the bottom (in ohms, the short is the top). The
absolute value only matters for choosing the range of pitches, which is
the point: the pitch is a *position*, so it survives a range change.

**Quantised and smoothed.** The pitch is quantised to twelve steps per
octave, so it does not chatter at the sample rate, and it moves with the
sound layer's glide (the envelope already has a glide setting) so a step
is a slide, not a jump.

**The direction.** Per function: ohms and capacitance are *inverse* (a
smaller value is a higher pitch); volts and current are *direct* (a bigger
value is a higher pitch). The mapping table is four entries.

**The keys.** The mode is a row in the **audio** settings, and the audio
settings get a key of their own. The column has five slots and three are
taken (REL, RANGE, VIEW) — see decision
[0029](../../logs/0029-the-column-keeps-its-shape.md) — so the mode goes
in the **F5 shortcut** (SPEED / THEME / BEEPER / PITCH) until the column
has room, or in a sub-menu of its own.

**The display.** The reading stays; the pitch is the reading's other
channel. A small marker in the status line says PITCH is on, so the owner
knows why the tone is not the continuity beep.

**The settings.** The mode (off / ohms / volts / current / capacitance),
the pitch range (the low and the high pitch), and the direction (which
the function decides).

**What it does not do.** It does not change the continuity beep, and it
does not replace the Buzz alarm: those are events with their own sound.

## The work

1. The sound layer: a pitch override for a continuous event
   (`sound_tick()` takes a pitch, so the app can set one per tick).
2. The mode: a flag, the mapping table, and the quantisation.
3. The audio settings row, the F5 shortcut entry, and the status marker.
4. The settings record (the mode and the pitch range).

## The tests

- The pitch follows the reading: the same reading on two ranges gives the
  same pitch (the position within the range is what counts).
- The pitch is quantised: a small change in the reading does not change
  the pitch.
- The mode is off by default, and the beep settings are untouched while
  it is off.

## The risks

- **Pitch updates at 65 Hz sound scratchy.** The quantisation and the
  glide are what prevent it; both have to be right.
- **The tone fights the continuity beep** if the owner leaves it on in
  continuity. The mode should be off in continuity.
- The pitch range must stay inside the sound layer's limits
  (200 Hz to 8 kHz).

## On the meter

**T-PITCH**: in ohms, with the probes on a 1 kΩ resistor, the tone is
steady; touch the probes together and the pitch rises; the pitch must not
change when the meter changes range on the same resistor. Listen for
chatter at the display rate — it must not be there.

## Open questions

1. Which functions first? Ohms alone is the useful one (hunting a short).
2. Should the pitch range follow the beep's pitch setting, or be its own?
3. Does the owner want the pitch to *replace* the reading's sound
   entirely, or to sit beside it?
