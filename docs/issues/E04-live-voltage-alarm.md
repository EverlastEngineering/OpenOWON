# E04-live-voltage-alarm — Feature: warn when the circuit is still live, in ohms mode

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: warn when the circuit is still live, in ohms mode

**Labels:** enhancement

---

**What it would do**

In resistance and continuity mode, warn immediately — with a distinct sound
— when a voltage is present on the probes, because measuring resistance on
a live circuit is how meters (and the things they are connected to) get
damaged.

**Why**

From the XDM1241 feature list: "saving yourself (and your meter) when you
forget a board is still plugged in before checking continuity".

**What the firmware already has**

- The ohms path reads the AFE's ADC through its constant-current source
  (`meas_ohm()`, `lib/measure/`), so the raw conversion is available in
  ohms mode; an external voltage across the probes adds to what the AFE
  sees.

**This one needs an experiment before it can be designed**

Whether a live voltage can be *told apart* from a resistance in that path
is not known. The question to answer on the bench:

1. In ohms mode, with a known voltage (1 V, 5 V, 12 V) across a high
   resistance (100 kΩ, 1 MΩ), how far does the reading move, and does the
   raw ADC value move with it?
2. Is the raw conversion readable at all while the continuity gate is on?
3. What does the reading do when the voltage is *negative*?

If the shift is measurable and separable, the alarm is possible in
firmware. If it is not, the honest answer is that this needs a hardware
change (a switched input, as a Fluke 117 does), and the issue would
close as "not possible in firmware".

**Open questions**

- What threshold? 1 V of equivalent voltage?
- Does it replace the reading, or sit beside it?
- Can it be told apart from the ohms reading at 200 Ω and above, where the
  constant current is small?

**Related**

- The read-out-protection and safety notes in `docs/`; the AFE's register
  map in `docs/analog-frontend.md`.
