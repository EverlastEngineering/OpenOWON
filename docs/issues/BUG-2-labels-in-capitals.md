# BUG-2 — Some labels are in capitals where the other themes want title case

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Some labels are in capitals where the other themes want title case

**Labels:** bug

---

**Meter:** XDM1241

**OpenOWON version:** 0.2.4-rc2 (the Buzz branch, 2026-12-22)

**What happened**

The **VIEW** button's value is drawn in capitals: **NUM**, **NUM+G** and
**NUM+H**. The other themes draw their labels in title case ("Range",
"Auto", "Off"), so these three stand out as shouting:

| Shown now | Should read |
| --- | --- |
| NUM | Num |
| NUM+G | Num+G |
| NUM+H | Num+H |

The stock theme is the one that uses lower case, so the capitals are
visible in every other theme.

**Does stock do the same?**

Stock shows the view modes in its own lower case, so no.

**Photos, captures, logs**

The app keeps its labels in capitals — the tests and the SCPI reply see
those — and the panel draws them in title case for the themes that want
it (`lib/ui/ui.c`, `title_case()`). The words that keep their capitals
are listed in `keep_caps[]`, and **NUM** is on that list, so it is
excepted from the title casing.

**Suggested fix**

Drop **NUM** from `keep_caps[]`. The title casing then gives "Num",
"Num+G" and "Num+H" — the run of letters before the "+" is title-cased
and the single letter after it is left alone. The **SERIAL NUM** menu
entry becomes "Serial Num", which is what it should be.
