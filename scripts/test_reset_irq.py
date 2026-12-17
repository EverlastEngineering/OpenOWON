#!/usr/bin/env python3
"""Every app image masks interrupts at its first instruction (src/reset.S).

OWON's bootloader jumps to the app with interrupts on, VTOR on its own table
and its USART0 receive interrupt live; its handler writes into RAM that is
the app's by then. So the reset vector of each built image must point at a
`cpsid i` (0xB672), until hal_early_init() has moved VTOR. The framework's
own Reset_Handler starts with `movs r1, #0` and fails this."""
import struct
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP = 0x08002800
ENVS = ("xdm1241", "xdm1241-serial", "xdm1241-panel", "xdm1241-ui", "xdm1241-bench")
CPSID_I = 0xB672


def first_insn(img):
    sp, reset = struct.unpack_from("<II", img, 0)
    off = (reset & ~1) - APP
    return reset, struct.unpack_from("<H", img, off)[0]


BUILT = [e for e in ENVS if (ROOT / ".pio/build" / e / "firmware.bin").is_file()]


class ResetMasksInterrupts(unittest.TestCase):
    def test_the_check_tells_them_apart(self):
        img = bytearray(64)
        struct.pack_into("<II", img, 0, 0x2000C000, APP + 0x20 | 1)
        struct.pack_into("<H", img, 0x20, CPSID_I)
        self.assertEqual(first_insn(img)[1], CPSID_I)
        struct.pack_into("<H", img, 0x20, 0x2100)          # movs r1, #0: the framework's
        self.assertNotEqual(first_insn(img)[1], CPSID_I)

    @unittest.skipUnless(BUILT, "no app build (pio run)")
    def test_built_images(self):
        for env in BUILT:
            img = (ROOT / ".pio/build" / env / "firmware.bin").read_bytes()
            reset, insn = first_insn(img)
            self.assertEqual(insn, CPSID_I, "%s: reset vector %#x starts with %#06x, not cpsid i" % (env, reset, insn))


if __name__ == "__main__":
    unittest.main(verbosity=0)
