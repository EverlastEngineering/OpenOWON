# 0.2.5: meter test plan and results

The bench card for the RCs after 0.2.4. Each change came from a forum
report, was checked by host tests and the simulator, then goes on a meter.
The RCs are public pre-releases on GitHub, for anyone who wants to test.
0.2.4's card and results: `0.2.4-rc-test.md`.

**Status of each row:** *open PR* (not in the RC yet), *in RC* (merged, in the
RC image), *pass* / *fail* (with the date and a note).

## RC5: 0.2.5-rc5 (not built yet)

RC4 plus **B64: Buzz**, the DC volts threshold alarm, and the fixes the
owner's bench found in it (the defects listed below). `make check`
passes (550 host tests). **Not yet on the owner's meter.**

- The Buzz work is on the branch `feature/buzz-per-function-threshold`,
  stacked on `feature/buzz-one-step-ladder`, on
  `feature/buzz-threshold-arithmetic`, on
  `feature/buzz-powerup-recall`, on `feature/buzz-step-modal-range`, on
  `feature/buzz-view-modal`, on `feature/buzz-graph-clear`, on
  `feature/buzz-f5-clear`, on `feature/beep-threshold`.
- The open-defects folder (`docs/current-defects/`) holds one file: the
  Buzz alarm on every screen, which is **planned** (decision 0038) and
  waiting for the owner to agree the plan. CI checks that the folder is
  empty save for its README on every pull request.

## RC4: 0.2.5-rc4 (built 2026-12-22, public pre-release)

RC3 plus #41 (R6: ohms autoranging as fast as before RC2; EEVblog #394)
and #42 (docs: ohms results from #13, two meters in the install guide).
`make check` passes (521 host tests). Not yet on the owner's meter.

- Meter: `OpenOWON-0.2.5-rc4-xdm1241.bin` 175,120 B (**18 packs**, 9,200 B
  free), SHA-256 `785a442d…3f23eaac`; `*IDN?` reports `OpenOWON-0.2.5-rc4`.
- Link: `link-0.2.5-rc4` (no Link or page change).

## RC3: 0.2.5-rc3 (built 2026-12-21, public pre-release)

RC2 plus #39 (R5: bar graph OFF / ON / CENTRE, ON full width for either
sign, the bar on every reading). `make check` passes (519 host tests). Not
yet on the owner's meter.

- Meter: `OpenOWON-0.2.5-rc3-xdm1241.bin` 175,104 B (**18 packs**, 9,216 B
  free), SHA-256 `6a3095e0…b833060f`; `*IDN?` reports `OpenOWON-0.2.5-rc3`.
- Link: `link-0.2.5-rc3` (no page change for R5: the page shows the
  three-way BAR GRAPH setting from the meter's settings list).

## RC2: 0.2.5-rc2 (built 2026-12-20, public pre-release)

RC1 plus #33 (R4: autoranging doesn't hunt, `DIAG:RANGE?`). `make check`
passes (512 host tests). Built for Aldo22 to check while the owner is away
from the meter: not yet on the owner's meter.

- Meter: `OpenOWON-0.2.5-rc2-xdm1241.bin` 173,896 B (17 packs, 10,424 B
  free), SHA-256 `2e59c508…5f297e8fd1`; `*IDN?` reports `OpenOWON-0.2.5-rc2`.
- Link: `link-0.2.5-rc2`; needed to send `DIAG:RANGE?` over the Link's
  SCPI port (older Links refuse it). Over a plain USB serial adapter no
  Link update is needed.

## RC1: 0.2.5-rc1 (built 2026-12-20, public pre-release)

0.2.4 plus #27 (R1), #30 (R2) and #31 (R3). `make check` passes (503 host
tests).

- Meter: `OpenOWON-0.2.5-rc1-xdm1241.bin` 172,584 B (17 packs, 11,736 B
  free), SHA-256 `3ad77e7b…6eae0747bd`; `*IDN?` reports `OpenOWON-0.2.5-rc1`.
- Link: `link-0.2.5-rc1`, with the RC's page (R1, and R2's "dB reference"
  row); needed for R1 and R2 step 6.
- For review (owner, 2026-12-20): the dB REFERENCE entry (1 dB row plus a
  FINE 0.01 dB row) and the REL label in dBm (unit "dB", top bar "REL dBm").

## Setup (once, ~5 min)

1. Meter on the Link, running `OpenOWON-0.2.4`. `*IDN?` first.
2. Owner's OK, then install the RC's meter image through the Link
   (`/api/image`, then `/api/install`) and the Link image with the RC's page.
   The update clears OpenOWON's settings, recordings and saved readings (B8);
   calibration is never touched.
3. Utility shows the RC's version. A quick DC volts reading on a known
   source still reads as before (regression smoke).

## Changes in this RC

| # | Change | PR | Issue | Source | Status |
| --- | --- | --- | --- | --- | --- |
| R1 | Link page / Live view: the reading's minus sign keeps its place, so the digits don't move sideways as a reading near zero changes sign (hugo) | [#27](https://github.com/halucinatedhex/OpenOWON/pull/27) | [#26](https://github.com/halucinatedhex/OpenOWON/issues/26) | EEVblog #375 | in RC1 |
| R2 | MATH dB like stock: off → STATS → dBm → dB → off in volts; dBm or dB in the big digits, the volts and the reference on the line under them; Utility → dB REFERENCE (1 dB, FINE 0.01 dB; -200 to +200 dBm, kept); SCPI, SAVE, recording, graph and the Link page show the same figure (Aldo22) | [#30](https://github.com/halucinatedhex/OpenOWON/pull/30) | [#28](https://github.com/halucinatedhex/OpenOWON/issues/28) | EEVblog #380, #382 | in RC1 |
| R4 | Autoranging doesn't hunt: after an overload sends it up from a range, back down onto it only after 2 s and two low readings in a row (the wait doubles if it hunts anyway); in AC a reading under 1% of a range goes down one step at a time from the top; `DIAG:RANGE?` lists the last 8 range changes (Aldo22) | [#33](https://github.com/halucinatedhex/OpenOWON/pull/33) | [#32](https://github.com/halucinatedhex/OpenOWON/issues/32) | EEVblog #388 | in RC2 |
| R5 | Bar graph: BAR GRAPH OFF / ON / CENTRE. ON is full width for either sign (the reading's size from the left, a minus at the left end when negative); CENTRE is the bar as it was (zero in the middle for DC and REL). The bar follows every conversion while the digits keep SPEED's pace (at VLO/ULO each sample, not the window's mean); only its strip is redrawn between readings (Aldo22) | [#39](https://github.com/halucinatedhex/OpenOWON/pull/39) | [#38](https://github.com/halucinatedhex/OpenOWON/issues/38) | EEVblog #390 | in RC3 |
| R6 | Ohms autoranging as fast as before 0.2.5-rc2: issue #32's anti-hunt guard no longer applies to ohms, where an overload means lifted leads (4 MΩ → 100 Ω 303 ms again, not 703; probing parts one after another no longer counts as hunting) (computerchemist) | [#41](https://github.com/halucinatedhex/OpenOWON/pull/41) | [#40](https://github.com/halucinatedhex/OpenOWON/issues/40) | EEVblog #394 | in RC4 |
| B64 | Buzz: a threshold alarm for DC volts. The fifth button (an F5 shortcut) opens a submenu with the threshold, the increment, the sign and Back; the alarm sounds while the reading is at or above the threshold. The defects found on the meter were fixed: CLEAR is F4 again (Buzz moved to the F5 rotation), the graph and histogram screens have a CLEAR button, the VIEW list stays up and visible on every view, BUZZ AT POWER UP reads RECALL, adding a step adds it to the threshold instead of rounding it, and the increment list is one list of six with the RANGE key as OK (the hint is off the Buzz screens) | — | — | owner's bench | in RC5 (not built) |
| R3 | REL in dBm or dB works on the dB figure: the level it is pressed at reads 0.00 dB, twice the voltage +6.02 dB; dBm and dB always from the volts as measured (it read about -80 dBm). REL off returns to dBm or dB; the dB REFERENCE is not touched; a MATH change across dBm/dB turns REL off (Aldo22) | [#31](https://github.com/halucinatedhex/OpenOWON/pull/31)  | [#29](https://github.com/halucinatedhex/OpenOWON/issues/29) | EEVblog #382 | in RC1 |

## Tests (in order of play; ~30 min)

### R2: dBm and dB on the keys (~15 min, a steady AC source)

A steady AC source of about 0.5-2 V RMS into V/COM: a generator, or the
computer's headphone output playing a 1 kHz tone (volume fixed). AC volts,
autorange. Note the volts reading first.

1. **The cycle:** MATH four times. **Pass:** STATS, then dBm, then dB, then
   off (top bar: STATS, dBm, dB, nothing). In ohms, MATH goes STATS → off.
2. **dBm big:** MATH to dBm. **Pass:** the big digits show dBm with two
   decimals and the unit dBm; the line under them `<volts> V AC   REF 600 Ω`.
   Check the figure: dBm = 10·log10(V² / 600 × 1000); 0.7746 V is 0.00 dBm,
   1.000 V is +2.22 dBm. F5 (REF) steps the impedance: 600 → 800 Ω lowers it
   by 1.25 dB.
3. **dB REFERENCE:** F5 back to 600 Ω (or Utility → dBm REFERENCE). Utility →
   dB REFERENCE: RIGHT ten times reads `10.00 dBm`; FINE, LEFT eight times
   reads `9.92 dBm`. EXIT.
4. **dB big:** MATH to dB. **Pass:** big digits = the dBm from step 2 minus
   9.92 (0.7746 V reads -9.92 dB), unit dB, the line under them
   `<volts> V AC   REF 9.92 dBm`.
5. **SCPI agrees:** `CALC:FUNC?` answers `DB`; `MEAS?` within 0.01 of the big
   digits; `MEAS:SHOW?` the big digits with `dB` (`-9.92dB`).
   `CALC:FUNC DBM` turns the display to dBm; `CALC:DB:REF 3` sets the menu's
   dB REFERENCE to `3.00 dBm`. Set it back to 9.92 from the menu.
6. **Link page:** the big reading on the page shows the dB figure and `dB`;
   the settings drawer has "dB reference (0.01 dBm)" at 992.
7. **Kept:** with dB showing, SAVE KEY on (RECORD twice, F1, EXIT), F5 saves:
   the SAVED list shows `-9.92 dB` (or the reading). Power-cycle: Utility →
   dB REFERENCE still `9.92 dBm` (MATH itself starts off, as before).
8. **Overload:** AC volts manual 500 mV range with more than 0.55 V in, MATH
   to dBm: `overload` in the big digits, `REF 600 Ω` alone under them; no
   `-inf` or `nan` anywhere.

### R3: REL in dBm and dB (~5 min, the R2 setup)

The same steady AC source; a way to change its level by a known ratio
helps (a generator's amplitude doubled, or the computer's volume slider
with the volts read in AC volts first). Without one, steps 1, 4 and 5.

1. MATH to dBm, then F1 (REL). **Pass:** big digits `0.00`, unit dB, REL in
   the top bar; the line under them `<volts> V AC   REL <level> dBm`, the
   level being the dBm before REL.
2. Double the voltage (watch the volts on the line under the digits).
   **Pass:** about +6.02 dB; half the voltage about -6.02 dB. The volts on
   the line are the real volts, not a difference.
3. F5 (REF) steps the impedance: the dB figure does not change.
4. F1 again (REL off). **Pass:** back to dBm, unit dBm. Then MATH to dB:
   F1, `0.00`; F1 off: dB against the dB REFERENCE as before (Utility still
   shows the same dB REFERENCE).
5. SCPI with REL on in dBm: `CALC:FUNC?` answers `NULL`; `MEAS?` and
   `MEAS:SHOW?` give the big digits (`6.02dB`). `CALC:STAT OFF`: REL and
   MATH off. With REL on, MATH (to dB, or off) turns REL off.

### R4: autoranging at 0.6 V (~5 min, an adjustable source)

A generator (1 kHz sine) or any AC source that can be set to 0.5, 0.6 and
0.7 V RMS; then a DC source for the same three. Autorange on (F2), a USB
terminal or the Link's SCPI port open. Ear on the relays.

1. **AC volts.** 0.5 V: settles on 500 mV. Step to 0.6 V. **Pass:** a few
   relay clicks (500 mV → 750 V → 50 V → 5 V), then silence; on 5 V within
   ~3 s, reading steady at ~0.6000 V. Wait 30 s: no more clicks.
2. Step to 0.7 V: no click, 0.7000 V. Back to 0.5 V: down to 500 mV within
   ~3 s, then silence.
3. **DC volts,** the same 0.5 / 0.6 / 0.7 V. **Pass:** 0.6 V goes to 5 V
   (one or two clicks) and stays.
4. Send `DIAG:RANGE?` and paste the answer into the results (one line,
   the last 8 range changes). If anything kept clicking, send it while it
   clicks, and once more after.

### R5: the bar graph (~5 min, a DC source that can go negative)

A DC source of a few volts whose polarity you can swap (a bench supply, or
a cell with the leads reversed); for step 4 a pot or a supply you can turn
by hand. DC volts, autorange, SPEED low.

1. Utility → BAR GRAPH: RIGHT shows ON, again CENTRE, again OFF. Set ON.
2. **Full width:** about +2.5 V in (5 V range). **Pass:** the bar fills
   about half the width from the left, no minus. Swap the leads (-2.5 V).
   **Pass:** the same length from the left, a minus at the bar's left end.
   Over full scale on a manual range (UP, DOWN for manual 5 V, then more
   than 5.5 V): the whole bar in the warning colour.
3. **CENTRE:** Utility → BAR GRAPH to CENTRE. **Pass:** as 0.2.4: zero in
   the middle, -2.5 V goes left a quarter of the width. Back to ON.
4. **Every reading:** SPEED VLO (F5 or Utility). Turn the source slowly.
   **Pass:** the bar moves smoothly (about 4 steps a second) while the
   digits change once a second; at ULO once every two seconds. RUN/STOP
   (HOLD): the bar stops with the digits. Keys answer as before; in
   continuity the beeper is as quick as before with the bar on.

### R6: ohms autoranging speed (~3 min, a few resistors, e.g. 100 Ω to 1 MΩ)

Ohms, autorange on (F2), leads open (OL on the top range).

1. Touch the resistors one after another, lifting the leads for about a
   second between them. **Pass:** each reading appears as quickly as the
   first one did, about half a second; none takes noticeably longer.
2. Hold a 4.7 MΩ (or 1 MΩ), then move straight to a 100 Ω without
   lifting for long. **Pass:** 100 Ω within about half a second.
3. Volts are unchanged: R4 still passes (a quick check of R4 step 1).

### R1: the Live view's sign (~3 min)

1. DC volts with the leads shorted (a reading flickering around 0.0000), the
   Link page open on a computer.
2. **Pass:** as the reading goes between `0.0000` and `-0.0001`, the digits
   stay where they are; the minus shows and hides in its own place.

## Results

| Date | Row | Result | Note |
| --- | --- | --- | --- |
| 2026-12-20 | Setup | pass | RC1 installed on the owner's meter through the Link (`/api/image`, `/api/install`, from 0.2.4-rc4); `*IDN?` reports `OpenOWON-0.2.5-rc1`; DC volts reads. The Link still runs `link-0.2.3-rc2` (R1 and R2 step 6 need the RC's Link image) |
| 2026-12-21 | R4 | pass (Aldo22) | 0.2.5-rc2 on his meter: "Auto ranging works now!" (EEVblog #390). AC or DC not stated; no `DIAG:RANGE?` needed |
