#!/usr/bin/env python3
"""Serial bytes that arrive while the CPU stands still are kept.

A flash page erase stops the CPU for tens of ms, interrupts included. The
built image runs in a Cortex-M emulator with a model of USART0 and DMA0
channel 4: hal_console_init() sets the port up, then bytes arrive with no
instruction executed, then hal_console_read() must return all of them. With a
receive interrupt only the first is left.

Not modelled: whether the real DMA keeps running during an erase. That was
checked on the meter.

Needs the `unicorn` package (pip install unicorn) and the ARM toolchain's
nm (pio installs it); skips without them or without a build."""
import struct
import subprocess
import sys
import unittest
from pathlib import Path

try:
    from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
    from unicorn import arm_const as A
except ImportError:
    print("test_uart_rx_emu: skipped (pip install unicorn to run it)")
    sys.exit(0)

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio/build/xdm1241-serial"
NM = Path.home() / ".platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm"
if not (BUILD / "firmware.bin").is_file() or not NM.is_file():
    print("test_uart_rx_emu: skipped (no xdm1241-serial build, or no ARM nm)")
    sys.exit(0)

APP, BACK, BUF = 0x08002800, 0x0803F000, 0x2000A000
RCU, USART0, DMA0_CH4 = 0x40021000, 0x40013800, 0x40020058      # CTL, CNT, PADDR, MADDR
RBNE, ORERR, RBNEIE, DENR = 1 << 5, 1 << 3, 1 << 5, 1 << 6
CHEN, CMEN, MNAGA = 1 << 0, 1 << 5, 1 << 7


class Meter:
    def __init__(self):
        img = (BUILD / "firmware.bin").read_bytes()
        out = subprocess.run([str(NM), str(BUILD / "firmware.elf")], capture_output=True, text=True).stdout
        self.sym = {f[2]: int(f[0], 16) & ~1 for f in (l.split() for l in out.splitlines()) if len(f) == 3}
        self.stat, self.data, self.reload = 0xC0, 0, 0
        uc = self.uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        for base, size in ((0x08000000, 0x40000), (0x20000000, 0x10000), (0x40000000, 0x100000),
                           (0xE0000000, 0x100000)):
            uc.mem_map(base, size)
        uc.mem_write(APP, img)
        for lo in (RCU, RCU + 4, USART0, USART0 + 4):
            uc.hook_add(UC_HOOK_MEM_READ, self.read, begin=lo, end=lo + 3)
        uc.hook_add(UC_HOOK_MEM_WRITE, self.count_set, begin=DMA0_CH4 + 4, end=DMA0_CH4 + 7)
        uc.reg_write(A.UC_ARM_REG_SP, struct.unpack_from("<I", img)[0])
        for f in ("SystemInit", "hal_early_init", "hal_console_init"):
            if f == "hal_early_init":           # .data, as the start-up code copies it
                n = self.sym["_edata"] - self.sym["_sdata"]
                uc.mem_write(self.sym["_sdata"], bytes(uc.mem_read(self.sym["_sidata"], n)))
            self.call(f)

    def word(self, a, v=None):
        if v is None:
            return struct.unpack("<I", self.uc.mem_read(a, 4))[0]
        self.uc.mem_write(a, struct.pack("<I", v))

    def read(self, uc, access, addr, size, value, _):
        a = addr & ~3
        if a == RCU: self.word(a, self.word(a) | 1 << 1 | 1 << 17 | 1 << 25)      # oscillators, PLL ready
        elif a == RCU + 4: self.word(a, self.word(a) & ~0xC | (self.word(a) & 3) << 2)
        elif a == USART0: self.word(a, self.stat)
        else:
            self.word(a, self.data)
            self.stat &= ~(RBNE | ORERR)

    def count_set(self, uc, access, addr, size, value, _):
        self.reload = value                     # what a circular channel starts again from

    def call(self, name, *args):
        for reg, v in zip((A.UC_ARM_REG_R0, A.UC_ARM_REG_R1), args):
            self.uc.reg_write(reg, v)
        self.uc.reg_write(A.UC_ARM_REG_LR, BACK | 1)
        self.uc.emu_start(self.sym[name] | 1, BACK, count=20_000_000)
        assert self.uc.reg_read(A.UC_ARM_REG_PC) & ~1 == BACK, name + " did not return"
        return self.uc.reg_read(A.UC_ARM_REG_R0)

    def arrive(self, data):
        """these bytes reach the RX pin; the CPU executes nothing"""
        for b in data:
            ctl, left = self.word(DMA0_CH4), self.word(DMA0_CH4 + 4)
            if self.word(USART0 + 0x14) & DENR and ctl & CHEN and left:
                to = self.word(DMA0_CH4 + 12) + (self.reload - left if ctl & MNAGA else 0)
                self.uc.mem_write(to, bytes([b]))
                self.word(DMA0_CH4 + 4, left - 1 or (self.reload if ctl & CMEN else 0))
            elif self.stat & RBNE: self.stat |= ORERR
            else: self.data, self.stat = b, self.stat | RBNE

    def interrupt(self):
        """the CPU runs: a pending receive interrupt is served"""
        if self.stat & RBNE and self.word(USART0 + 0x0C) & RBNEIE:
            self.call("USART0_IRQHandler")

    def got(self):
        """the CPU runs again: a pending receive interrupt first, then what the firmware reads"""
        self.interrupt()
        out = b""
        while n := self.call("hal_console_read", BUF, 64):
            out += bytes(self.uc.mem_read(BUF, n))
        return out


class UartReceive(unittest.TestCase):
    def test_bytes_that_arrive_while_the_cpu_is_stopped_are_kept(self):
        m = Meter()
        sent = b"MEAS?\n*IDN?\nFUNC?\n"
        m.arrive(sent)
        self.assertEqual(sent, m.got())
        self.assertEqual(b"", m.got())

    def test_nothing_is_lost_where_the_ring_wraps(self):
        m = Meter()
        for i in range(9):                      # 9 x 345 bytes: 30 ms each at 115200 baud
            sent = bytes(32 + (i + k) % 90 for k in range(345))
            m.arrive(sent)
            self.assertEqual(sent, m.got(), "burst %d" % i)

    def test_an_erase_and_a_redraw_at_full_rate_fit_the_ring(self):
        """Settings, data log, saved readings and user calibration erase one page at a time: typically 45 ms
        (data sheet). With a slow redraw (105 ms) before the port is read again, 150 ms at 115200 baud."""
        m = Meter()
        for i in range(3):
            sent = bytes(32 + (i + k) % 90 for k in range(1728))
            m.arrive(sent)
            self.assertEqual(sent, m.got(), "burst %d" % i)

    def test_what_arrives_between_the_two_set_ups_at_start_up_is_kept(self):
        """main() sets the port up for its log lines, and hal_board_init() does it again: the CPU isn't stopped here"""
        for before, after in ((b"MEAS?\nFUNC?\n", b""), (b"CONF:VOLT", b":DC 5\nMEAS?\n")):
            m = Meter()
            for part in (before, after):
                for b in part:
                    m.arrive(bytes([b]))
                    m.interrupt()
                if part is before:
                    m.call("hal_console_init")
            self.assertEqual(before + after, m.got())


if __name__ == "__main__":
    unittest.main(verbosity=0)
