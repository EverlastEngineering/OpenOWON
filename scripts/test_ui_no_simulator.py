#!/usr/bin/env python3
"""The meter's image holds nothing of the simulator (lib/sim).

A real meter must never show a simulated reading. So xdm1241-ui doesn't
compile the HY3131 model in: no function or data of it may be in the image."""
import os
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ELF = ROOT / ".pio/build/xdm1241-ui/firmware.elf"
NM = Path(os.path.expanduser("~/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm"))
# The model's public names, and its two conversion producers (static).
MODEL = ("sim_", "hal_sim_", "produce_ad1", "produce_counters")


def model_symbols(nm_output):
    """The simulator's symbols in nm's output (LTO may add a suffix)."""
    names = {line.split()[-1] for line in nm_output.splitlines() if line.split()}
    return sorted(n for n in names if n.startswith(MODEL))


class NoSimulatorOnTheMeter(unittest.TestCase):
    def test_the_check_tells_them_apart(self):
        self.assertEqual(model_symbols("08016448 T produce_ad1.lto_priv.0\n080155c0 T hal_sim_tick\n"
                                       "0800fd04 T hal_afe_init\n"), ["hal_sim_tick", "produce_ad1.lto_priv.0"])
        self.assertEqual(model_symbols("0800fd04 T hal_afe_init\n08014808 T app_step\n"), [])

    @unittest.skipUnless(ELF.is_file() and NM.is_file(), "no xdm1241-ui build (pio run -e xdm1241-ui) or no nm")
    def test_ui_image(self):
        out = subprocess.run([str(NM), str(ELF)], capture_output=True, text=True, check=True).stdout
        self.assertEqual(model_symbols(out), [], "xdm1241-ui holds simulator code")


if __name__ == "__main__":
    unittest.main(verbosity=0)
