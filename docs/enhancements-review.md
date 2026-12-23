# The enhancements file, reviewed

**Date:** 2026-12-22
**Reviews:** [`docs/enhancements.md`](enhancements.md) — a brainstorming session's
list of ideas and softkey layouts for the XDM1241.
**Status:** reviewed. One plan per idea is in
[`docs/superpowers/plans/`](superpowers/plans/); one issue draft per idea is in
[`docs/issues/`](issues/README.md).

## What this is

The enhancements file collects sixteen ideas in four groups — hands-free
audio, triggering and safety, visual and math helpers, and bench/lab
features — plus a set of softkey layouts for them. It is a brainstorming
session's output, not a specification: the layouts were "naively designed
out of context but here for reference".

This review does three things:

1. says, for every idea, **what the firmware already does** — several of
   the ideas are partly or wholly built;
2. says what each idea would **actually take** — the design, the risk, the
   size of the job;
3. gives every idea **a plan** and **an issue draft**, so the owner can
   prioritise and approve before any of it is built.

## The short version

| # | Idea | Already there? | The job | Size |
| --- | --- | --- | --- | --- |
| — | Voltage threshold buzz | **done** (B64) | — | — |
| E01 | Geiger-counter pitch scaling | no | a pitch that follows the reading | medium |
| E02 | Stability / settling chime | the detector exists | a sound event and a switch | **small** |
| E03 | Polarity-distinct beeps | the styles exist | a sign-aware sound event | **small** |
| E04 | Live-voltage alarm in Ω / continuity | no | a bench experiment first | **POC** |
| E05 | Glitch / brownout tripwire | the alarm exists | log-on-breach, hold-on-breach | medium |
| E06 | Auto-hold on probe contact | auto-hold exists | contact detection, re-arm | medium-hard |
| E07 | Component binning / tolerance matcher | no | a mode with a target and a tolerance | medium |
| E08 | Watts from a fixed V or a fixed R | the power mode exists | a user-set constant | small-medium |
| E09 | Logic-level visualizer | no | a level table and a FLOAT test | medium |
| E10 | LoZ ghost-voltage warning | no | a heuristic, and bench data | medium-hard |
| E11 | Lead null and wire-length estimate | a manual lead trim exists | one-tap null, an AWG table | small-medium |
| E12 | Fast peak detect (15 ms min-max) | MIN/MAX exists, but smoothed | a second peak tracker on the raw stream | small-medium |
| E13 | Moving-average / median filter | a stock filter exists | make it configurable, add median | medium |
| E14 | dBV / dBu, 4 Ω and 8 Ω references | dBm exists | two more maths, two more references | **small** |
| E15 | Custom scaling (mx + b) and units | no | a scale, an offset, a unit string | medium |

**The three that are nearly free** — E02, E03 and E14 — are the ones to
do first: each is a small, self-contained addition to a layer that
already exists, and each is visible immediately.

**The two that need the bench** — E04 and E10 — must not be written
before they are measured. Both are heuristics about the physical world:
whether a live voltage is visible in ohms mode, and what a capacitively
coupled "ghost" looks like against a driven rail. The plans for them are
experiments first, code second.

## The ideas, one by one

### E01 — Geiger-counter pitch scaling

*Map the reading to the beeper's pitch: hunting a short by ear.*

The sound layer already produces a pitch and a level on every tick
(`sound_tick()`, `lib/app/app.c:1509`) and the board's tone call takes a
pitch (`hal_tone()`, `lib/hal/hal.h:52`), so the mechanism exists. What
is new is a mode where the pitch follows the reading.

The hard part is not the pitch, it is the *mapping*: a linear map sounds
scratchy (the pitch changes every 15 ms), so the pitch has to be
quantised (an octave or a twelfth per step) and smoothed, and it has to
follow the **range**, not the absolute value, or a range change makes the
pitch jump. The direction is per function: in ohms, 0 Ω should be the
*loud* end (the short), so the pitch falls as the resistance rises.

Plan: [E01](superpowers/plans/2026-12-22-enh-01-geiger-pitch.md>).

### E02 — Stability / settling chime

*A soft double-chirp the moment a reading settles within a tolerance.*

The detector is already there: the auto-hold counts how long a reading
has been steady (`autohold()`, `lib/app/app.c:1523`) and beeps when it
holds. What the idea adds is a chime that fires *without* auto-hold
taking the reading, and a tolerance the owner sets.

This is the smallest idea in the file: a sound event, a counter of its
own, and a switch.

Plan: [E02](superpowers/plans/2026-12-22-enh-02-settling-chime.md>).

### E03 — Polarity-distinct beeps

*A different tone for a negative reading than for a positive one.*

The beep styles already include a two-tone (`SND_TWOTONE`,
`lib/app/sound.h:32`) and the app knows the sign of the reading. What is
missing is a sound event that carries the sign, so the tone can differ.

Plan: [E03](superpowers/plans/2026-12-22-enh-03-polarity-tones.md>).

### E04 — Live-voltage alarm in Ω and continuity

*Warn when the board is still live and you are about to measure
resistance.*

This is the idea that most deserves its own investigation, because it is
a safety feature and because the answer is not known: in ohms mode the
HY3131 measures through a constant-current source, so a voltage across
the probes adds to the reading — but how much, and whether it can be
told apart from the resistance, is a bench question.

The plan is therefore an experiment first: apply a known voltage across
a high resistance in ohms mode, and see how the reading and the raw ADC
value move. Only then is there anything to design.

Plan: [E04](superpowers/plans/2026-12-22-enh-04-live-voltage-alarm.md>).

### E05 — Glitch / brownout tripwire

*Watch a rail at 65 readings a second, and catch the millisecond it
dips.*

The alarm is already there (the Buzz, `buzz_over()`,
`lib/app/app.c:996`) and the recording is already there. What is new is
the **trigger**: start the recording when the reading leaves a band, and
hold the worst excursion on screen.

The band the alarm already keeps is most of a "window" mode, so E05 is
mostly the tripwire part: an action on a breach.

Plan: [E05](superpowers/plans/2026-12-22-enh-05-tripwire.md>).

### E06 — Auto-zero / auto-hold on probe contact

*Freeze the reading when the probes land on a live circuit, and re-arm
when they lift.*

Auto-hold already freezes a settled reading and beeps. What the idea
adds is the *contact* event: the meter should notice the probes leaving
open-circuit and touching something, and it should re-arm by itself.

The hard part is deciding what "open" means in each function: in volts
an open input reads a small noisy value, in ohms it reads over-range,
in capacitance it reads a small value. The plan works through the
functions and says which ones can do it.

Plan: [E06](superpowers/plans/2026-12-22-enh-06-auto-hold-on-contact.md>).

### E07 — Component binning / tolerance matcher

*Set a target and a tolerance; sort a pile of parts by ear and by eye.*

A mode with a target, a tolerance and two counters. The app already has
the machinery for a mode with state (MATH's dB reference, the Buzz's
settings), so this is mostly a new mode, a new display line and a
pass/fail sound.

Plan: [E07](superpowers/plans/2026-12-22-enh-07-binning.md>).

### E08 — Live wattage with a fixed voltage or a fixed load

*Lock in 12.0 V or 8 Ω and read real watts.*

The **power mode** already exists (`app_power_on()`,
`lib/app/app.c:493`): with DC volts and DC current in the dual display,
the second line is the real power. What the idea adds is a *constant*:
power from a fixed voltage (P = V²/R with the meter reading the
current) or from a fixed resistance (P = V·I with the meter reading the
voltage).

Plan: [E08](superpowers/plans/2026-12-22-enh-08-watts-constant.md>).

### E09 — Logic-level visualizer

*Show HIGH, LOW or FLOAT next to the reading.*

A table of logic families and their thresholds, and a FLOAT test for an
unconnected input. The FLOAT test is the interesting part: the DC input
is 10 MΩ, so a floating probe reads a small noisy value — the app
already has the machinery for "below the floor" (`meas_below_floor()`),
which AC uses today.

Plan: [E09](superpowers/plans/2026-12-22-enh-09-logic-level.md>).

### E10 — LoZ ghost-voltage warning

*Warn that a "live" wire is only picking up capacitive coupling.*

A real Fluke 117 solves this with a switched low-impedance input; the
firmware cannot add hardware. What it *can* do is recognise the
signature: a driven source reads the same on two ranges, while a
capacitively coupled ghost reads roughly a tenth of the value on the
higher range (the coupling capacitance divides with the input
impedance).

That is a heuristic, and it needs bench data before it is trusted: a
table of ghost readings against driven readings, with the range pairs
that tell them apart.

Plan: [E10](superpowers/plans/2026-12-22-enh-10-ghost-voltage.md>).

### E11 — Lead null and wire-length estimate

*One press to null the leads; the gauge and the length of the wire.*

A manual lead trim already exists (Utility → **RTD LEADS**). What is new
is the one-tap capture (the same as REL, but stored as the lead
resistance) and the length estimate: with the gauge known, the
resistance gives a length through a table of ohms per metre.

Plan: [E11](superpowers/plans/2026-12-22-enh-11-lead-null-wire-length.md>).

### E12 — Fast peak detect (15 ms min-max)

*Catch a spike too short for the display to show.*

The MIN/MAX in STATS is computed from the **displayed** value
(`lib/app/app.c:1601`), so it misses anything shorter than a display
update. The raw samples are available at the acquisition layer
(`meas_filter_push()`, `lib/app/app.c:1483`), so a second pair of
trackers over the raw stream would catch the true peaks.

Plan: [E12](superpowers/plans/2026-12-22-enh-12-fast-peak-detect.md>).

### E13 — Moving-average / median filter

*Keithley-style conditioning: a moving average, a repeating average, a
median, and a window that snaps on a step.*

A stock-style filter already exists: the samples between two display
updates are averaged, and a step of more than 10% of full scale restarts
the average (`meas_filter_push()`, `lib/measure/meas.c:396`). What is
new is that it is **configurable** — the number of samples, the window
percentage, and a median mode.

Plan: [E13](superpowers/plans/2026-12-22-enh-13-filter.md>).

### E14 — dBV, dBu, and 4 Ω / 8 Ω references

*dBV for audio and RF work; 4 Ω and 8 Ω for speaker outputs.*

dBm exists (`meas_dbm()`, `lib/measure/meas.c:433`) with seventeen
reference impedances — 50, 75, 93, 110, 124, 125, 135, 150, 250, 300,
500, 600, 800, 900, 1000, 1200 and 8000 Ω — but **not** 4 Ω or 8 Ω, and
there is no dBV.

dBV is dBm at 1 mW into 1 Ω, i.e. 20·log₁₀(V); dBu is dBV at 0.775 V.
All three are a few lines of arithmetic and a longer reference list.

Plan: [E14](superpowers/plans/2026-12-22-enh-14-dbv-and-references.md>).

### E15 — Custom scaling (mx + b) and sensor units

*Turn a shunt into an ammeter, a 4–20 mA loop into a percentage.*

A MATH mode with a multiplier, an offset and a unit string. The presets
in the idea (a 0.1 Ω shunt, an LM35, a 4–20 mA loop) are just three
(m, b, unit) triples, so they cost nothing beyond the mode itself.

Plan: [E15](superpowers/plans/2026-12-22-enh-15-custom-scaling.md>).

## The layouts

The file's layouts are worth reading for what they get right, and worth
not following literally.

**What they get right.** The interaction model in the file is the model
the firmware already ships: the **RANGE key is OK** in a modal, the
**arrow keys** move the selection and change the value, the **RANGE key
switches the unit** where a unit exists, a **sub-menu keeps BACK on F5**,
and a control with a list **opens a popup with the current choice
highlighted**. Every one of those is in the shipped Buzz UI (decisions
0017, 0020, 0021, 0022, 0027 in [`docs/logs/`](logs/README.md)). The
file also proposes the right *shape* for a feature with many settings: a
sub-menu whose rows are the settings, which is exactly what the Buzz
sub-menu is.

**What conflicts.** The root layouts replace the softkey column with five
feature keys — `VIEW | THRESH | LOGIC | FILTER | MATH` in volts,
`VIEW | AUDIO | ZERO/REL | BIN | V-SAFE` in ohms. The shipped column is
stock's shape: `REL | RANGE | VIEW | Buzz | SPEED`, and the app builds it
per function already. Two of the proposals' keys are ones the meter
already has and people reach for: **REL** (in the ohms layout it is
replaced by ZERO/REL, and in the volts layout it is simply gone) and
**RANGE** (gone in both).

The proposal's own layout rules say a sub-menu uses four softkeys and
F5 for BACK, and the shipped Buzz sub-menu does exactly that ✓. So the
sub-menu pattern is agreed; only the *root* layout is in question.

**The recommendation** is in decision
[0029](logs/0029-the-column-keeps-its-shape.md): the column keeps
stock's shape, and a feature that needs more than one setting takes the
column for itself while it is open (the Buzz pattern), and a feature with
one setting takes a modal on its own key (the VIEW and SPEED pattern).
The F5 shortcut is where the *next* feature goes when the column has no
room — it is already a modal that can hold SPEED, THEME or BEEPER.

Two of the proposed rows are worth keeping as they are written, because
they describe features that are not in the table above and are not
planned: the **dual-tone polarity** row (that is E03) and the
**TRIPWIRE** row (that is E05). The **ZERO LEADS / WIRE / GAUGE** row
set is E11, and the **BIN** row set is E07.

**One thing the file asks for that the firmware cannot do**: a numeric
entry field, where the owner types a value. The meter has no keyboard
and no way to type digits, so every value in this firmware is edited
with the arrow keys, one increment at a time. The layouts' "inline edit"
rows are therefore *arrow-key* edits (as the Buzz threshold is), with the
RANGE key switching the unit. The plans follow that rule throughout.

## What to do next

Nothing here is built until the owner picks an order. The recommended
first four, by value for the effort:

1. **E14** (dBV, dBu, 4 Ω and 8 Ω) — small, and it completes something
   that is already there.
2. **E02** (the settling chime) — small, and it is the idea the file
   opens with for pinout work.
3. **E03** (the polarity tones) — small, and it makes the continuity
   beep more useful.
4. **E11** (the one-tap lead null) — small-medium, and every ohms
   measurement gets better.

Then **E12** (fast peak detect) and **E08** (watts from a constant),
which are also small. After that the medium ones, in the order the file
lists them. The two bench ones (**E04**, **E10**) are worth doing
*early* as experiments, even if the code comes later: they are the two
ideas that could change the plan.

Every plan carries the same shape: what it does, what it touches in the
code, the UI, the settings, the tests, the risks, and the bench card.
