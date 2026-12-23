# E12-fast-peak-detect — Feature: peak detect that catches a 15 ms spike

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: peak detect that catches a 15 ms spike

**Labels:** enhancement

---

**What it would do**

MIN and MAX that see the spikes: the true fastest positive and negative
peaks, taken from the raw conversion stream at 65 readings a second, not
from the reading that is displayed.

**Why**

From the XDM1241 feature list, after the Fluke 87V: "standard MIN/MAX
averages over slow integration cycles and misses brief spikes. Fluke's
Peak Min/Max captures fast transients."

**What the firmware already has**

- MIN, MAX and AVG, shown by the MATH key's STATS mode
  (`docs/features.md`).
- The raw conversion stream: the acquisition layer pushes **every** sample
  into the filter (`meas_filter_push()`, `lib/app/app.c`), so the raw
  values are there.

**What it would take**

- The MIN/MAX are computed from the **displayed** value today, so a spike
  shorter than a display update is invisible to them. A second pair of
  trackers over the raw stream would see it.
- The display: the peak pair on the second line, next to the statistics
  (or instead of them).
- A clear, on the same action as the statistics' clear.

**Open questions**

- Does it replace the statistics' MIN/MAX, or sit beside them as "peak
  MIN/MAX"?
- Which speeds: at VLO and ULO the conversions are slow by design, so the
  peak resolution is the display rate there.
- Does it apply to AC, where the reading is already an RMS over a window?

**Related**

- The statistics (MATH → STATS), the speed setting, and the graph's
  decimated trace.
