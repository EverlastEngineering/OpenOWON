#!/usr/bin/env python3
"""Tests for scripts/build-installer.py: the naming, the command, the checks."""
import importlib.util
import re
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("bi", HERE / "build-installer.py")
bi = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bi)


class TestVersion(unittest.TestCase):
    def test_app_version_is_the_firmware_s(self):
        v = bi.app_version()
        self.assertRegex(v, r"^\d+\.\d+\.\d+(-rc\d+)?$")

    def test_app_version_matches_app_h(self):
        h = (HERE.parent / "lib" / "app" / "app.h").read_text(errors="replace")
        m = re.search(r'#define APP_VERSION "OpenOWON-([^"]+)"', h)
        self.assertIsNotNone(m)
        self.assertEqual(bi.app_version(), m.group(1))

    def test_names(self):
        self.assertEqual(bi.image_name("0.2.5-rc2"), "OpenOWON-0.2.5-rc2-xdm1241.bin")
        self.assertEqual(bi.installer_name("0.2.5-rc2"), "OpenOWON-Installer-0.2.5-rc2")


class TestTk(unittest.TestCase):
    """The app's window is blank on Apple's Tk 8.5, so it must be refused."""

    def test_apple_tk_is_too_old(self):
        self.assertFalse(bi.tk_ok("8.5"))
        self.assertFalse(bi.tk_ok(8.5))

    def test_86_and_newer_are_fine(self):
        self.assertTrue(bi.tk_ok("8.6"))
        self.assertTrue(bi.tk_ok("9.0"))
        self.assertTrue(bi.tk_ok(8.6))

    def test_no_tk_is_not_fine(self):
        self.assertFalse(bi.tk_ok(None))
        self.assertFalse(bi.tk_ok(""))


class TestPyInstallerCommand(unittest.TestCase):
    def cmd(self, **kw):
        kw.setdefault("python", "python")
        kw.setdefault("root", HERE.parent)
        kw.setdefault("name", "OpenOWON-Installer-0.2.5-rc2")
        kw.setdefault("image", "/tmp/OpenOWON-0.2.5-rc2-xdm1241.bin")
        kw.setdefault("link", "/tmp/OpenOWON-Link-0.2.4-c3-full.bin")
        return bi.pyinstaller_command(**kw)

    def test_it_carries_the_scripts_and_the_page(self):
        text = " ".join(self.cmd())
        for rel in ("scripts/serial-update.py", "scripts/serial-dump.py",
                    "scripts/openowon_release.py", "scripts/link-bridge.py"):
            self.assertIn(rel, text)
        for rel in ("esp32/web/index.html", "esp32/web/setup.html",
                    "esp32/web/css", "esp32/web/js"):
            self.assertIn(rel, text)

    def test_it_carries_both_images(self):
        text = " ".join(self.cmd())
        self.assertIn("OpenOWON-0.2.5-rc2-xdm1241.bin", text)
        self.assertIn("OpenOWON-Link-0.2.4-c3-full.bin", text)

    def test_no_link_image_means_no_link_data(self):
        text = " ".join(self.cmd(link=None))
        self.assertNotIn("OpenOWON-Link", text)

    def test_the_separator(self):
        root = str(HERE.parent)
        self.assertIn("%s/scripts/serial-update.py:scripts" % root, " ".join(self.cmd()))
        self.assertIn("%s/scripts/serial-update.py;scripts" % root,
                      " ".join(self.cmd(sep=";")))

    def test_onefile_onedir(self):
        self.assertIn("--onedir", self.cmd(onedir=True))
        self.assertIn("--onefile", self.cmd(onedir=False))

    def test_it_is_windowed_and_named(self):
        cmd = self.cmd()
        self.assertIn("--windowed", cmd)
        self.assertIn("OpenOWON-Installer-0.2.5-rc2", cmd)
        self.assertTrue(cmd[-1].endswith("openowon-installer.py"))


class TestPackaging(unittest.TestCase):
    def test_macos_is_a_zip(self):
        name, pack = bi.package_plan("Darwin", "OpenOWON-Installer-0.2.5-rc2")
        self.assertEqual(name, "OpenOWON-Installer-0.2.5-rc2-macos.zip")
        self.assertEqual(pack[:2], ["ditto", "-c"])

    def test_macos_intel_is_its_own_zip(self):
        name, _ = bi.package_plan("Darwin", "OpenOWON-Installer-0.2.5-rc2", x64=True)
        self.assertEqual(name, "OpenOWON-Installer-0.2.5-rc2-macos-x64.zip")

    def test_linux_is_a_tarball(self):
        name, pack = bi.package_plan("Linux", "OpenOWON-Installer-0.2.5-rc2")
        self.assertEqual(name, "OpenOWON-Installer-0.2.5-rc2-linux.tar.gz")
        self.assertEqual(pack[:2], ["tar", "czf"])

    def test_windows_is_the_exe(self):
        name, pack = bi.package_plan("Windows", "OpenOWON-Installer-0.2.5-rc2")
        self.assertEqual(name, "OpenOWON-Installer-0.2.5-rc2-windows.exe")
        self.assertIsNone(pack)


class TestSmoke(unittest.TestCase):
    GOOD = ("bundled image: OpenOWON-0.2.5-rc2-xdm1241.bin\n"
            "live view: served the page\n"
            "link image: OpenOWON-Link-0.2.4-c3-full.bin\n"
            "esptool: 5.7.0\n"
            "certificates: certifi 2026.11.20\n"
            "release check: 0.2.4\n"
            "installer window ok\n")

    def test_a_good_run_misses_nothing(self):
        self.assertEqual(bi.smoke_failures(self.GOOD), [])

    def test_a_run_without_esptool_is_caught(self):
        self.assertIn("esptool: ", bi.smoke_failures(self.GOOD.replace("esptool: 5.7.0\n", "")))

    def test_a_run_that_never_opened_is_caught(self):
        self.assertIn("installer window ok",
                      bi.smoke_failures(self.GOOD.replace("installer window ok\n", "")))

    def test_every_check_is_in_the_good_run(self):
        for c in bi.SMOKE_CHECKS:
            self.assertIn(c, self.GOOD)


class TestRelease(unittest.TestCase):
    def test_asset_url(self):
        self.assertEqual(
            bi.release_asset_url("v0.2.4", "OpenOWON-Link-0.2.4-c3-full.bin"),
            "https://github.com/halucinatedhex/OpenOWON/releases/download/"
            "v0.2.4/OpenOWON-Link-0.2.4-c3-full.bin")


class TestChecksum(unittest.TestCase):
    def test_it_is_sha256_in_the_release_format(self):
        import hashlib
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            f = Path(d) / "OpenOWON-Installer-0.2.5-rc2-macos.zip"
            f.write_bytes(b"hello")
            sums = bi.write_checksum(f)
            self.assertEqual(sums.name, f.name + ".sha256")
            text = sums.read_text()
            self.assertIn(hashlib.sha256(b"hello").hexdigest(), text)
            self.assertIn(f.name, text)
            self.assertEqual(len(text.split()[0]), 64)


if __name__ == "__main__":
    sys.exit(unittest.main())
