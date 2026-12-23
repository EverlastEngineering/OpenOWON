# Issue drafts

One draft per enhancement from [`docs/enhancements.md`](../enhancements.md),
reviewed in [`docs/enhancements-review.md`](../enhancements-review.md) and
planned in [`docs/superpowers/plans/`](../superpowers/plans/).

These are **drafts**: the agent cannot reach the tracker from its
environment (no `gh`, no API token, and the integrated browser is not
available to it), so the bodies are here, ready to paste.

The upstream tracker is <https://github.com/halucinatedhex/OpenOWON/issues>.
Its templates are for bug reports and install reports, but blank issues are
allowed (`.github/ISSUE_TEMPLATE/config.yml`), so a feature request is a
plain issue with the **enhancement** label.

| # | Enhancement | Draft | Plan |
| --- | --- | --- | --- |
| — | Voltage threshold buzz | **done** (B64) | — |
| E01 | Pitch that follows the reading | [E01](E01-geiger-pitch.md) | [plan](../superpowers/plans/2026-12-22-enh-01-geiger-pitch.md) |
| E02 | A chime when the reading settles | [E02](E02-settling-chime.md) | [plan](../superpowers/plans/2026-12-22-enh-02-settling-chime.md) |
| E03 | A different tone for a negative reading | [E03](E03-polarity-tones.md) | [plan](../superpowers/plans/2026-12-22-enh-03-polarity-tones.md) |
| E04 | Live-voltage alarm in ohms mode | [E04](E04-live-voltage-alarm.md) | [plan](../superpowers/plans/2026-12-22-enh-04-live-voltage-alarm.md) |
| E05 | The tripwire: log a rail the moment it dips | [E05](E05-tripwire.md) | [plan](../superpowers/plans/2026-12-22-enh-05-tripwire.md) |
| E06 | Auto-hold on contact, and re-arm | [E06](E06-auto-hold-on-contact.md) | [plan](../superpowers/plans/2026-12-22-enh-06-auto-hold-on-contact.md) |
| E07 | Component binning | [E07](E07-binning.md) | [plan](../superpowers/plans/2026-12-22-enh-07-binning.md) |
| E08 | Watts from a fixed V or a fixed R | [E08](E08-watts-constant.md) | [plan](../superpowers/plans/2026-12-22-enh-08-watts-constant.md) |
| E09 | A logic-level readout | [E09](E09-logic-level.md) | [plan](../superpowers/plans/2026-12-22-enh-09-logic-level.md) |
| E10 | The ghost-voltage warning | [E10](E10-ghost-voltage.md) | [plan](../superpowers/plans/2026-12-22-enh-10-ghost-voltage.md) |
| E11 | Lead null and wire length | [E11](E11-lead-null-wire-length.md) | [plan](../superpowers/plans/2026-12-22-enh-11-lead-null-wire-length.md) |
| E12 | Fast peak detect | [E12](E12-fast-peak-detect.md) | [plan](../superpowers/plans/2026-12-22-enh-12-fast-peak-detect.md) |
| E13 | A configurable digital filter | [E13](E13-filter.md) | [plan](../superpowers/plans/2026-12-22-enh-13-filter.md) |
| E14 | dBV, dBu and 4 Ω / 8 Ω | [E14](E14-dbv-and-references.md) | [plan](../superpowers/plans/2026-12-22-enh-14-dbv-and-references.md) |
| E15 | Custom scaling (m x + b) | [E15](E15-custom-scaling.md) | [plan](../superpowers/plans/2026-12-22-enh-15-custom-scaling.md) |

The **order** is the owner's: the review ends with a recommendation
(small and nearly free first, the two that need the bench early as
experiments), but nothing is built until it is picked.

## The two bugs

Found while the owner was using the Buzz build, and not part of it:

| # | Bug | Draft |
| --- | --- | --- |
| BUG-1 | Pressing V to leave the Utility menu switches DC volts to AC volts | [BUG-1](BUG-1-v-key-changes-the-function.md) |
| BUG-2 | Some labels are in capitals where the other themes want title case | [BUG-2](BUG-2-labels-in-capitals.md) |

They follow the upstream's bug template (meter, version, what happened,
stock?, extra).
