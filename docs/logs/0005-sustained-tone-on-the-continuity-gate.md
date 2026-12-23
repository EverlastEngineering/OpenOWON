# 0005 — Sustained tone on the continuity gate

**Date:** 2026-12-21
**Feature:** B64, a DC volts threshold beep

## Decision

The alarm is a **sustained tone**: it sounds for as long as the reading
is at or above the threshold, and stops when the reading drops below it.
It is the **same gate** the continuity beep uses, so it is the same sound
the owner asked for: "the same beep audio that is used for the continuity
test is played".

The gate is shared, not doubled: `sound_t` has one `gate`, and the app
has one `a->beeping` flag. DC volts and continuity are different
functions, and the meter measures one function at a time, so the two
never want the gate at the same time.

The master BEEPER switch silences it, like every other sound.

## Why

The owner chose sustained over a beep at the crossing: "sustained". A
crossing beep is easy to miss when you are looking at a board rather
than the meter; a tone you can hear from the corner of the room is the
point of the feature.

Reusing the continuity gate means no new sound code, no new envelope
settings, and the alarm obeys the same BEEP PITCH / VOLUME / STYLE
preferences as the rest of the meter.

## Rejected

- **A separate sound for the alarm.** A second gate, a second envelope
  and a second set of menu rows, for a sound that should be the same.
- **A beep at each crossing.** The owner's own choice, and see above.
- **A separate "beep alarm" volume.** The meter's beeper volume is one
  setting; a second one would be a second thing to set before a job.

## Consequences

- `cont_beeper()` in `lib/app/app.c` grows the DC volts case; it becomes
  the one place that owns the gate.
- The alarm is evaluated per sample, so it is heard within a conversion
  of the reading crossing, not at the display rate.
- `sound_t.gate` and `a->beeping` are unchanged.
