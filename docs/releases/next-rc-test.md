# Next release (0.2.4): meter test plan and results

The bench card for the RCs after 0.2.3. Each change came from a forum
report or a contributor's PR, and was checked by host tests and the
simulator, then on a meter. From RC2 the RCs are public pre-releases
on GitHub, for anyone who wants to test. 0.2.3's card and results:
`0.2.3-rc-test.md`.

**Status of each row:** *open PR* (not in the RC yet), *in RC* (merged, in the
RC image), *pass* / *fail* (with the date and a note).

## RC4: 0.2.4-rc4 (built 2026-12-17)

RC3 plus bobbillybrown's first batch: #25 (R6), #19 (R7), #18 (R8),
#20 (R9), and #22, #23, #24 (R10). `make check` passes (490 host tests).

- Meter: `OpenOWON-0.2.4-rc4-xdm1241.bin` 171,520 B (17 packs, 12,800 B
  free), SHA-256 `7fd54d08…fed30940bf`; `*IDN?` reports `OpenOWON-0.2.4-rc4`.
- Link: no change (the version string only). The Link's own installer
  (`esp32/lib/mupd`) does not send #25's tail pack yet.
- Installed on the owner's meter through the Link (2026-12-17; the Link
  sends no tail pack): `*IDN?` `OpenOWON-0.2.4-rc4`, DC volts reads as
  before. The image's last pack (0x0802A800-0x0802C5FF) holds the end of
  `.rodata` and all of `.data`'s initial values (clock, AFE rate,
  calibration state), and the meter runs normally, so it arrived whole.
- R6 passed on the owner's meter (2026-12-17): reinstalled with
  `serial-update.py --reset` over the Link's USB, 17 packs plus the tail,
  27 s; back as `OpenOWON-0.2.4-rc4`, DC volts as before.
- R10 passed (2026-12-17): every function once on RC4, units and
  decimal points as before (owner). This also covers R4 step 6's
  "every function once".
- R8 and R9 passed (2026-12-17, owner): in capacitance, HOLD keeps the
  value and range with the part removed; auto-hold latches and beeps.
- R7 and R5 steps 4-5 passed (2026-12-17, the Mac's headphone output,
  ~0.9 V RMS): 1 kHz reads 999.991 Hz (-9 ppm, spread 0.015 Hz); at 60 Hz
  the 5 V range 0.90665 V against 50 V 0.90749 V (-0.09 %); dual FREQ on
  the 5 V range: no warning at 2 kHz (0.9062 V, 1999.95 Hz), "> 4 kHz:
  AC reads low" at 6 kHz (0.9100 V, 5999.87 Hz; owner saw it). The relays
  click while dual alternates, as documented. Auto-hold left on from R9
  froze the screen in the first try; rerun in Run.
- R3 and R4 passed on RC4 (2026-12-17, owner): digits change whole at
  HIGH and LOW (FIXED and STOCK), continuity follows every touch, no
  missed keys, DIGITS over SCPI (`SYST:SETT fixed_digits`) redraws at
  once both ways; after a power cycle the settings and the recording
  (18 points, `INT:REC?`) are kept; a saved reading (`SAVE:DATA?`
  `DCV,1.192,mVDC`) saves as before. **Every row of the card passes on
  RC4.**
- Open, not in RC4: #17 (factory record rejected for one capacitance slot
  below 0.6, which also drops R5's trim on that meter; PR to come) and
  #21 (HOLD in power mode: owner's call).

## RC3: 0.2.4-rc3 (built 2026-12-16, public pre-release)

RC2 plus #16 (R5): the 5 V AC range takes the meter's factory AC
bandwidth trim, as stock, and its 500 Hz warning goes.

- Meter: `OpenOWON-0.2.4-rc3-xdm1241.bin` 180,824 B (3,496 B free),
  SHA-256 `dd2dd938…f18760ae`; `*IDN?` reports `OpenOWON-0.2.4-rc3`.
  `make check` passes. R5 steps 1-3 passed on #16's image (2026-12-16),
  the same code as RC3 but for the version string.
- Link: no change since 0.2.3 (the version string only).
- Still to run on the owner's meter: R3, R4, and R5 steps 4-5.

## RC2: 0.2.4-rc2 (built 2026-12-15, public pre-release)

RC1 plus #9: bobbillybrown's #7 (link-time optimisation for the UI image)
and #8 (when only digits of the reading change, just their cells are sent),
merged onto RC1's reading strips. `make check` passes (482 tests).

- Meter: `OpenOWON-0.2.4-rc2-xdm1241.bin` 180,752 B (3,568 B free),
  SHA-256 `bfdc3081…3ee82c13`; `*IDN?` reports `OpenOWON-0.2.4-rc2`.
- Link: no change since 0.2.3 (the release's Link images carry the RC's
  version string only).
- Not yet run on the owner's meter: R3 and R4 below.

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
| R1 | SPEED in AC volts and AC current: each reading the mean of a window (HIGH as before; MID 500 ms, LOW 750 ms, VLO 1 s, ULO 2 s) | dev #79 | #77 | EEVblog #365 | pass (RC1, 2026-12-15) |
| R2 | The main reading no longer tears: drawn in five full-height strips, sent back to back (outside continuity, ranging, 15 ms recording) | dev #80 | #78 | EEVblog #334, #364, #366 | pass (RC1, 2026-12-15) |
| R3 | When only digits of the reading change, just their cells are sent, one burst each (bobbillybrown) | [#8](https://github.com/halucinatedhex/OpenOWON/pull/8), [#9](https://github.com/halucinatedhex/OpenOWON/pull/9) | - | EEVblog #334 | pass (RC4, 2026-12-17) |
| R4 | Link-time optimisation for the UI image: 3.8 KB smaller, slightly faster (bobbillybrown) | [#7](https://github.com/halucinatedhex/OpenOWON/pull/7) | - | OpenOWON#6 | pass (RC4, 2026-12-17) |
| R5 | AC volts 5 V and 50 V ranges: the factory's AC bandwidth trim (HY3131 R30 `ACC`), as stock; the 5 V range's 500 Hz warning goes | [#16](https://github.com/halucinatedhex/OpenOWON/pull/16) | [#11](https://github.com/halucinatedhex/OpenOWON/issues/11) | EEVblog #368 | pass (steps 1-3 on #16's image 2026-12-16; 4-5 on RC4 2026-12-17) |
| R6 | Installer: one extra 0xFF pack after the image, so OWON's bootloader can't cut the image's last pack short after a `--reset` (bobbillybrown) | [#25](https://github.com/halucinatedhex/OpenOWON/pull/25) | - | OpenOWON#6 | pass (RC4, 2026-12-17) |
| R7 | Frequency counts on the meter's own HY3131 clock: 4.9152 MHz when factory record +0x86 is 1 (as stock V4.9.1), else 4 MHz; ours is 0, unchanged (bobbillybrown) | [#19](https://github.com/halucinatedhex/OpenOWON/pull/19) | [#12](https://github.com/halucinatedhex/OpenOWON/issues/12) | OpenOWON#12 | pass (RC4, 2026-12-17) |
| R8 | HOLD also stops per-sample autoranging (capacitance climbed ranges behind a held display) (bobbillybrown) | [#18](https://github.com/halucinatedhex/OpenOWON/pull/18) | - | OpenOWON#6 | pass (RC4, 2026-12-17) |
| R9 | Auto-hold latches in capacitance: steady within 1 % there (bobbillybrown) | [#20](https://github.com/halucinatedhex/OpenOWON/pull/20) | - | OpenOWON#6 | pass (RC4, 2026-12-17) |
| R10 | Image space: powers of ten from a table (#22), measurement and data log at -Os (#23), simulator noise without cos() (#24): 9 KB smaller (bobbillybrown) | [#22](https://github.com/halucinatedhex/OpenOWON/pull/22), [#23](https://github.com/halucinatedhex/OpenOWON/pull/23), [#24](https://github.com/halucinatedhex/OpenOWON/pull/24) | [#6](https://github.com/halucinatedhex/OpenOWON/issues/6) | OpenOWON#6 | pass (RC4, 2026-12-17) |

## Merge notes

- #79 merged first; #80 rebased on it with no conflicts. Merged:
  `xdm1241-ui` 183,732 B of 184,320 (588 B free); `make check` passes.
- Owner (2026-12-15): AC LOW stays at 750 ms; R2's keys stay scanned
  between the strips (a scan is ~20 us).

## Tests (in order of play; ~20 min)

### R6-R10: RC4 (~10 min)

1. **R6, install:** install RC4 with `scripts/serial-update.py <port>
   <bin> --stock-gone --reset --confirm INSTALL` (it sends the tail pack;
   the Link's installer does not yet). Expect "Done" with no error,
   then `*IDN?` `OpenOWON-0.2.4-rc4`, and every screen
   drawn whole (fonts and tables sit at the image's end).
2. **R10, readouts:** one reading in each function and a few ranges
   (mV/V, Ω/kΩ/MΩ, nF/µF, mA, °C, dB): units and decimal points as on RC3.
3. **R7, frequency:** 1 kHz from the computer's audio out reads
   1000.0 Hz (±0.01 %), as on RC3: our clock byte is 0.
4. **R8, HOLD:** capacitance, a 100 nF part, HOLD, then take the part
   off: the range and the held value stay put until HOLD is released.
5. **R9, auto-hold:** capacitance, auto-hold on, 100 nF: it latches
   within a few seconds and beeps.

### R5: AC 5 V range against frequency (~10 min, the computer's audio out)

A 3.5 mm lead from the computer's headphone socket: tip (left) to V,
sleeve to COM. Output volume up (about 1 V RMS). No generator needed.

1. **Before the install (on RC2):** `scripts/ac-sweep.py <link-host>
   --out results/ac-before.csv`. It sets AC volts with no tone playing,
   checks the level, then sweeps 100 Hz-15 kHz. Expect RC2's roll-off:
   CHECK from about 1 kHz.
2. Install the RC (owner's OK).
3. `scripts/ac-sweep.py <link-host> --compare results/ac-before.csv
   --plot results/ac-5v.png`. **Pass:** the 5 V range within 1% of its
   100 Hz reading at every row up to 4 kHz (stock: -0.85% at 4 kHz).
   The 50 V column is for reference: it rolls off on its own.
4. AC volts at 60 Hz on a known source, 5 V and 50 V ranges: as before
   (within 0.25% of each other): the trim must not move the scale.
5. Dual display with FREQ on the 5 V range, 1-3 kHz: no "> 500 Hz"
   warning; above 4 kHz, "> 4 kHz: AC reads low".

**Result (2026-12-16, PR #16's image on the owner's meter, steps 1-3):
pass.** About 0.9 V RMS from the Mac's headphone socket:

| Hz | 5 V, RC2 | 5 V, with the trim | 50 V (both) |
| --- | --- | --- | --- |
| 500 | -0.91% | -0.03% | -0.05% |
| 1 k | -3.22% | -0.05% | -0.16% |
| 2 k | -8.53% | -0.02% | -0.50% |
| 3 k | -12.25% | +0.10% | -1.04% |
| 4 k | -14.43% | **+0.26%** | -1.81% |
| 8 k | -17.85% | +0.08% | -7.56% |
| 10 k | -19.74% | -1.62% | -12.64% |

`results/ac-sweep-20261216-rc2.csv`, `-rc3.csv` and the graph
`-5v.png`. The first version of the script judged 5 V against 50 V and
called this CHECK (+2.1% at 4 kHz): the 50 V range's own roll-off, the
same from a generator on 2026-11-13, so the script now judges the 5 V
range on its own readings. One `MEAS?` went unanswered mid-sweep (the
Link's SCPI port stalled for a few seconds); the script now drops that
reading and reconnects. Steps 4 and 5 passed on RC4 (2026-12-17, above).

### R3 and R4: digit cells and the whole image (~10 min, RC2)

1. DC V, DIGITS FIXED (the default), a changing source, SPEED HIGH then
   LOW: the digits change whole. The console heartbeat shows `cells=`
   about 10 a second and `bands=` near 0 while only digits change.
2. Utility → DIGITS STOCK: a change between 1 and 4 still looks whole
   (it goes as strips).
3. Continuity: tap and scratch the leads; the beeper follows every touch.
4. Tap F1-F5 quickly while the reading changes: no missed keys.
5. Over SCPI, with the menu closed, change DIGITS: the display follows.
6. Every function once (LTO changes the code of the whole image): DC V,
   AC V, ohms, continuity, diode, capacitance, frequency, DC and AC
   current, temperature. Record a few readings and save one; power-cycle:
   settings, the recording and the saved reading are kept.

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
| 2026-12-15 | RC2 built | done | Owner's go ("merge #9 and publish rc2 as pre-release"). Public `main` after #9, version strings only. Published as the pre-release `v0.2.4-rc2` before a run on the owner's meter. |
| 2026-12-15 | RC2 installed | done | Owner's go ("load rc2"). Meter through the Link (`/api/image?restore=0`, then `/api/install`, no power button), from `OpenOWON-0.2.4-rc1`, about 30 s: `*IDN?` reports `OpenOWON-0.2.4-rc2`, meter `ours`. Link unchanged (`link-0.2.3-rc2`). Next: R3 and R4. |
