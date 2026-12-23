# E13-filter — Feature: a configurable digital filter (moving, repeating, median)

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: a configurable digital filter (moving, repeating, median)

**Labels:** enhancement

---

**What it would do**

Keithley-style signal conditioning, as a sub-menu:

- **MODE** — `MOVING` (a rolling average), `REPEATING` (average N samples,
  show one rock-solid reading, clear the buffer), `MEDIAN` (which throws
  away single-sample spikes).
- **SAMPLES** — how many, 2 to 100.
- **WINDOW** — `OFF`, ±0.5%, ±1%, ±2%, ±5%, ±10%: if a new reading jumps
  outside the window, the filter flushes and snaps to the new value at once.

**Why**

From the XDM1241 feature list: "measuring current draw on a microcontroller
that wakes up every second — the window filter snaps immediately to the
new value when it wakes, while smoothing out PWM noise while it's awake".

**What the firmware already has**

- A stock-style filter already in the acquisition path: the samples between
  two display updates are averaged, and a step of more than **10% of full
  scale** restarts the average and holds it until the next update
  (`meas_filter_push()`, `lib/measure/meas.c`). That is the Keithley
  *window* behaviour, at a fixed 10%.
- The AFE's own digital filter, which is separate and earlier in the chain.

**What it would take**

- Making the filter configurable: the number of samples, and the window
  percentage (which exists at a fixed 10% today).
- A median mode, which needs the last N samples held — RAM: 100 doubles is
  800 bytes on a chip with 48 KB, which is affordable but not free; the
  filter buffer is already 200 entries.
- A repeating mode: average N, display, clear.
- A place to put the settings: the layouts suggest a FILTER sub-menu, which
  fits the pattern of a feature with several settings (the Buzz sub-menu).

**Open questions**

- Does the filter apply to every function, or only volts and current?
- What is the default: the stock behaviour (a fixed 10% window), so that
  nothing changes for an owner who does not touch it?
- Does the filter sit before or after REL, and before or after the
  statistics?

**Related**

- The acquisition and filtering notes in `docs/measurement.md`; the speed
  setting, which changes how often the display updates.
