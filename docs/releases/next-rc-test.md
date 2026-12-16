# Next release (0.2.4): meter test plan and results

The owner's bench card for the RCs after 0.2.3. Each change came from a
forum report, was made as one PR on OpenOWON-dev, and was checked by host
tests and the simulator, then on the meter here. 0.2.3's card and results:
`0.2.3-rc-test.md`.

**Status of each row:** *open PR* (not in the RC yet), *in RC* (merged, in the
RC image), *pass* / *fail* (with the date and a note).

## RC1: 0.2.4-rc1 (built 2026-12-15)

0.2.3 plus #79 (R1) and #80 (R2), both merged into `serial-path`
(54882e0); branch `rc-0.2.4` (a6eb0c1, the version strings only), in the
`.claude/worktrees/rc` worktree. `make check` passes (480 host tests).

- Meter: `.claude/worktrees/rc/build/OpenOWON-0.2.4-rc1-xdm1241.bin`
  183,740 B (18 packs, 580 B free), SHA-256 `c09be7dd…5f22f73`;
  `*IDN?` reports `OpenOWON-0.2.4-rc1`.
- Link: **no change since 0.2.3** (nothing under `esp32/` changed). The
  Link stays on `link-0.2.3-rc2`; no Link image in this RC.

## Setup (once, ~5 min)

1. Meter on the Link, running `OpenOWON-0.2.3-rc2`. `*IDN?` first.
2. Owner's OK, then install the RC through the Link (`/api/image`, then
   `/api/install`). The update clears OpenOWON's settings, recordings and
   saved readings (B8); calibration is never touched.
3. Utility shows the RC's version. A quick DC volts reading on a known
   source still reads as before (regression smoke).

## Changes in this RC

| # | Change | PR | Issue | Source | Status |
| --- | --- | --- | --- | --- | --- |
| R1 | SPEED in AC volts and AC current: each reading the mean of a window (HIGH as before; MID 500 ms, LOW 750 ms, VLO 1 s, ULO 2 s) | [#79](https://github.com/halucinatedhex/OpenOWON-dev/pull/79) | #77 | EEVblog #365 | pass (RC1, 2026-12-15) |
| R2 | The main reading no longer tears: drawn in five full-height strips, sent back to back (outside continuity, ranging, 15 ms recording) | [#80](https://github.com/halucinatedhex/OpenOWON-dev/pull/80) | #78 | EEVblog #334, #364, #366 | pass (RC1, 2026-12-15) |

## Merge notes

- #79 merged first; #80 rebased on it with no conflicts. Merged:
  `xdm1241-ui` 183,732 B of 184,320 (588 B free); `make check` passes.
- Owner (2026-12-15): AC LOW stays at 750 ms; R2's keys stay scanned
  between the strips (a scan is ~20 us).

## Tests (in order of play; ~20 min)

### R2: the main reading draws whole (~5 min, a changing DC source)

1. DC V, a source that changes (a bench supply turned slowly around
   1-4 V, or the leads moved between two cells). The default theme.
2. SPEED HIGH, then MID: watch the main digits while the reading changes.
   **Pass:** the number changes at once, as a whole; no digit shows a new
   top over an old bottom (nor a new left over an old right).
3. Same at SPEED LOW: as step 2, and no slower than 0.2.3.
4. At HIGH with the reading changing: readings per second as in 0.2.3
   (console heartbeat `samples=` / `frames=`, or `MEAS?` timing).
5. Continuity at HIGH: tap the leads together quickly several times, and
   scratch them. **Pass:** the beeper follows every touch, as in 0.2.3.
6. While the reading changes at HIGH, tap F1-F5 and a function key quickly
   and lightly. **Pass:** no missed keys.

### R1: SPEED in AC (~10 min, a generator, ~1 V RMS, 50-1000 Hz)

Generator into V/COM, AC volts, autorange:

1. SPEED HIGH: readings change ~4 times a second, as in 0.2.3.
2. MID, then LOW: a reading every ~0.5 s, then ~0.75 s, each calmer than
   the step above.
3. VLO, then ULO: one a second, then one every two seconds.
4. **With the generator off before any range change:** at LOW, RANGE up,
   then AUTO again: a reading within ~1 s of each change, never an
   average across two ranges.
5. At LOW, REL (F1): the next reading is ~0, not an average across the
   press. REL off.
6. At LOW, MATH → STATS for 30 s: N grows by ~40.
7. At LOW, dual with FREQ (DUAL → F1): AC every ~0.75 s; Hz at its own
   pace, as in 0.2.3.
8. Optional: AC current on the mA jack with a small AC current: steps 1-2.
9. SCPI at LOW: `RATE?` answers `S`; `MEAS?` matches the display.

## Results

| Date | Row | Result | Note |
| --- | --- | --- | --- |
| 2026-12-15 | RC1 built | done | Owner's go ("merge 79 and 80, build rc1"). #79 and #80 merged; `make check` passes on `rc-0.2.4`. Meter image only. Not installed: waiting for the owner's OK. |
| 2026-12-15 | RC1 installed | done | Owner's go ("load rc1"). Meter through the Link (`/api/image?restore=0`, then `/api/install`, no power button), from `OpenOWON-0.2.3-rc2`: `*IDN?` reports `OpenOWON-0.2.4-rc1`, meter `ours`. Link unchanged (`link-0.2.3-rc2`). Next: Setup step 3 (DC V smoke), then R2 with a changing DC source. |
| 2026-12-15 | Setup 3 | pass | DC V smoke on RC1 (owner: "all good"). |
| 2026-12-15 | R2 | pass | The main reading changes whole at HIGH, MID and LOW; continuity and keys as before. |
| 2026-12-15 | R1 | pass | SPEED changes AC's pace and calm as listed. Every row passes on RC1. |
