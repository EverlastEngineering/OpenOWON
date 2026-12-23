# E01-geiger-pitch — Feature: pitch that follows the reading (a Geiger-counter mode)

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: pitch that follows the reading (a Geiger-counter mode)

**Labels:** enhancement

---

**What it would do**

The beeper's pitch follows the measured value, so a fault can be hunted by
ear: in ohms, the pitch falls as the resistance rises, so a short (the 0 Ω
end) is the high, loud end of the scale.

**Why**

It comes from the XDM1241 feature list: "hunting down a dead short on a PCB
trace by ear — the pitch climbs as resistance drops, guiding you right to the
shorted component". It is the same idea as the continuity beep, but with the
reading in the pitch instead of a fixed tone.

**What the firmware already has**

- The sound layer produces a pitch and a level on every tick
  (`sound_tick()`, `lib/app/app.c`), and the board's tone call takes a pitch
  (`hal_tone()`, `lib/hal/hal.h`), so the mechanism is there.
- The beep's pitch, volume, style and pattern are already settings
  (Utility → BEEP ...), and the Buzz threshold alarm (B64) already holds a
  tone for as long as a condition is true.

**What it would take**

- A mode that maps the reading to a pitch. The pitch has to be **quantised**
  (an octave or a twelfth per step) and smoothed, or it chatters at the
  15 ms sample rate.
- The mapping has to follow the **range**, not the absolute value, or a
  range change makes the pitch jump.
- The pitch rows in the Utility menu would be overridden while the mode is
  on, or become the mode's range.

**Open questions**

- Which functions: ohms only, or volts and current as well?
- The mapping: linear in the reading, or logarithmic?
- Does the reading stay on screen, or does the pitch replace it?

**Related**

- The Buzz threshold alarm (B64): the same continuous tone, a fixed
  threshold instead of a mapping.
