# E05 — The tripwire: log a rail the moment it dips

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §2 "Glitch / Brownout 'Tripwire' Mode"
**Issue:** [`docs/issues/E05-tripwire.md`](../../issues/E05-tripwire.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

Watch a steady rail and, the moment it leaves a band, start a recording
and sound the alarm. The recording holds the event instead of thousands of
identical rows.

## What is there already

- The alarm: the Buzz threshold alarm (B64) watches the DC volts reading
  and sounds while the reading is at or above the threshold, with a
  hysteresis band so it does not chatter (`buzz_over()`,
  `lib/app/app.c`).
- The recording: `lib/datalog/`, 10,668 readings, started by the RECORD
  key.
- The graph, the statistics, and the recording's formats.

## The design

**The band.** The tripwire watches a *band* (3.2 V to 3.4 V) rather than a
single limit, and it fires when the reading leaves it. The alarm already
keeps a band for the hysteresis; the tripwire reuses the same idea with
two edges instead of one.

**The action.** Two actions, and the owner picks:

- **LOG ON BREACH** — start the recording when the reading leaves the
  band, and keep it running (or stop it after N seconds).
- **HOLD ON BREACH** — freeze the worst excursion on screen, with the
  time it happened, so the owner can see how far it went.

Both are the same tripwire with a different action, so the row is a
choice, not a switch.

**The keys.** The tripwire lives in the Buzz sub-menu as a row — the
sub-menu already owns the threshold, the step and the sign, and the
tripwire is the same kind of setting. So the Buzz sub-menu grows a row:

    Buzz | Thres | Step | Sign | Trip | Back

which is six rows on a five-key column: the sub-menu shows four rows plus
Back, so one row moves. The alternatives: the tripwire's band is two
numbers (a low and a high), so it may deserve its own sub-menu, opened
from the Buzz sub-menu's row.

**The display.** The band is shown in the Buzz button's value, or in the
tripwire's own row, with the reading's position inside the band shown on
the graph as two lines.

**What it does not do.** It does not record by itself: the recording
starts only when the owner has asked for it (the log is in flash, and the
meter should not fill it by surprise).

## The work

1. The band in the alarm: a low edge and a high edge, and the state
   machine (inside, outside, and which side it left by).
2. The actions: start the recording (the recording's own start path), and
   hold the excursion.
3. The Buzz sub-menu's row and its sub-menu (the band's two numbers).
4. The settings record, and the SCPI names.

## The tests

- A reading inside the band: quiet, no recording.
- A reading below the low edge: the alarm sounds and the recording starts.
- A reading that returns inside the band: the alarm stops (the band is
  the hysteresis).
- The recording holds the event: its first rows are the breach.

## The risks

- **The recording fills the flash.** The log is 10,668 readings; a
  tripwire that records for a long time must stop, and the owner must be
  told it stopped.
- At VLO and ULO the conversions are slow, so a "15 ms glitch" is not
  visible at those speeds. The tripwire can only be as fast as the speed
  setting allows.

## On the meter

**T-TRIP**: on a 5 V supply with a slow ripple that dips below 4.9 V
every second, the alarm sounds on the dip and the recording starts; the
recorded rows show the dip. Then with a steady supply: quiet, and no
recording.

## Open questions

1. The band: one band for both edges, or a low and a high that are set
   separately?
2. Does the recording stop by itself, or run until the owner stops it?
3. Is the tripwire part of the Buzz sub-menu, or a mode of its own?
