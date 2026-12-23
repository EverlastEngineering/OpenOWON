# B64 — DC volts threshold beep: implementation plan

**Date:** 2026-12-21
**Status:** in progress
**Branch:** `feature/beep-threshold`
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it is

The owner wants a threshold alarm in DC volts: set a number, and the
meter sounds the continuity tone for as long as the reading is at or
above it. The use is a pinout — set 5 V, put the meter on a rail, and
hear it when the rail is there, without looking at the screen.

The on-screen RANGE button (F2) becomes BEEP in DC volts. The first run
opens a setup screen; after that BEEP is an OFF/ON toggle and the values
live in the Utility menu.

## Where the code is

| File | What changes |
| --- | --- |
| `lib/app/app.h` | the state and the constants |
| `lib/app/app.c` | the tables, the keys, the setup screen, the alarm |
| `lib/app/menu.h` | four new `MI_` rows |
| `lib/app/menu.c` | their labels, values and steps |
| `lib/app/settings.c` | the record grows to 62 bytes |
| `lib/app/setreg.c` | `SYST:SETT` names for the new settings |
| `lib/app/app_scpi.c` | a `VOLTage:BEEP` command group |
| `test/test_app/test_app.c` | the host tests |
| `scenarios/features.sim` | a simulator step with a picture |
| `esp32/web/js/app.js` | the Link page's settings list |
| `docs/features.md` | how to use it |
| `docs/comparison.md` | against stock |
| `docs/backlog.md` | B64, marked done |
| `docs/scpi.md` | the new commands |

## Steps

### 1. State (`lib/app/app.h`)

- [x] The constants: `APP_BEEP_STEP_N`, `APP_BEEP_TH_MAX_DV`,
      `APP_BEEP_BLINK_MS`, and the two table declarations.
- [x] The fields in `app_t`: `beep_th_dv`, `beep_step`, `beep_armed`,
      `beep_any_polarity`, `beep_powerup`, and the setup screen's own
      state.

### 2. The tables and the defaults (`lib/app/app.c`)

- [x] `app_beep_step_dv[]` = { 1, 10, 100, 1000 } and
      `app_beep_step_text[]` = { "0.1 V", "1 V", "10 V", "100 V" }.
- [x] `prefs_defaults()`: threshold 0 (not set), increment 0.1 V,
      magnitude polarity, armed at power-up on, not armed.

### 3. The keys (`app_key()`)

- [x] F2 in DC volts: toggle, or open the setup screen when no threshold
      is stored.
- [x] F2 in the setup screen: SAVE — store the values, arm, close.
- [x] Up and down in the setup screen: the threshold, by the increment.
- [x] The physical Range key in the setup screen: switch the edit to the
      increment.
- [x] Leaving the setup screen when the function changes.

### 4. The setup screen (`app_build_view()`)

- [x] The two instruction lines under the reading.
- [x] The value being edited flashes, 500 ms on and off.
- [x] The BEEP button reads SET / OFF / ON / SAVE.
- [x] The flash timer, in `app_step()`, and the re-render it forces.

### 5. The alarm (`cont_beeper()`)

- [x] The DC volts case, on the same gate as continuity.
- [x] The filtered reading, with the increment as the hysteresis band.
- [x] The polarity rule, and the master BEEPER switch.

### 6. The Utility menu (`lib/app/menu.c`)

- [x] BEEP THRESHOLD, BEEP STEP, BEEP POLARITY, BEEP AT POWER UP.
- [x] Their values and their steps.

### 7. The settings record (`lib/app/settings.c`)

- [x] Bytes 56..61, appended; the length raised to 62.
- [x] Read back with validation; an old record still loads.

### 8. Remote control

- [x] `SYST:SETT` names for the four new settings (`setreg.c`).
- [x] `VOLTage:BEEP` commands (`app_scpi.c`).
- [x] The Link page's settings list (`esp32/web/js/app.js`).

### 9. Tests (`test/test_app/test_app.c`)

- [x] The button's four states.
- [x] The setup screen: the arrows, the Range key, SAVE.
- [x] The alarm: above, below, the polarity, the master switch.
- [x] Persistence across a reboot, and an old record.

### 10. Documents

- [ ] `docs/features.md`: the user guide.
- [ ] `docs/comparison.md`: against stock.
- [ ] `docs/backlog.md`: B64 marked done.
- [ ] `docs/scpi.md`: the new commands.
- [x] `docs/logs/`: the decisions, one file each.

### 11. The checks

- [ ] `make check` passes.
- [ ] The `xdm1241-ui` image is under 184,320 bytes.
- [x] The simulator step draws the setup screen.
- [ ] **On the meter**: the threshold sounds, the setup screen's arrows
      and flash work on the real panel, and the Utility rows edit the
      values. (Bench work; not yet done.)

## Superseded in part

The UI was reworked on 2026-12-22, after the owner had used it on the
meter: the feature is called **Buzz**, the button shows the threshold
instead of ON, the setup screen is replaced by a submenu that takes over
the whole right column, and list-valued rows get a value-selector modal.
See [the Buzz UI plan](2026-12-22-b64-buzz-ui.md) and the decisions
[0014](../../logs/0014-the-feature-is-called-buzz.md) to
[0018](../../logs/0018-the-sign-row-reads-sign-with-a-glyph.md). The alarm
itself — the threshold, the band, the polarity, the continuity tone — is
unchanged.
