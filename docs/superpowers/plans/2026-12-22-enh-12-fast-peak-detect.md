# E12 — Fast peak detect (the peaks the display misses)

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §4 "Fast Peak-Detect / 15ms Glitch Min-Max"
**Issue:** [`docs/issues/E12-fast-peak-detect.md`](../../issues/E12-fast-peak-detect.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

MIN and MAX that see the spikes: the true fastest positive and negative
peaks, taken from the raw conversion stream, not from the reading that is
displayed.

## What is there already

- MIN, MAX and AVG, shown by the MATH key's STATS mode.
- The raw conversion stream: the acquisition layer pushes **every** sample
  into the filter (`meas_filter_push()`, `lib/app/app.c`), so the raw
  values are there.
- The speed setting, which decides how fast the conversions are.

## The design

**The rule.** The statistics are computed from the **displayed** value
(`lib/app/app.c`, the stats update), so a spike shorter than a display
update is invisible to them. A second pair of trackers over the raw
stream sees it: the maximum and the minimum of every sample since the
last clear.

**Where the trackers live.** In the acquisition layer, next to the filter,
so they see every sample and not only the displayed ones. They are
updated per sample, not per display update.

**The display.** The peaks go on the second line, beside the statistics:

    MIN 4.9980   MAX 5.0021   AVG 5.0000
    PK- 4.9940   PK+ 5.0063

Two lines is a lot; the alternative is to *replace* the statistics' MIN
and MAX with the peak ones (the average stays), which keeps one line and
makes the peaks the headline. The owner decides; the plan prefers the
replacement, with the statistics' own min/max kept for the SCPI
(`CALCulate:AVERage:MINimum`).

**The keys.** The peaks are a mode of the statistics, so the MATH key's
STATS mode gains a row or the peak toggle lives in the Utility menu.
Since the peak trackers are always running (they cost two comparisons per
sample), the choice is only what is *shown*: a row in the statistics
display, or a Utility switch.

**The clear.** The same action as the statistics' clear (the MATH key's
CLEAR, and the Clear entry of the VIEW modal), so one press clears the
statistics and the peaks.

**What it does not do.** It does not change the reading, and it does not
record the peaks — that is the tripwire (E05) and the recording.

## The work

1. The trackers in the acquisition layer: two doubles and a flag.
2. The statistics' display: the peak line, or the replacement.
3. The clear, and the SCPI (`CALCulate:AVERage:PEAK:MINimum`?).

## The tests

- A spike inside one display update: the peak tracker sees it, the
  statistics' max does not.
- The peaks clear with the statistics.
- The peak is the extreme sample, not the extreme display update.

## The risks

- **The raw samples are not the same as the reading.** A sample taken
  while the meter is changing range is meaningless; the trackers must
  ignore the samples of a range change (the acquisition layer knows when
  it is settling).
- At VLO and ULO the conversions are slow by design, so the peak
  resolution is the conversion rate, not 15 ms. The display should not
  claim more than the speed setting gives.

## On the meter

**T-PEAK**: a 5 V supply with a 20 ms spike to 5.3 V on a slow speed
setting: the statistics' MAX misses it, the peak line catches it. Then
check the same at HIGH speed.

## Open questions

1. Do the peaks replace the statistics' MIN/MAX, or sit beside them?
2. Does the peak survive a range change (it should not: the samples
   across a range change are meaningless)?
3. Should the peak be recorded when the recording runs (so a log holds
   the spikes too)?
