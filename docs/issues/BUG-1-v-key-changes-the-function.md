# BUG-1 — Pressing V to leave the Utility menu switches DC volts to AC volts

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Pressing V to leave the Utility menu switches DC volts to AC volts

**Labels:** bug

---

**Meter:** XDM1241

**OpenOWON version:** 0.2.4-rc2 (the Buzz branch, 2026-12-22)

**What happened**

With DC volts selected, open the Utility menu (the UTILITY key) and press
the **V** key to go back to the measure screen. The meter comes back in
**AC volts**: the function has changed from DC to AC while the menu was
open, even though the V key was pressed to *leave* the menu, not to
change the function.

The same V key on the measure screen is a toggle between DC and AC volts,
which is fine when the meter is already measuring. But a key pressed to
leave the menu should not change the function behind the menu: the
sub-mode (DC versus AC volts) should stay as it was, or the current state
should be shown before anything changes.

The behaviour is already the expected one if the Utility key is pressed a
second time instead: the menu closes and the function stays DC volts.

**Does stock do the same?**

Not checked against stock — stock's Utility menu does not have this
sub-mode to switch.

**Photos, captures, logs**

The key handling is in `lib/app/menu.c` (`menu_key`): a key the menu does
not use closes the menu and then does its job, and the V key's job on
the measure screen is the DC ↔ AC toggle (`lib/app/app.c`, `app_key`).

**Suggested fix**

While the menu is open, the function keys (V, I, OHM, CAP, FREQ, TEMP)
should close the menu and select that function *without* toggling the
sub-mode, so the meter comes back in the mode it was in.
