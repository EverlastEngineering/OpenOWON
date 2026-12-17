#!/usr/bin/env python3
"""Each built app image, started in a Cortex-M emulator the way OWON's
bootloader hands over: interrupts enabled (PRIMASK 0), VTOR on the
bootloader's table (0x08000000), USART0 on with its receive interrupt
(CTL0 RBNEIE, NVIC IRQ 37) and a byte waiting in it. From the reset vector
until hal_early_init() returns, no USART0 interrupt may be taken: before
VTOR moves it would run the bootloader's handler on our RAM, after it the
byte (garbled by the clock change) would reach our handler, or in a build
without the serial port the default handler, which never returns.

Needs the `unicorn` package (pip install unicorn) and the ARM toolchain's
nm (pio installs it); skips without them or without a build."""
import struct
import subprocess
import sys
import unittest
from pathlib import Path

try:
    from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, \
        UC_HOOK_BLOCK, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
    from unicorn import arm_const as A
except ImportError:
    print("test_boot_irq_emu: skipped (pip install unicorn to run it)")
    sys.exit(0)

ROOT = Path(__file__).resolve().parent.parent
APP = 0x08002800
ENVS = ("xdm1241", "xdm1241-serial", "xdm1241-panel", "xdm1241-ui", "xdm1241-bench")
NM = Path.home() / ".platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm"
BUILT = [e for e in ENVS if (ROOT / ".pio/build" / e / "firmware.bin").is_file()]
if not BUILT or not NM.is_file():
    print("test_boot_irq_emu: skipped (no app build, or no ARM nm)")
    sys.exit(0)

USART0, USART0_IRQ = 0x40013800, 37
BL_USART_VECTOR = 0x0800110D                 # the bootloader's own receive handler
ISER1, ICER1, ISPR1, ICPR1 = 0xE000E104, 0xE000E184, 0xE000E204, 0xE000E284
BIT = 1 << (USART0_IRQ - 32)


def symbols(elf):
    out = subprocess.run([str(NM), str(elf)], capture_output=True, text=True).stdout
    return {f[2]: int(f[0], 16) for f in (l.split() for l in out.splitlines()) if len(f) == 3}


def boot(img, hal_early_init, budget=20_000_000):
    """Run from reset until hal_early_init() returns. Returns the USART0
    interrupts that would have been taken: (vector, VTOR) each."""
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    for base, size in ((0x08000000, 0x40000), (0x20000000, 0x10000), (0x40000000, 0x100000),
                       (0xE0000000, 0x100000), (0x22000000, 0x2000000), (0x42000000, 0x2000000)):
        uc.mem_map(base, size)
    table = bytearray(b"\xff" * 0x200)                     # the bootloader's vector table
    struct.pack_into("<I", table, 4 * (16 + USART0_IRQ), BL_USART_VECTOR)
    uc.mem_write(0x08000000, bytes(table))
    uc.mem_write(APP, img)
    uc.mem_write(0xE000ED08, struct.pack("<I", 0x08000000))
    uc.mem_write(ISER1, struct.pack("<I", BIT))
    uc.mem_write(USART0 + 0x0C, struct.pack("<I", (1 << 13) | (1 << 5) | (1 << 3) | (1 << 2)))
    entry = struct.unpack_from("<I", img, 4)[0] & ~1
    st = {"rbne": True, "pending": False, "ret": None, "taken": []}

    def rd(uc_, access, addr, size, value, _):
        a4 = addr & ~3
        v = int.from_bytes(uc_.mem_read(a4, 4), "little")
        if a4 == 0x40021000: v |= (1 << 1) | (1 << 17) | (1 << 25)     # IRC8M, HXTAL, PLL stable
        elif a4 == 0x40021004: v = (v & ~0xC) | ((v & 3) << 2)        # SCSS follows SCS
        elif a4 == USART0: v = 0xC0 | (0x20 if st["rbne"] else 0)
        elif a4 == USART0 + 4: v = 0x55; st["rbne"] = False
        else: return
        uc_.mem_write(a4, v.to_bytes(4, "little"))
    for lo in (0x40021000, 0x40021004, USART0, USART0 + 4):
        uc.hook_add(UC_HOOK_MEM_READ, rd, begin=lo, end=lo + 3)

    def wr(uc_, access, addr, size, value, _):
        if addr == ICPR1 and value & BIT: st["pending"] = False
        elif addr == ICER1 and value & BIT:
            uc_.mem_write(ISER1, struct.pack("<I", struct.unpack("<I", uc_.mem_read(ISER1, 4))[0] & ~BIT))
        elif addr == 0x4002100C and value & (1 << 14):          # USART0 reset
            st["rbne"] = False
    for lo in (ICPR1, ICER1, 0x4002100C):
        uc.hook_add(UC_HOOK_MEM_WRITE, wr, begin=lo, end=lo + 3)

    def block(uc_, addr, size, _):
        if addr == hal_early_init and st["ret"] is None:
            st["ret"] = uc_.reg_read(A.UC_ARM_REG_LR) & ~1
        elif st["ret"] is not None and addr == st["ret"]:
            uc_.emu_stop(); return
        if addr == entry:
            return                  # the jump itself: nothing in the image can mask before its first instruction
        ctl0 = struct.unpack("<I", uc_.mem_read(USART0 + 0x0C, 4))[0]
        if ctl0 & (1 << 5) and st["rbne"]:
            st["pending"] = True                                  # NVIC latches a raised line
        enabled = struct.unpack("<I", uc_.mem_read(ISER1, 4))[0] & BIT
        if st["pending"] and enabled and not uc_.reg_read(A.UC_ARM_REG_PRIMASK) & 1:
            vtor = struct.unpack("<I", uc_.mem_read(0xE000ED08, 4))[0]
            vec = struct.unpack("<I", uc_.mem_read(vtor + 4 * (16 + USART0_IRQ), 4))[0]
            st["taken"].append((vec, vtor))
            uc_.emu_stop()
    uc.hook_add(UC_HOOK_BLOCK, block)

    sp, pc = struct.unpack_from("<II", img, 0)
    uc.reg_write(A.UC_ARM_REG_SP, sp)
    uc.reg_write(A.UC_ARM_REG_PRIMASK, 0)
    uc.emu_start(pc | 1, 0, count=budget)
    return st["taken"], st["ret"] is not None


class BootHandOver(unittest.TestCase):
    def test_no_usart_interrupt_before_hal_early_init_returns(self):
        for env in BUILT:
            d = ROOT / ".pio/build" / env
            syms = symbols(d / "firmware.elf")
            taken, returned = boot((d / "firmware.bin").read_bytes(), syms["hal_early_init"] & ~1)
            self.assertEqual([], [(hex(v), hex(t)) for v, t in taken],
                             "%s: USART0 interrupt taken during start-up (vector, VTOR)" % env)
            self.assertTrue(returned, "%s: hal_early_init() never returned" % env)


if __name__ == "__main__":
    unittest.main(verbosity=0)
