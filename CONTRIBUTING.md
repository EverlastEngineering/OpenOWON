# Contributing to OpenOWON

Thanks for helping. Pull requests, bug reports, install reports and testing
of release candidates are all welcome.

## Ways to help

- **Test a release candidate.** RCs are published as
  [pre-releases](https://github.com/halucinatedhex/OpenOWON/releases).
  The Link and the installer never offer them, so you install one by hand.
  Each RC has a bench card, `docs/releases/next-rc-test.md`, with the steps
  worth checking. Report what you saw in the RC's thread in
  [Discussions](https://github.com/halucinatedhex/OpenOWON/discussions),
  in an issue, or on the
  [EEVblog thread](https://www.eevblog.com/forum/testgear/owon-xdm1041-the-unknown-multimeter/).
- **Ask a question or suggest a feature** in
  [Discussions](https://github.com/halucinatedhex/OpenOWON/discussions)
  (Q&A and Ideas). A question that turns out to be a bug becomes an issue.
- **Report a bug** with the bug report template: meter model, OpenOWON
  version, what you did and what you saw. A photo or a capture helps.
- **Report an install** with the install report template, working or not.
  These fill the compatibility table in `docs/install.md`.
- **Measure.** Many open questions need test gear the maintainer doesn't
  have: a signal generator, a calibrator, reference resistors. Issues
  labelled `help wanted` say what is needed.
- **Send a pull request.** Issues labelled `good first issue` are small
  and self-contained.

## Pull requests

1. Fork, branch from `main`, and keep each PR to one change.
2. `make setup` once, then `make check` before you push. It runs the host
   tests, the simulator's scenarios, all six target builds and the script
   tests, with no meter needed. CI runs the same on every PR.
3. Add a test for what you change: the host tests (`test/`) run the whole
   app against a bit-level model of the front end and the panel, so most
   behaviour can be tested without hardware.
4. Watch the image size. The meter image (`pio run -e xdm1241-ui`) must fit
   18 packs, 184,320 bytes; the linker fails past it. Say in the PR what
   your change adds.
5. Say in the PR what you checked **on a meter** and what only in the
   simulator. Both are fine; the difference matters.
6. Document user-visible changes in `docs/features.md` (and `README.md` if
   it changes what OpenOWON offers).

AI-assisted contributions are welcome, provided you have built, tested and
read what you send. This repo carries a `CLAUDE.md` for Claude Code.

## Rules that protect meters

These are not negotiable, in code or in PRs:

- **Nothing may erase or write flash at or above 0x0803D800.** That is
  where stock keeps its data log, preferences and the **factory
  calibration** (0x0803F800). Losing calibration is irreversible.
- **The serial updater never sends bootloader area 2** (calibration).
- **Never clear readout protection**: it erases the whole chip, OWON's
  bootloader included.
- Stock's hidden SCPI commands `DOWNLOAD`, `VERSION <arg>`, `INT:START`,
  `MODEL` and `PROduce` write flash or run the factory calibration: never
  send them, and never add code that does.
- Installing on someone's meter needs their explicit OK each time.

## What not to commit

- **OWON's code or documents**: chip dumps, the manual, datasheets. The
  only exceptions are the stock images catalogued in `firmware/README.md`.
- **A meter's serial number** (the third field of `*IDN?`) or anything
  else personal. Strip photo metadata (`exiftool -all=`).
- Generated files: `lib/ui/stock_fonts.h`, build output.

## Where to start reading

- `docs/developer-guide.md`: setup, the test loop, the architecture,
  adding a feature.
- `docs/app.md`: the application, the simulator and its scenarios.
- `docs/backlog.md`: planned work and what each item needs.
- `docs/measurement.md`, `docs/analog-frontend.md`: how each function
  turns front-end registers into a reading.

By contributing you agree that your work is licensed under the GPL-3.0,
as the rest of the project.
