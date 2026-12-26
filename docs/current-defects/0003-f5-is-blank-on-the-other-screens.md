when Buzz is selected as the f5 function, f5 is blank on every screen except VDC because we built it that way. We need to formulate a plan to allow it to be more agnostic so it will easily work on all screens. many have different units of measure and possibly need different scales. Ideally we'd keep a table of the steps range, the unit, and anything else we need to reuse the code across all the screen but reuse code, just looking up the specifics for each screen.

---

**The plan is written** and lives in
[0038a](../logs/0038a-the-buzz-alarm-on-every-screen.md) (2026-12-23; it
revises the first draft [0038](../logs/0038-the-buzz-alarm-on-every-screen.md)).
This file keeps only the owner's original words; the plan, its decisions and
its record layout are in 0038a, and the space numbers are in its §6b.

**Open:** the code is not touched until the plan is agreed. Two of the owner's
decisions are still deferred: the period screen's alarm direction, and how far
the change goes beyond the app code.

**Also open:** the F5 shortcut itself. The owner finds the single rotating
choice (Speed *or* Beeper *or* Theme *or* Buzz) unusable — with Buzz chosen,
Speed is two menus away — and wants a second softkey row instead
([0038a](../logs/0038a-the-buzz-alarm-on-every-screen.md) §6b for what that
costs in flash and in settings).
