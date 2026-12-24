#!/usr/bin/env python3
"""scripts/hot-o2.py really builds the UI image's drawing code at -O2.

The script is PlatformIO build middleware: if a PlatformIO update changed how
it is applied, lib/ui/ui.c and lib/display/lcd.c would quietly go to -Os like
the rest of the image (the trend screen 81 % slower) and the image would
still build. GCC records each object's own command line in its debug info
(DW_AT_producer, "GNU C17 9.2.1 ... -O2 ...") and, at -g3, the -D macros, so
this reads the objects of the last `pio run -e xdm1241-ui` (`make check`
builds it before running this) and checks:

- ui.o and lcd.o: the last -O flag is -O2;
- app.o: -Os (the rest of the image), and APP_HOT_O2 defined (APP_HOT on).

Skips when there is no xdm1241-ui build.
"""
import re
import sys
import unittest
from pathlib import Path

BUILD = Path(__file__).resolve().parent.parent / ".pio/build/xdm1241-ui"
PRODUCER = re.compile(rb"GNU C\d+ [^\0]*")


def obj(rel):
    """The one object for lib/<rel> (PlatformIO puts each library in a lib<hash>/ dir)."""
    found = sorted(BUILD.glob(f"lib*/{rel}"))
    if len(found) != 1:
        raise AssertionError(f"expected one {rel} under {BUILD}, found {[str(f) for f in found]}")
    return found[0].read_bytes()


def opt_level(data):
    """The optimisation level the compiler ran with: the last -O flag of the object's producer."""
    m = PRODUCER.search(data)
    if not m:
        raise AssertionError("no DW_AT_producer string (built without -g?)")
    flags = re.findall(rb" (-O[0-9sgz]?)(?= |$)", m.group(0))
    if not flags:
        raise AssertionError(f"no -O flag in {m.group(0)!r}")
    return flags[-1].decode()


class TestHotO2(unittest.TestCase):
    def test_drawing_files_at_O2(self):
        for rel in ("ui/ui.o", "display/lcd.o"):
            self.assertEqual(opt_level(obj(rel)), "-O2", rel)

    def test_rest_at_Os_with_app_hot(self):
        app = obj("app/app.o")
        self.assertEqual(opt_level(app), "-Os")
        self.assertTrue(b"APP_HOT_O2 1\0" in app, "app.c built without APP_HOT_O2")

    def test_producer_parse(self):
        self.assertEqual(opt_level(b"\0GNU C17 9.2.1 -mthumb -g3 -Os -O2 -flto\0"), "-O2")
        self.assertEqual(opt_level(b"\0GNU C17 9.2.1 -g3 -O2 -Os\0"), "-Os")


if __name__ == "__main__":
    if not (BUILD / "firmware.elf").exists():
        print("test_hot_o2: skipped (no xdm1241-ui build: pio run -e xdm1241-ui)")
        sys.exit(0)
    unittest.main()
