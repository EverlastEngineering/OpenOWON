# E05-tripwire — Feature: a tripwire that logs a rail the moment it dips

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: a tripwire that logs a rail the moment it dips

**Labels:** enhancement

---

**What it would do**

Watch a steady rail (3.3 V, 5 V, 12 V) and, the millisecond it dips below
or spikes above the limit, start a recording and sound an alarm. The
recording then holds the event, instead of a list of thousands of
identical rows.

**Why**

From the XDM1241 feature list: "catching intermittent power dips or
brownouts without sifting through thousands of identical logged rows".

**What the firmware already has**

- The alarm: the Buzz threshold alarm (B64) watches the DC volts reading
  at the display rate and sounds a sustained tone while the reading is at
  or above the threshold, with a hysteresis band so it does not chatter.
- The recording: `lib/datalog/`, 10,668 readings, started by the RECORD
  key, and the graph and the statistics beside it.

**What it would take**

- An **action on a breach**: start the recording, or hold the worst
  excursion on screen, when the reading leaves the band.
- A window mode, so the tripwire watches a *band* (3.2 V to 3.4 V) rather
  than a single limit — the alarm's existing band is most of this.
- The recording's start would have to be automatic, and the file named so
  that the event is findable.

**Open questions**

- Does the tripwire replace the alarm, or sit beside it?
- Does it hold the worst excursion, or the reading at the moment of the
  breach?
- At 65 readings a second, how long is a "glitch" — one sample, or a
  window of samples?

**Related**

- The Buzz threshold alarm (B64): the threshold, the band, the sign rule.
