# OpenOWON — replacement firmware for the OWON XDM1241 and XDM1041

Open-source replacement firmware for the OWON XDM1241 bench multimeter
(and the XDM1041, which shares its digital board), written from scratch
after reverse-engineering stock. Contributions are welcome: see
`CONTRIBUTING.md`. This file is for anyone working on the code with Claude
Code; the maintainer's own workflow lives in an uncommitted
`CLAUDE.local.md`.

**Goal: a full firmware replacement with functional equivalence to stock.**
Not a patch on OWON's binary. The plan is `docs/replacement-plan.md`; read it
before starting new work.

OpenOWON runs on real meters (the `xdm1241-ui` build), installed over
serial through OWON's own bootloader, which stays in place. **Stock is
restorable**: `serial-update.py --restore` puts stock V4.9.1 back (in
`firmware/`), calibration untouched. Most production chips are
readout-protected, so SWD can identify them and nothing more
(`docs/readout-protection.md`). Work offline first: host tests and the
simulator cover nearly everything, and bench time is scarce.

---

## Read these first

| Doc | What it holds |
| --- | --- |
| `README.md` | **the product page**: what the firmware is, advantages over stock, status |
| `docs/features.md` | **user guide**: keys, screens, menus, recording |
| `docs/comparison.md` | OpenOWON vs stock, feature by feature (the table that used to be in README.md) |
| `docs/install.md` | **installing**: the installer app first, the command line for developers |
| `docs/developer-guide.md` | **developer guide**: setup, test loop, architecture, adding a feature |
| `docs/README.md` | index of every doc: using / developing / reference |
| `docs/test-plan.md` | **bench validation plan**: tests per function, limits, order of play |
| `docs/bench.md` | **the J-Link runbook: day 1 (read-only), first flash, day 2 captures** |
| `docs/replacement-plan.md` | **the plan** — architecture, subsystem status, milestones, risks, acceptance criteria |
| `docs/firmware-analysis.md` | the stock image: load address, vector table, SCPI pipeline, `.data` decompression, fonts |
| `docs/display.md` | panel driver — 8-bit parallel bus, pin map, command table |
| `docs/analog-frontend.md` | HY3131 AFE — registers, bus, pin map, board components |
| `docs/measurement.md` | **every function: registers → displayed value**, filter, REL, dB, temperature |
| `docs/data-tables.md` | SCPI dispatch, range, unit and menu tables recovered from `.data` |
| `docs/settings-storage.md` | the three flash records (log / preferences / factory), and the write path |
| `docs/calibration.md` | **calibration tables, encoding, and the DCV formula** |
| `docs/settings-dump.md` | **pull the factory + calibration record over serial, no probe needed** |
| `docs/feasibility.md` | what is and is not achievable, honestly |
| `docs/resources.md` | Project Phoenix, Digilent's HY3131 driver, other approaches |
| `docs/ui-development.md` | the host UI harness and how to design screens offline |
| `docs/app.md` | **the application, the host simulator, scenarios, memory budget** |
| `docs/scpi.md` | **remote control: commands, stock reply formats, the CONT/DIOD fix** |
| `docs/boot.md` | **flash map, clock, VTOR, pin gating, the two target builds** |
| `docs/modifying.md` | the code-cave/extension path (not the chosen route; tooling in `attic/extension/`) |
| `docs/backlog.md` | **the prioritised backlog**, hardware mods included |
| `docs/community-research.md` | **what other owners found**: versions, bootloader protocol, hidden menus, prior art |
| `docs/firmware-versions.md` | **stock V2.1.2 / V4.7.0 / V4.9.1 compared**: pin maps, ADC, bootloader handshake, V4.9.1 as a way back. Catalog of images: `firmware/README.md` |
| `docs/wishlist.md` | feasibility reasoning behind the backlog |
| `docs/readout-protection.md` | **our meter is protected**: what that blocks, what is recoverable, why serial |
| `docs/hardware.md` | board-level notes |
| `docs/bootloader.md` | **OWON's bootloader, read off the meter**: panel init, what an update erases |
| `docs/link.md` | **OpenOWON Link**: the ESP32-C3 front end (B42): state, bench steps, safety, where each part is tested |

---

## The one hard rule

**Never write to a meter before its calibration is safe.** The top 10 KB of
flash holds three records: the data log (0x0803D800), user preferences
(0x0803F000) and the **factory record with calibration (0x0803F800)**.
Overwriting calibration is irreversible and costs the meter its accuracy.
**Nothing may erase pages at or above 0x0803D800.**

`scripts/flash.sh` enforces both on the SWD path: it requires a verified
backup, and it refuses any image that would reach 0x0803D800 (even with
the override flag). A `PreToolUse` hook in `.claude/settings.json` blocks
raw flashing commands that try to go around it. The linker script
(`linker/app.ld`) fails any build that outgrows the app region.

Reading the chip is always safe. Writing is never reversible. Treat that seam
as the boundary for asking permission.

**On a protected meter no SWD backup can exist.** The serial path's
equivalent, before a first install: the factory record dumped over serial
(`scripts/serial-dump.py`) **and** OWON's update file for the stock app in
hand (V4.9.1 is in `firmware/`). The serial updater never sends area 2
(calibration), and no change may make it. **Never clear readout
protection**: it erases the whole chip, bootloader included. **An install
on someone's meter needs that person's explicit OK each time.**

---

## Hardware

| Item | Value |
| --- | --- |
| Digital board | `XDM1041_dig_v1.7` — shared with the XDM1041, so its prior art applies |
| MCU | **GD32F303CCT6A** — Cortex-M4, 256 KB flash, 48 KB SRAM, LQFP48 |
| Clock | HSE × 6, flash latency 2, PPRE1 /2 → 72 MHz if HSE is 12 MHz; falls back to HSI if no crystal. **Confirm the crystal is fitted.** |
| Debug | 5-pin header CO5: `RST · 3V · PA14 · PA13 · GND` (wired to GD32 pins 7/–/37/34/35; 3V reads 2.8 V). SWD only. **Stock V4.3.0 switches SWD off when running and is readout-protected**: connect under a manual reset, identify only (`docs/bench.md`) |
| Panel | 3.7" 480×320, **8-bit parallel 8080 bus, not SPI**. D0–D7 = PA0–PA7, RESET = PB1, D/C = PB2, WR = PB10. Standard MIPI DCS controller |
| AFE | **HYCON HY3131** on an isolated 4-wire SPI, bit-banged: CS = PB12, CK = PB13, DO = PB14, DI = PB15 |
| Isolation | NSI8141 (4-ch) + ELD207 dual opto; FN1-05S05 isolated DC-DC |
| Keypad | **mapped on our meter**: groups PB5–PB9 and PA14/PA15/PB3/PB4/PC13 take turns driving; 19 keys (`docs/hardware.md`, `lib/keypad`) |
| U6 | **ATtiny202**, beside the power circuit with power-button routing — almost certainly soft power control via `PWR_EN` |
| Probe | The maintainer's: ST-Link V2 clone via OpenOCD: **SWDIO/SWCLK labels swapped, RST pin dead**. A J-Link is available but changes nothing on a protected chip |

The analysed image is **v2.1.2, said to be built for the v2.x STM32F103 board**
(owners and OWON say so; its 43-entry IRQ table is **not** evidence, since the
GD32-era 4.x images have the same one). The maintainer's board is v3.x with the
GD32F303. Logic, strings and grammar transfer; **addresses will not** —
re-derive them against a v3.x dump. **Stock V4.7.0 and V4.9.1 images are now
in `firmware/`**: same pin map as v2.1.2 plus PB0 (ADC) and PA12, with
symbols ported (`docs/firmware-versions.md`).

---

## Insights that are expensive to rediscover

- **`.data` is LZ-compressed.** armcc stores initialised data compressed; the
  scatter table at 0x0801EDEC names ARM's `__decompress1`. Display opcodes,
  font pointers, SCPI tables and the menu tree are **not in the raw image in
  plain form** — several searches failed for this reason alone. Run
  `scripts/unpack-data.py` first, then `scripts/dump-tables.py`.
- **The display is parallel, not SPI.** Every SPI-shaped search failed before
  this was found. There are no SPI peripheral references anywhere.
- **The panel init is in the bootloader** (`docs/bootloader.md`), not the app image, and **PB1 is the panel CS, not RESET.**
- **There is no panel init sequence in this image.** The whole command
  vocabulary is DISPOFF/DISPON + CASET/RASET/RAMWR. The bootloader
  (0x08000000–0x080027FF, absent from the released file) must do the init.
- **The image loads at 0x08002800**, not 0x08000000.
- **Stock uses one's complement** for negative ADC readings, not two's. One
  LSB different from the datasheet — see `docs/measurement.md`.
- **Calibration is at 0x0803F800, not 0x0803D800.** The 6004-byte record at
  0x0803D800 is the 1000-point data log; earlier notes mislabelled it by size.
  Calibration is `int32 coef[11][10]` at +0x1F8 and `zero[11][10]` at +0x3B0,
  both ×10⁶ (`docs/calibration.md`).
- **Literal scans must follow `ldr` instructions.** Scanning the image for
  RAM-looking words matches instruction pairs (`movs r1,#1; movs r0,#0x20` =
  `0x20002101`). Only count words that a PC-relative load actually reads.
- **`stock_ad1_read_scale` is not the main reading path.** It is the
  large-capacitance (5 mF / 50 mF) charge-slope reader; DCV goes through
  `stock_meas_dcv`.
- **HY3131 register indices are not addresses.** Index 3 is RMS (0x09),
  10 is INTF (0x1E). Table in `docs/analog-frontend.md`.
- **Ghidra output is a reading aid, not source.** Recompiling it is not a
  route to a replacement; see `docs/feasibility.md`.

---

## Tools

### Hardware workflow (also exposed as `/probe`, `/backup`, … slash commands)

| Task | Command | Writes to chip? |
| --- | --- | --- |
| Identify probe + target, backup status (one hot attach) | `./scripts/probe-info.sh` | No |
| **Connect under manual reset**: identity, protection; `--backup` if unprotected | `! ./scripts/connect-reset.sh [--backup]` | No |
| Back up stock firmware, two-pass verified | `./scripts/backup.sh` | No |
| Back up the storage region (log, prefs, calibration) | `./scripts/backup-calib.sh` | No |
| **All of day 1** (probe, backups, serial dump, port symbols) | `./scripts/bench-day1.sh [serial]` | No |
| Factory record over serial (stock meter) | `./scripts/serial-dump.py <port>` | No |
| **Install over serial** through OWON's bootloader (area 5 only; `--stock` with OWON's file, `--no-way-back` for a first install without it, `--stock-gone --reset` for updates) | `! ./scripts/serial-update.py <port> <img> --stock-gone` (add `--confirm INSTALL` without a TTY; `--reset` reboots our running firmware into the bootloader, no button) | **YES** |
| **Installer app** (issue #3): the same install, back up and restore stock behind buttons; built for Windows, macOS and Linux per release by `.github/workflows/installer.yml`, with no OWON image inside (the user chooses stock); **Live view**: the Link page over USB in the browser (needs link mode, OpenOWON 0.2.0); **Flash Link**: the bundled Link image onto an ESP32-C3 (Espressif ports only) | `scripts/openowon-installer.py` (`--smoke`: start, serve the live view once, report the Link image and esptool, close) | **YES** (its Install/Restore) |
| **Link release images** (ESP32-C3: full image for a first flash, update image for the page) | `make link-release` → `build/link/` | No |
| **Release manifest** (issue #39): `openowon-release.json` from a release's downloaded assets, attached last; how the installer and Link find updates. Version rules + reader: `scripts/openowon_release.py` (`docs/developer-guide.md` "Releasing") | `scripts/release-manifest.py <dir> --version <v>` | No |
| Flash an ESP32-C3 on the bench (Espressif ports only) | `scripts/link-flash.sh <port>` | the C3 only |
| Read the bootloader from our `xdm1241-serial` build | `./scripts/read-boot.py <port>` | No |
| Install the one-pack **flash dumper** (no way back to stock: OWON won't supply V4.x) | `! ./scripts/serial-update.py <port> .pio/build/xdm1241-dumper/firmware.bin --dumper` | **YES** |
| Read all 256 KB from the dumper; report survivors + calibration check | `./scripts/read-boot.py <port> --all` | No |
| **Guided validation against reference parts** (`docs/test-plan.md`) | `./scripts/bench-check.py <port> <check>` (`--list`) | No |
| **AC volts frequency response**: tones from the computer's audio out, the 5 V range against 50 V, 100 Hz-15 kHz (#11) | `./scripts/ac-sweep.py <link-host or port>` (`--compare before.csv`) | No |
| Capture RTT console | `./scripts/rtt-capture.sh [s] [out]` | No |
| Capture HY3131 writes per range | `./scripts/capture-afe.py --dump ... --port ...` | No |
| First-flash smoke test (needs you at a terminal) | `! ./scripts/hil-smoke.sh` | **YES** |
| Are our log/settings pages free on this board? | `./scripts/check-regions.py <dump>` | No |
| Verify chip against a `.bin` | `./scripts/verify.sh [img]` | No |
| GDB server | `./scripts/debug.sh` | No |
| **Program the chip** (app slot 0x08002800) | `./scripts/flash.sh [img]` | **YES** |
| **Put stock back** from a backup | `./scripts/restore.sh` | **YES** |

Env vars: `PROBE`, `SWD_SPEED`, `JLINK_DEVICE`, `GDB_PORT`.

### Offline analysis

| Tool | Purpose |
| --- | --- |
| `./ghidra/run.sh` | headless Ghidra: import at 0x08002800, apply symbols, deepen, decompile |
| `./ghidra/find.sh fn <name>` | print one decompiled function |
| `scripts/fw-triage.py` | vector table, base detection, strings |
| `scripts/fw-annot.py` | disassembly with literals resolved to values and strings |
| `scripts/unpack-data.py` | **decompress `.data`** — do this before looking for any table |
| `scripts/dump-tables.py` | walk `.data` for string-pointer tables |
| `scripts/pinmap.py` | GPIO pin map from every `GPIO_Init` call |
| `scripts/fw-callargs.py` | **constant arguments of every call to a function, straight from the image** (no Ghidra): `gpio --summary` pin map, `lcd` command stream, `call <fn> [n]`. Needs `pip install capstone`. Resolves the stack-built structs `pinmap.py` misses |
| `scripts/extract-fonts.py` | locate and emit stock fonts |
| `scripts/emu-afe-table.py` | **run v2.1.2 in an emulator**: the HY3131 + relay writes for every function/range (needs `pip install unicorn`) |
| `scripts/port-symbols.py` | map v2.1.2 symbols onto another build (tested on a synthetic v3) |
| `symbols/*.sym` | recovered addresses (`attic/extension/gen-symbols.py` turns them into a linker script) |

Ghidra needs JDK 21+; `run.sh` pins `JAVA_HOME` to Homebrew's `openjdk@25`
because the system JDK 17 makes `analyzeHeadless` prompt and fail with no TTY.

### Build and test

```sh
make            # list targets
make check      # everything without hardware: test + sim + portable + both target builds
make test       # host unit tests, incl. end-to-end, power-cut, SCPI, menu, recording, ranging (122)
make sim        # run the whole meter on the Mac: scenarios/*.sim -> build/sim-*.png
make screens    # refresh the README's pictures (docs/screens/) from the simulator
make portable   # compile on-meter layers for Cortex-M4, -Werror
make ui         # render every UI screen × theme to build/*.png
make triage     # analyse the stock image
```

---

## Layout

```
lib/app/         the application: pipeline, ranging, keys,   [host-tested,
                 view, banded rendering; platform_t is the   end to end]
                 only way out
lib/store/       power-safe settings records, two flash pages  [host-tested,
                 at 0x0803B800                               power-cut fuzzed]
lib/console/     DIAG:BOOT? flash read-out format            [host-tested]
lib/keypad/      scan code -> key, debounce (map from our meter) [host-tested]
lib/datalog/     recording: 10,668 readings at 0x08030000    [host-tested,
                                                             power-cut fuzzed]
lib/scpi/        SCPI parser: short/long forms, queries, errors  [host-tested]
lib/sim/         HOST ONLY: bit-level HY3131, panel decoder, NOR flash, board
lib/ui/          framebuffer, themes, stock fonts, screens   [host-tested]
lib/display/     panel driver, 8-bit parallel                [host-tested]
lib/afe/         HY3131 driver                               [host-tested]
lib/measure/     every function's arithmetic, temperature,   [host-tested]
                 filter, dB, calibration record (meas.h, meas_temp.h)
lib/hal/         TARGET ONLY: GD32 registers, RTT console, platform_t;
                 pins gated by hal_pins.h (docs/boot.md)
src/             entry point: pin-free unless built as xdm1241-bench
linker/app.ld    app at 0x08002800, behind OWON's bootloader
test/            Unity tests, `pio test -e native`
scripts/         hardware workflow + offline analysis
ghidra/          scripted headless analysis (out/ is gitignored, regenerable)
symbols/         recovered addresses
firmware/        stock images (V2.1.2, V4.7.0, V4.9.1) + catalog + watch-state.md
docs/            all findings
docs/photos/     board photographs (metadata stripped)
hardware/        the Link's 3D-printed holder (STL; CAD source on Onshape)
docs/manual/     user manual: not committed (README says where to get it)
backups/         local chip dumps: never committed (OWON's code, a meter's serial number)
tools/           host UI renderer (`make ui`), meter simulator (`make sim`)
scenarios/       simulator scripts; each `expect` is a check
attic/extension/ code-cave patch path — not the chosen route, still builds
esp32/           OpenOWON Link (B42, docs/link.md): the ESP32-C3 inside the meter.
                 lib/ portable, host-tested (test/test_link_*); src/ ESP-IDF glue
                 (make link-fw, needs ~6 GB for ESP-IDF); web/ the page (no build
                 step; scripts/test-web.sh). scripts/link-bridge.py serves the page
                 from this Mac against the meter, build/meter-pipe or --sim
```

---

## Conventions

- **Docs move toward presenting the firmware.** At each milestone (serial
  update, J-Link bring-up, hardware testing...), update `README.md`
  (status, features, comparison with stock) and `docs/features.md` in the
  same change. Keep reverse-engineering detail in the reference docs, not
  the README. Every new feature is documented for users in `features.md`.
  Developer process lives in `docs/developer-guide.md`. Say plainly what is
  proven on the meter and what only in the simulator.

- **The app only reaches hardware through `platform_t`** (`lib/app/platform.h`).
  Anything new the app needs from the board is a new field there.
- **Never hold a full frame.** 480×320 is 300 KB; the chip has 48 KB. Draw
  through `fb_t` and let `app_render` band it.
- **Six target builds.** `xdm1241-dumper` (`src/dumper/`) is a standalone
  one-pack flash reader, not the app. `xdm1241` drives no pins (safe first flash);
  `xdm1241-serial` adds only the serial port (log console, `DIAG:BOOT?`:
  the first image for a protected meter); `xdm1241-panel` adds the panel (confirmed on the meter) and a test pattern; `xdm1241-ui` runs the whole app on the real panel, keys and beeper: **DC V, 2-wire ohms, continuity and diode on the real HY3131**, plus AC volts (R26 0x80; the 5 V range rolls off above ~100 Hz), frequency, capacitance on all seven ranges (50 nF-500 µF on the counters: R24 fix and full counter gate; 5 mF and 50 mF by charge slope; factory arithmetic), DC current on both jacks, AC current on both jacks (all six ranges since 2026-11-17; a voltage above ~2.15 V on the V jack adds to current readings: power mode subtracts it on the A jack, `platform_t.vi_leak`, B59), and temperature (type K; PT100/PT1000 on the confirmed ohms rows) (`lib/hal/afe_table.h`, confirmed rows only), every other function on lib/sim's model; `xdm1241-bench` drives the v2 pin map. Confirm a subsystem on the v3 board,
  then set its flag in `lib/hal/hal_pins.h`.
- **Nothing above `lib/hal/` touches a register.** Every layer takes an injected
  io struct so it runs against mocks on the host and hardware unchanged.
  This is what makes the offline track possible — preserve it.
- **Do not emit unverified data.** `extract-fonts.py` deliberately refuses to
  write fonts whose bases have not been confirmed by rendering. Follow that
  pattern: a wrong table is worse than a missing one.
- **Validate recovered data against something independent**, not by
  inspection. The `.data` decompressor was checked against a font base
  established separately by rendering glyphs; that caught a real error.
- Record negative results. Several dead ends are written up precisely so they
  are not retried.
- Do not add pin assignments on guesswork. Confirm, then record.
- `pio run -t upload` bypasses the backup guard. Use `scripts/flash.sh`.

---

## Where things stand

**Every stock function runs on the meter's real front end, on its own
factory calibration**, each checked against reference parts on the
maintainer's XDM1241: DC/AC volts, DC/AC current on both jacks, ohms,
continuity, diode, capacitance 50 nF to 50 mF, frequency, temperature (K;
PT100 and PT1000). Plus everything stock never had (`README.md`,
`docs/features.md`). Per-test results and dates: `docs/test-plan.md`
"Where things stand"; the front-end rows: `docs/afe-table.md`. Release
history: `docs/releases/`; the current RC and its bench card:
`docs/releases/next-rc-test.md`.

Open, roughly in priority order (`docs/backlog.md` has the rest, and the
GitHub issues labelled `help wanted`):

1. **AC on the 5 V range reads low as the frequency rises** (forum #368:
   about -10% at 4 kHz where stock is flat). Cause: stock writes a
   per-meter trim from the factory record into the HY3131's AC bandwidth
   capacitor array (R30 `ACC`); ours used the emulator's blank value. The
   app now writes the trim (#11); confirm with `scripts/ac-sweep.py`,
   then drop the 500 Hz warning (`APP_AC_BAND_5V_HZ`).
2. **Power:** charging with the Link fitted (B63), and the 0.5-1 mA
   off-state drain (B46, B49; plan `docs/power-controller.md`).
3. Known gaps, documented: frequency untested at 10 Hz, 100 kHz, 1 MHz;
   ohms has a spot check only; a voltage above ~2.15 V on the V jack leaks
   into current readings (B59; power mode corrects it).
4. Every update erases 0x08002800-0x0803CFFF, so it wipes OpenOWON's log
   and settings (B8, documented in `features.md`).
5. Image space: 18 packs, 184,320 bytes; check `pio run -e xdm1241-ui`'s
   size before adding features (issue #6 measured ways to free more).

Undocumented SCPI service commands exist: `DOWNLOAD`, `JPG`, `BMP`, `TXT`,
`WTXT`, `HYREG`, `PROduce`, `KEYRANDOM`, `VERSION`, `MODEL`. **`DOWNLOAD` is
NOT safe**: it writes a marker to the preferences flash page and resets
(stock's firmware-update entry), and `VERSION <arg>` rewrites the factory
(calibration) page. **`INT:START` runs the factory auto-calibration and has
wiped a user's DC calibration; `start` sent at power-on enters the
bootloader, whose area 2 rewrites calibration.** Never enter the hidden
UTILITY-MATH/DUAL-UP-RANGE-DOWN menus (`community-research.md`). The read-only dump is `INT:TXT`. Only ever use
`scripts/serial-dump.py`, which refuses the writing commands
(`docs/settings-dump.md`). Read a handler before firing anything else.

---

## Working on a meter

- **Installs need the meter owner's explicit OK each time.** With the meter
  running OpenOWON:
  `./scripts/serial-update.py <port> .pio/build/xdm1241-ui/firmware.bin --stock-gone --reset`
  (`--confirm INSTALL` without a TTY; check `*IDN?` on the port first).
  From stock, switch the meter **off** before the installer starts.
- **Change relays (functions, ranges) only with the circuit unpowered**
  when there are leads on a live source.
- **Bench time is scarce.** Do everything that doesn't need the meter
  offline first, then arrive with a short ordered card: each step's setup,
  time and the decision it settles. Honest ~1% accuracy beats polishing
  past what the references can resolve. Simulated readings shown as real
  are worse than imperfect real ones.
- Scripts talking to the panel build must ignore its once-a-second
  heartbeat (a "wait for quiet" never ends).
- Never print, commit or post a meter's serial number (the third field of
  `*IDN?`) or chip dumps: they identify one person's meter, and the dumps
  hold OWON's code.

## Contributing and releases

- **Work on a branch, open a PR against `main`.** CI runs `make check` on
  every PR (`.github/workflows/check.yml`); run it locally first. Say in
  the PR what was checked on a meter and what only in the simulator.
- **Release candidates** are GitHub pre-releases (`v0.2.4-rc2`) that
  testers choose; the Link and the installer only offer full releases
  (`releases/latest` skips pre-releases). Each RC has a bench card in
  `docs/releases/next-rc-test.md`. The release procedure is
  `docs/developer-guide.md` "Releasing".
- **No personal information** in commits, photos (`exiftool -all=`;
  phone photos carry GPS) or captures.
- **Never commit** `firmware/*.bin` not catalogued in `firmware/README.md`
  (each stock image gets a row and a `!firmware/<name>` line in
  `.gitignore`), `backups/`, `docs/manual/`, `docs/datasheets/`,
  `lib/ui/stock_fonts.h` (generated), `footage/`, `screenlog.0`,
  `__pycache__`. OWON/HYCON material is the rule; openly licensed
  material (the Liberation-derived label font) is committed with its
  licence.

## New machine

1. Clone the repo.
2. `make setup` (checks the committed v2.1.2 image's hash, generates
   `lib/ui/stock_fonts.h`, which the simulator and the reel need).
3. Tools: PlatformIO (`pio`; `make portable` fetches the ARM toolchain),
   `pip install pillow numpy pyserial` (`capstone`, `unicorn` for the
   analysis scripts), `brew install ffmpeg` for the reel, Ghidra +
   `openjdk@25` only for reverse engineering.
4. `make check` should pass with no hardware attached.
