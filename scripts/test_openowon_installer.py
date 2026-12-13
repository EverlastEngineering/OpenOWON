#!/usr/bin/env python3
"""Tests for the installer app's core (scripts/openowon-installer.py, issue #3)
against the simulated meters and bootloader of test_serial_update.py."""
import hashlib
import importlib.util
import struct
import sys
import tempfile
import time
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(spec)
    sys.modules[name] = m
    spec.loader.exec_module(m)
    return m


tsu = load("tsu", "test_serial_update.py")
su = tsu.su
sd = load("sd", "serial-dump.py")
sys.modules["serial_update"], sys.modules["serial_dump"] = su, sd    # one copy of each
oi = load("oi", "openowon-installer.py")

Clock, SimBootloader, image = tsu.Clock, tsu.SimBootloader, tsu.image
STOCK = HERE.parent / "firmware" / "XDM1041_OS_V4.9.1_20260111.bin"


def factory_frame():
    """INT:TXT's reply: header, 20 identity bytes, the record padded to 2 KB,
    every owned coefficient 1.000000 (plausible)."""
    rec = bytearray(b"\xff" * sd.PAYLOAD)
    for f in range(11):
        for r in range(10):
            struct.pack_into("<i", rec, sd.COEF + (f * 10 + r) * 4, 1000000)
            struct.pack_into("<i", rec, sd.ZERO + (f * 10 + r) * 4, 0)
    return sd.HEADER + b"XDM1241 ".ljust(sd.ID_LEN, b"\0") + bytes(rec)


class StockMeter:
    """Stock firmware: answers *IDN? and INT:TXT, says nothing to `start`;
    switched off and on at `cycles_at`, the bootloader answers instead."""
    def __init__(self, clock, cycles_at=float("inf")):
        self.clock, self.sent, self.out = clock, [], b""
        self.boot = SimBootloader(clock, wakes_at=cycles_at)

    def write(self, b):
        b = bytes(b)
        if self.clock.now() >= self.boot.wakes_at:
            return self.boot.write(b)
        self.sent.append(b)
        if b.strip() == b"*IDN?":
            self.out += b"OWON,XDM1241,2400000,V4.3.0\r\n"
        elif b.strip() == b"INT:TXT":
            self.out += factory_frame()

    def read(self, n):
        if self.out:
            chunk, self.out = self.out[:n], self.out[n:]
            return chunk
        return self.boot.read(n)


class OurMeter(tsu.OurFirmwareThenBootloader):
    """OpenOWON: *IDN?, DIAG:RESET into the bootloader, CAL:FACT:LIST?."""
    def write(self, b):
        if bytes(b).strip() == b"CAL:FACT:LIST?" and self.boot.wakes_at == float("inf"):
            self.sent.append(bytes(b))
            self.out += b"DCV 50 mV,1.000000,0,OK;DCV 500 mV,1.000000,0,OK\r\n"
            return
        return super().write(b)


class LinkMeter(OurMeter):
    """OpenOWON with link mode (0.2.0 on): answers SYST:LINK:MARK? <n>."""
    def write(self, b):
        line = bytes(b).strip()
        if line.startswith(b"SYST:LINK:MARK?") and self.boot.wakes_at == float("inf"):
            self.sent.append(bytes(b))
            self.out += b"MARK " + line.split()[-1] + b"\r\n"
            return
        return super().write(b)


class StreamingMeter(LinkMeter):
    """Left in link mode (the app killed while starting the live view): it
    streams records, with commas and negative readings, around its replies."""
    REC = b"\x1eR,41,VOLT,0,10,-1.2345000E-03\r\n\x1eD,-1.234,mV DC,AUTO 50 mV,\r\n"

    def write(self, b):
        self.out += self.REC
        super().write(b)
        self.out += self.REC

    def read(self, n):
        if not self.out:
            self.out += self.REC
        return super().read(n)


class Silent:
    def __init__(self):
        self.sent = []

    def write(self, b):
        self.sent.append(bytes(b))

    def read(self, n):
        return b""


def installer(port, clock, said=None, progress=None):
    said = said if said is not None else []
    return oi.Installer(port, clock=clock.now, sleep=clock.sleep, say=said.append,
                        progress=progress)


class Identify(unittest.TestCase):
    def test_openowon(self):
        c = Clock()
        self.assertEqual(installer(OurMeter(c), c).identify()[0], "openowon")

    def test_stock(self):
        c = Clock()
        kind, idn = installer(StockMeter(c), c).identify()
        self.assertEqual(kind, "stock")
        self.assertIn("XDM1241", idn)

    def test_nothing(self):
        c = Clock()
        self.assertEqual(installer(Silent(), c).identify()[0], "none")


class Backup(unittest.TestCase):
    def test_stock_meter_saves_the_factory_record(self):
        c = Clock()
        with tempfile.TemporaryDirectory() as d:
            out = installer(StockMeter(c), c).backup(Path(d))
            self.assertEqual((out / "factory.bin").stat().st_size, sd.RECORD)
            self.assertIn("calibration check: all 35 gain slots plausible",
                          (out / "report.txt").read_text())
            self.assertEqual(oi.find_backup(Path(d)), out)

    def test_stock_meter_gets_only_the_read_only_commands(self):
        c = Clock()
        m = StockMeter(c)
        with tempfile.TemporaryDirectory() as d:
            installer(m, c).backup(Path(d))
        self.assertTrue(set(s.strip() for s in m.sent) <= {b"*IDN?", b"INT:TXT"}, m.sent)

    def test_openowon_saves_the_calibration_list(self):
        c = Clock()
        with tempfile.TemporaryDirectory() as d:
            out = installer(OurMeter(c), c).backup(Path(d))
            self.assertIn("DCV 50 mV", (out / "calibration.txt").read_text())
            self.assertEqual(oi.find_backup(Path(d)), out)

    def test_no_meter_is_an_error(self):
        c = Clock()
        with tempfile.TemporaryDirectory() as d, self.assertRaises(su.UpdateError):
            installer(Silent(), c).backup(Path(d))


class Install(unittest.TestCase):
    def test_update_over_openowon_needs_no_power_cycle(self):
        c = Clock()
        m, steps = OurMeter(c), []
        installer(m, c, progress=lambda i, n: steps.append((i, n))).install(image())
        self.assertTrue(m.boot.exited)
        self.assertEqual(m.boot.area, su.AREA_APP)
        n = len(su.packs_of(image()))
        self.assertEqual(steps[-1], (n, n))

    def test_first_install_from_stock_needs_a_way_back(self):
        c = Clock()
        m = StockMeter(c, cycles_at=5.0)
        with tempfile.TemporaryDirectory() as d:
            cal = installer(StockMeter(c), c).backup(Path(d))
            with self.assertRaisesRegex(su.UpdateError, "way back"):
                installer(m, c).install(image(), calibration=cal)
        self.assertFalse(m.boot.exited)
        self.assertEqual(m.boot.starts_seen, 0)

    def test_first_install_from_stock_needs_the_calibration_saved(self):
        c = Clock()
        m = StockMeter(c, cycles_at=5.0)
        with self.assertRaisesRegex(su.UpdateError, "calibration"):
            installer(m, c).install(image(), way_back=image(size=150000))
        self.assertFalse(m.boot.exited)

    def test_first_install_from_stock_asks_for_a_power_cycle(self):
        c = Clock()
        m, said = StockMeter(c, cycles_at=5.0), []
        with tempfile.TemporaryDirectory() as d:
            cal = installer(StockMeter(c), c).backup(Path(d))
            installer(m, c, said).install(image(), way_back=image(size=150000), calibration=cal)
        self.assertTrue(m.boot.exited)
        self.assertTrue(any("OFF" in s and "ON" in s for s in said), said)
        self.assertNotIn(b"DIAG:RESET\r\n", m.sent)        # nothing but *IDN? to stock

    def test_way_back_must_be_a_stock_image_for_this_meter(self):
        c = Clock()
        m = StockMeter(c, cycles_at=5.0)
        with tempfile.TemporaryDirectory() as d:
            cal = installer(StockMeter(c), c).backup(Path(d))
            with self.assertRaises(su.UpdateError):
                installer(m, c).install(image(), way_back=b"not firmware" * 10, calibration=cal)
        self.assertFalse(m.boot.exited)

    def test_openowon_image_must_end_before_our_log(self):
        c = Clock()
        m = OurMeter(c)
        with self.assertRaises(su.UpdateError):
            installer(m, c).install(image(size=su.OUR_LIMIT - su.APP_BASE + 1))
        self.assertEqual(m.sent, [])                       # refused before talking

    def test_restore_stock_from_openowon(self):
        c = Clock()
        m = OurMeter(c)
        installer(m, c).install(image(size=170000), restore=True)
        self.assertTrue(m.boot.exited)

    def test_restore_stock_from_a_silent_meter_needs_nothing_else(self):
        """A meter left without an application (an install that stopped):
        the bootloader still answers at power-on."""
        c = Clock()
        b = SimBootloader(c, wakes_at=5.0)
        installer(b, c).install(image(size=170000), restore=True)
        self.assertTrue(b.exited)

    def test_v2_is_refused_as_a_restore(self):
        c = Clock()
        v2 = HERE.parent / "firmware" / "XDM1041_OS_V2.1.2_20210525.bin"
        if not v2.exists():
            self.skipTest("V2.1.2 image not present")
        with self.assertRaises(su.UpdateError):
            installer(OurMeter(c), c).install(v2.read_bytes(), restore=True)

    def test_never_area_2(self):
        c = Clock()
        m = OurMeter(c)
        installer(m, c).install(image())
        self.assertNotEqual(m.boot.area, 0x02)


class Images(unittest.TestCase):
    def test_sha256sums_beside_a_file_is_checked(self):
        with tempfile.TemporaryDirectory() as d:
            f = Path(d) / "OpenOWON-9.9.9-xdm1241.bin"
            f.write_bytes(image())
            good = hashlib.sha256(image()).hexdigest()
            (Path(d) / "SHA256SUMS").write_text(f"{good}  {f.name}\n")
            self.assertEqual(oi.load_image(f), image())
            (Path(d) / "SHA256SUMS").write_text(f"{'0' * 64}  {f.name}\n")
            with self.assertRaisesRegex(su.UpdateError, "SHA256SUMS"):
                oi.load_image(f)

    def test_stock_v491_is_recognised(self):
        if not STOCK.exists():
            self.skipTest("stock image not present")
        self.assertIn("V4.9.1", oi.check_stock(STOCK.read_bytes()))

    def test_another_stock_image_is_accepted_but_named_unknown(self):
        """As serial-update.py --restore: any image that passes the checks
        (an owner may have OWON's own file), said plainly not to be V4.9.1."""
        self.assertIn("not the tested V4.9.1", oi.check_stock(image(size=170000)))

    def test_not_firmware_is_no_stock_image(self):
        with self.assertRaises(su.UpdateError):
            oi.check_stock(b"not firmware" * 10)

    def test_v2_is_no_stock_image_for_this_meter(self):
        v2 = HERE.parent / "firmware" / "XDM1041_OS_V2.1.2_20210525.bin"
        if not v2.exists():
            self.skipTest("V2.1.2 image not present")
        with self.assertRaises(su.UpdateError):
            oi.check_stock(v2.read_bytes())

    def test_nothing_stock_is_bundled(self):
        """The app ships no OWON image: the stock file is the user's to choose."""
        self.assertFalse(hasattr(oi, "stock_image"))
        wf = (HERE.parent / ".github" / "workflows" / "installer.yml").read_text()
        self.assertNotIn("firmware/", wf)


class Toolkit(unittest.TestCase):
    """Apple's own Tk 8.5 (the Python in Xcode's tools) draws a blank window
    on current macOS: say so instead of showing one."""
    def test_apple_tk_85_is_refused_on_macos(self):
        why = oi.tk_problem("darwin", 8.5)
        self.assertIn("8.6", why)
        self.assertIn("python-tk", why)

    def test_newer_tk_and_other_systems_are_fine(self):
        self.assertIsNone(oi.tk_problem("darwin", 8.6))
        self.assertIsNone(oi.tk_problem("darwin", 9.0))
        self.assertIsNone(oi.tk_problem("linux", 8.5))


class PortList(unittest.TestCase):
    """Refresh keeps the chosen port while it is there, and moves off one
    that was unplugged."""
    P = [("/dev/a", "a"), ("/dev/b", "b")]

    def test_keeps_the_current_port(self):
        self.assertEqual(oi.choose_port(self.P, "/dev/b"), 1)

    def test_an_unplugged_port_moves_to_the_first(self):
        self.assertEqual(oi.choose_port(self.P, "/dev/gone"), 0)

    def test_nothing_plugged_in(self):
        self.assertEqual(oi.choose_port([], "/dev/a"), -1)
        self.assertEqual(oi.choose_port([], None), -1)


def free_tk():
    """Collect finished windows here, on the main thread. Left to the
    garbage collector, a closed Tk root can be freed on a test's HTTP thread,
    which stalls it into a timeout (a flaky ReleaseCheck/CheckOnRequest)."""
    import gc
    gc.collect()


def tk_root():
    """A Tk root to test dialogs on, or None (no display, or a Tk the app
    refuses: Apple's 8.5)."""
    free_tk()
    try:
        import tkinter as tk
        if oi.tk_problem(sys.platform, tk.TkVersion):
            return None
        r = tk.Tk()
        r.withdraw()
        return r
    except Exception:                                   # noqa: BLE001
        return None


class Dialogs(unittest.TestCase):
    """The INSTALL prompt, driven as a person would: type, press OK."""
    def setUp(self):
        self.root = tk_root()
        if self.root is None:
            self.skipTest("no usable Tk here")

    def tearDown(self):
        self.root.destroy()
        free_tk()

    def answer(self, press, key=None):
        def act():
            import tkinter as tk
            tops = [w for w in self.root.winfo_children() if isinstance(w, tk.Toplevel)]
            self.assertEqual(len(tops), 1, "the prompt did not open")
            d = tops[0]
            self.assertTrue(d.winfo_viewable(), "the prompt is not visible")
            self.assertEqual(d.go.cget("text"), "Install")       # the action, by name
            if key:
                d.event_generate(key)
                self.root.after(100, lambda: d.winfo_exists() and d.cancel.invoke())
            else:
                (d.go if press == "go" else d.cancel).invoke()
        self.root.after(300, act)
        return oi.ask_confirm(self.root, "Install OpenOWON 0.2.0?", "Install")

    def test_the_named_button_confirms(self):
        self.assertTrue(self.answer("go"))

    def test_cancel_does_not(self):
        self.assertFalse(self.answer("cancel"))

    def test_return_alone_does_not(self):        # erasing the meter takes a click, not a stray Enter
        self.assertFalse(self.answer(None, key="<Return>"))

    def test_nothing_to_type(self):
        self.assertFalse(hasattr(oi, "ask_phrase"))


class Display(unittest.TestCase):
    """What the window shows: no serial number, no user name (screenshots
    of it get shared)."""
    def test_openowon_shown_without_the_serial(self):
        d = oi.describe_meter("openowon", "OWON,XDM1241,2412345,OpenOWON-0.1.1")
        self.assertEqual(d, "OpenOWON 0.1.1 · XDM1241")
        self.assertNotIn("2412345", d)

    def test_stock_shown_without_the_serial(self):
        d = oi.describe_meter("stock", "OWON,XDM1041,2412345,V4.3.0")
        self.assertEqual(d, "stock firmware V4.3.0 · XDM1041")

    def test_odd_replies_and_silence(self):
        self.assertEqual(oi.describe_meter("none", ""), "no answer")
        self.assertEqual(oi.describe_meter("stock", "something"), "stock firmware")

    def test_home_is_shortened(self):
        home = Path("/Users/someone")
        self.assertEqual(oi.short_path(home / "Documents" / "OpenOWON backups", home),
                         str(Path("~/Documents/OpenOWON backups")))
        self.assertEqual(oi.short_path(Path("/Volumes/x/y"), home), str(Path("/Volumes/x/y")))

    def test_the_install_log_names_no_serial(self):
        c, said = Clock(), []
        m = OurMeter(c, idn=b"OWON,XDM1241,2412345,OpenOWON-0.1.1\r\n")
        installer(m, c, said).install(image())
        self.assertFalse(any("2412345" in s for s in said), said)

    def test_the_backup_log_names_no_home(self):
        c, said = Clock(), []
        with tempfile.TemporaryDirectory() as d:
            oi.HOME = Path(d)
            try:
                installer(OurMeter(c), c, said).backup(Path(d) / "backups")
            finally:
                oi.HOME = Path.home()
        self.assertFalse(any(str(Path(d)) in s for s in said), said)


class PortLabels(unittest.TestCase):
    """The meter's port: the Link's C3 (Espressif) where it replaced the USB
    board, else the stock CH340; listed first, and said so."""
    def test_the_link_comes_first_and_is_named(self):
        ports = [oi.port_entry(0x1234, "/dev/x", "Other"),
                 oi.port_entry(0x1A86, "/dev/b", "USB Serial"),
                 oi.port_entry(0x303A, "/dev/a", "USB JTAG/serial debug unit")]
        ports.sort()
        self.assertEqual([p[1] for p in ports], ["/dev/a", "/dev/b", "/dev/x"])
        self.assertIn("OpenOWON Link", ports[0][2])
        self.assertIn("meter?", ports[1][2])
        self.assertNotIn("meter", ports[2][2])


class LinkReady(unittest.TestCase):
    """The Live view needs link mode in the meter's firmware: one harmless
    query decides, and the answer says what to do."""
    def test_link_firmware_is_ready(self):
        c = Clock()
        ok, why = installer(LinkMeter(c), c).link_ready()
        self.assertTrue(ok, why)

    def test_older_openowon_needs_an_update(self):
        c = Clock()
        ok, why = installer(OurMeter(c), c).link_ready()
        self.assertFalse(ok)
        self.assertIn("0.2.0", why)

    def test_stock_needs_openowon(self):
        c = Clock()
        m = StockMeter(c)
        ok, why = installer(m, c).link_ready()
        self.assertFalse(ok)
        self.assertIn("OpenOWON", why)
        self.assertEqual([x.strip() for x in m.sent], [b"*IDN?"])    # nothing else to stock

    def test_no_meter(self):
        c = Clock()
        ok, why = installer(Silent(), c).link_ready()
        self.assertFalse(ok)
        self.assertIn("didn't answer", why)


class LiveViewOnALink(unittest.TestCase):
    """Through a Link's USB the C3 keeps the meter's readings for its own
    page, so the Live view sends the owner to that page instead. The C3's
    USB serial number is its MAC; the page's default name ends in its last
    two bytes (ws_default_name)."""
    def test_address_from_the_c3s_serial_number(self):
        self.assertEqual(oi.link_page_url("EC:D6:1B:B7:86:E0"), "http://openowon-86e0.local/")

    def test_no_address_without_a_mac(self):
        self.assertIsNone(oi.link_page_url(None))
        self.assertIsNone(oi.link_page_url("not a mac"))

    def test_text_names_the_page_and_where_the_meter_shows_it(self):
        t = oi.live_on_link_text("http://openowon-86e0.local/")
        self.assertIn("http://openowon-86e0.local/", t)
        self.assertIn("WI-FI SETUP", t)

    def test_text_without_an_address(self):
        t = oi.live_on_link_text(None)
        self.assertIn("WI-FI SETUP", t)
        self.assertNotIn("None", t)


class LiveViewFiles(unittest.TestCase):
    """The Live view's page and bridge are found (from a clone here; the
    packaged app has them under web/ and scripts/)."""
    def test_page_and_bridge(self):
        self.assertTrue((oi.web_dir() / "index.html").is_file())
        lb = oi.bridge_module()
        self.assertTrue(hasattr(lb, "LiveServer") and hasattr(lb, "SerialMeter"))

    def test_make_live_serves_the_page(self):
        lb = oi.bridge_module()
        m = lb.SimMeter()
        m.close = lambda: None
        srv = oi.make_live(None, meter=m)
        try:
            url = srv.start()
            import urllib.request
            self.assertIn(b"OpenOWON Link", urllib.request.urlopen(url, timeout=5).read())
        finally:
            srv.stop()


class StillStreaming(unittest.TestCase):
    """A meter still streaming link records is still recognised."""
    def test_identify_skips_records(self):
        c = Clock()
        kind, idn = installer(StreamingMeter(c), c).identify()
        self.assertEqual(kind, "openowon")
        self.assertIn("OpenOWON", idn)

    def test_link_ready_skips_records(self):
        c = Clock()
        ok, why = installer(StreamingMeter(c), c).link_ready()
        self.assertTrue(ok, why)


class FlashLink(unittest.TestCase):
    """Flash Link writes the OpenOWON Link image to an ESP32-C3 over its own
    USB, and never to anything else."""
    def setUp(self):
        import tempfile
        self.tmp = tempfile.TemporaryDirectory()
        self.img = Path(self.tmp.name) / "OpenOWON-Link-0.2.0-c3-full.bin"
        self.img.write_bytes(b"\xe9" + bytes(4095))
        self.calls, self.said = [], []

    def tearDown(self):
        self.tmp.cleanup()

    def run_ok(self, argv):
        self.calls.append(list(argv))

    def test_refuses_non_espressif(self):
        for vid in (0x1A86, None, 0x0403):                 # CH340 (the meter's board), unknown, FTDI
            with self.assertRaises(oi.UpdateError) as e:
                oi.flash_link("/dev/x", vid, self.img, self.said.append, run=self.run_ok)
            self.assertIn("ESP32-C3", str(e.exception))
        self.assertEqual(self.calls, [])

    def test_args(self):
        oi.flash_link("/dev/cu.usbmodem3101", 0x303A, self.img, self.said.append, run=self.run_ok)
        self.assertEqual(self.calls, [["--chip", "esp32c3", "--port", "/dev/cu.usbmodem3101",
                                       "--baud", "460800", "write-flash", "0x0", str(self.img)]])

    def test_says_wifi_settings_are_erased(self):
        oi.flash_link("/dev/x", 0x303A, self.img, self.said.append, run=self.run_ok)
        self.assertIn("Wi-Fi settings erased", " ".join(self.said))

    def test_says_how_to_set_up_wifi_again(self):     # the owner was left guessing (2026-12-06)
        oi.flash_link("/dev/x", 0x303A, self.img, self.said.append, run=self.run_ok)
        said = " ".join(self.said)
        self.assertIn("Utility → WI-FI SETUP", said)
        self.assertIn("OpenOWON-Setup-", said)

    def test_esptool_error(self):
        def boom(argv):
            raise RuntimeError("Failed to connect to ESP32-C3")
        with self.assertRaises(oi.UpdateError) as e:
            oi.flash_link("/dev/x", 0x303A, self.img, self.said.append, run=boom)
        self.assertIn("Failed to connect", str(e.exception))

    def test_esptool_exit(self):
        def bye(argv):
            raise SystemExit(2)
        with self.assertRaises(oi.UpdateError):
            oi.flash_link("/dev/x", 0x303A, self.img, self.said.append, run=bye)

    def test_not_an_esp_image(self):
        self.img.write_bytes(b"\x00" * 4096)
        with self.assertRaises(oi.UpdateError):
            oi.flash_link("/dev/x", 0x303A, self.img, self.said.append, run=self.run_ok)
        self.assertEqual(self.calls, [])

    def test_bundled_link(self):
        self.assertEqual(oi.bundled_link(self.tmp.name), self.img)
        self.assertIsNone(oi.bundled_link(Path(self.tmp.name) / "nowhere"))


class PortErrors(unittest.TestCase):
    def test_linux_permission_says_dialout(self):
        hint = oi.port_error_hint(PermissionError(13, "Permission denied"), "/dev/ttyUSB0", "linux")
        self.assertIn("dialout", hint)
        self.assertIn("/dev/ttyUSB0", hint)

    def test_busy_port_on_windows(self):
        hint = oi.port_error_hint(OSError("could not open port 'COM3': PermissionError(13, 'Access is denied.')"),
                                  "COM3", "win32")
        self.assertIn("another program", hint)

    def test_other_errors_pass_through(self):
        self.assertIn("no such", oi.port_error_hint(OSError("no such file"), "/dev/x", "darwin"))

    def test_bundled_openowon_image_is_found(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertIsNone(oi.bundled_openowon(Path(d)))
            (Path(d) / "OpenOWON-0.1.2-xdm1241.bin").write_bytes(image())
            self.assertEqual(oi.bundled_openowon(Path(d)).name, "OpenOWON-0.1.2-xdm1241.bin")


# ---- updates: the release manifest (issue #42) --------------------------------

rel = oi.rel


class Served:
    """A folder on a local web server (127.0.0.1 only, never the internet).
    /latest/<file> redirects to /<file>, as GitHub's latest/download does."""
    def __init__(self):
        import functools
        import http.server
        import threading
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)

        class Handler(http.server.SimpleHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def do_GET(self):
                if self.path.startswith("/latest/"):
                    self.send_response(302)
                    self.send_header("Location", self.path[len("/latest"):])
                    self.end_headers()
                    return
                super().do_GET()
        self.httpd = http.server.ThreadingHTTPServer(
            ("127.0.0.1", 0), functools.partial(Handler, directory=str(self.dir)))
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()
        self.base = f"http://127.0.0.1:{self.httpd.server_address[1]}/"

    def close(self):
        self.httpd.shutdown()
        self.httpd.server_close()
        self.tmp.cleanup()

    def publish(self, version="9.9.9", files=None, **extra):
        """Write the release's files and its manifest; return the manifest URL."""
        import json
        if files is None:
            files = {"meter": (f"OpenOWON-{version}-xdm1241.bin", image()),
                     "link-full": (f"OpenOWON-Link-{version}-c3-full.bin", b"\xe9" + bytes(4095))}
        table = {}
        for key, (name, data) in files.items():
            if "/" not in name and name not in (".", ".."):
                (self.dir / name).write_bytes(data)
            table[key] = {"name": name, "size": len(data),
                          "sha256": hashlib.sha256(data).hexdigest()}
        m = dict({"format": 1, "version": version, "tag": f"v{version}",
                  "date": "2026-12-12", "files": table}, **extra)
        (self.dir / "openowon-release.json").write_text(json.dumps(m))
        return self.base + "openowon-release.json"


def closed_port_url():
    import socket
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()                                   # nothing listens there now
    return f"http://127.0.0.1:{port}/openowon-release.json"


class Versions(unittest.TestCase):
    """The shared comparator (#39's module; a stand-in until it merges)."""
    def test_order(self):
        self.assertTrue(rel.newer("0.2.3", "0.2.1"))
        self.assertTrue(rel.newer("0.10.0", "0.9.9"))
        self.assertTrue(rel.newer("0.2.2", "0.2.2-rc3"))
        self.assertTrue(rel.newer("0.2.2-rc10", "0.2.2-rc9"))
        self.assertFalse(rel.newer("0.2.1", "0.2.1"))
        self.assertFalse(rel.newer("0.2.1", "0.2.3"))

    def test_prefixes(self):
        self.assertEqual(rel.parse_version("OpenOWON-0.2.1"), rel.parse_version("0.2.1"))
        self.assertEqual(rel.parse_version("link-0.2.1"), rel.parse_version("v0.2.1"))

    def test_unparsable_is_never_older(self):
        self.assertIsNone(rel.parse_version("XDM1241-OPEN"))
        self.assertFalse(rel.newer("0.2.3", "garbage"))
        self.assertFalse(rel.newer("garbage", "0.2.1"))

    def test_version_in(self):
        self.assertEqual(oi.version_in("OpenOWON-0.2.1-xdm1241.bin"), "0.2.1")
        self.assertEqual(oi.version_in("OpenOWON-Link-0.2.2-rc1-c3-full.bin"), "0.2.2-rc1")
        self.assertIsNone(oi.version_in("firmware.bin"))

    def test_meter_version_from_idn(self):
        self.assertEqual(oi.meter_version("OWON,XDM1241,0,OpenOWON-0.2.1"), "0.2.1")
        self.assertIsNone(oi.meter_version("OWON,XDM1241,2400000,V4.3.0"))
        self.assertIsNone(oi.meter_version(""))

    def test_installer_version_from_a_clone(self):
        """From source: the firmware version in lib/app/app.h."""
        v = oi.installer_version(root=HERE.parent, frozen=False)
        self.assertIsNotNone(rel.parse_version(v), v)

    def test_installer_version_when_packaged(self):
        """Packaged: the release image it was built with."""
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "OpenOWON-0.2.1-xdm1241.bin").write_bytes(image())
            self.assertEqual(oi.installer_version(root=d, frozen=True), "0.2.1")
            self.assertIsNone(oi.installer_version(root=Path(d) / "none", frozen=True))


class ReleaseUrl(unittest.TestCase):
    def test_default_is_https_latest(self):
        self.assertEqual(oi.release_url([], {}), oi.RELEASE_URL)
        self.assertTrue(oi.RELEASE_URL.startswith(
            "https://github.com/halucinatedhex/OpenOWON/releases/latest/download/"))

    def test_override(self):
        u = "http://192.168.1.5:8000/openowon-release.json"
        self.assertEqual(oi.release_url(["--release-url", u], {}), u)
        self.assertEqual(oi.release_url([f"--release-url={u}"], {}), u)
        self.assertEqual(oi.release_url([], {"OPENOWON_RELEASE_URL": u}), u)
        self.assertEqual(oi.release_url(["--smoke", "--release-url", u],
                                        {"OPENOWON_RELEASE_URL": "http://x/"}), u)

    def test_file_urls(self):
        m = {"tag": "v0.2.3"}
        self.assertEqual(oi.file_url(oi.RELEASE_URL, m, "OpenOWON-0.2.3-xdm1241.bin"),
                         "https://github.com/halucinatedhex/OpenOWON/releases/download/"
                         "v0.2.3/OpenOWON-0.2.3-xdm1241.bin")
        self.assertEqual(oi.file_url("http://h:8000/rc/openowon-release.json", m, "a.bin"),
                         "http://h:8000/rc/a.bin")

    def test_unsafe_tag_builds_no_url(self):
        with self.assertRaises(su.UpdateError):
            oi.file_url(oi.RELEASE_URL, {"tag": "../../evil"}, "a.bin")

    def test_cache_dir_per_user(self):
        h = Path("/home/u")
        self.assertEqual(oi.cache_dir("linux", {}, h), h / ".cache" / "openowon")
        self.assertEqual(oi.cache_dir("linux", {"XDG_CACHE_HOME": "/c"}, h), Path("/c/openowon"))
        self.assertEqual(oi.cache_dir("darwin", {}, h), h / "Library" / "Caches" / "OpenOWON")
        self.assertEqual(oi.cache_dir("win32", {"LOCALAPPDATA": "C:/L"}, h),
                         Path("C:/L") / "OpenOWON" / "Cache")


class ReleaseCheck(unittest.TestCase):
    def setUp(self):
        self.srv = Served()

    def tearDown(self):
        self.srv.close()

    def test_newer_release_is_offered(self):
        url = self.srv.publish("9.9.9")
        m, why = oi.check_release(url)
        self.assertIsNotNone(m, why)
        text, offer, newer_installer = oi.release_news(
            m, installer="0.2.1", meter_image="0.2.1", link_image="0.2.1", meter="0.2.1")
        self.assertTrue(offer)
        self.assertTrue(newer_installer)
        self.assertEqual(text.splitlines(), ["OpenOWON 9.9.9 is available; this app has 0.2.1.",
                                             "Your meter runs 0.2.1.",
                                             "A newer installer is available."])

    def test_an_older_meter_is_told_when_the_app_is_current(self):
        m, _ = oi.check_release(self.srv.publish("0.2.3"))
        text, offer, _ = oi.release_news(m, installer="0.2.3", link_image="0.2.3", meter="0.2.1")
        self.assertFalse(offer)
        self.assertIn("Your meter runs 0.2.1; 0.2.3 is available.", text)

    def test_images_at_different_versions_are_named(self):
        m, _ = oi.check_release(self.srv.publish("0.2.3"))
        text, _, _ = oi.release_news(m, installer="0.2.3", meter_image="0.2.3", link_image="0.2.1")
        self.assertIn("this app has Link 0.2.1.", text)

    def test_one_short_line_per_fact(self):            # issue #64
        m, _ = oi.check_release(self.srv.publish("0.2.3"))
        text, _, _ = oi.release_news(m, installer="0.2.1-rc1", meter_image="0.2.1-rc1",
                                     link_image="0.2.0-rc9", meter="0.2.1-rc1")
        for line in text.splitlines():
            self.assertLessEqual(len(line), 80, line)

    def test_follows_redirects(self):
        self.srv.publish("9.9.9")
        m, why = oi.check_release(self.srv.base + "latest/openowon-release.json")
        self.assertIsNotNone(m, why)
        self.assertEqual(m["version"], "9.9.9")

    def test_equal_offers_nothing(self):
        m, _ = oi.check_release(self.srv.publish("0.2.1"))
        text, offer, newer_installer = oi.release_news(
            m, installer="0.2.1", meter_image="0.2.1", link_image="0.2.1", meter="0.2.1")
        self.assertFalse(offer or newer_installer)
        self.assertIn("latest", text)
        self.assertNotIn("newer installer", text)

    def test_older_offers_nothing(self):
        m, _ = oi.check_release(self.srv.publish("0.1.0"))
        text, offer, newer_installer = oi.release_news(
            m, installer="0.2.1", meter_image="0.2.1", link_image="0.2.1")
        self.assertFalse(offer or newer_installer)

    def test_rc_installer_is_offered_the_release(self):
        m, _ = oi.check_release(self.srv.publish("0.2.2"))
        _, offer, newer_installer = oi.release_news(m, installer="0.2.2-rc2")
        self.assertTrue(offer and newer_installer)

    def test_unparsable_version_offers_nothing(self):
        # openowon_release.read_manifest (#39) refuses a version it can't
        # read, so nothing reaches release_news and nothing is offered.
        m, why = oi.check_release(self.srv.publish("latest"))
        self.assertIsNone(m)
        self.assertTrue(why)

    def test_only_a_newer_link_is_still_offered(self):
        m, _ = oi.check_release(self.srv.publish("0.2.3"))
        _, offer, _ = oi.release_news(m, installer="0.2.3", meter_image="0.2.3",
                                      link_image="0.2.1")
        self.assertTrue(offer)

    def test_nothing_to_download_offers_nothing(self):
        m, _ = oi.check_release(self.srv.publish(
            "9.9.9", files={"link-update": ("OpenOWON-Link-9.9.9-c3-update.bin", b"x")}))
        text, offer, newer_installer = oi.release_news(m, installer="0.2.1")
        self.assertFalse(offer)
        self.assertTrue(newer_installer)

    def test_no_manifest_is_quiet(self):
        """0.2.1 has none: a 404 is a line, never an exception."""
        m, why = oi.check_release(self.srv.base + "openowon-release.json")
        self.assertIsNone(m)
        self.assertIn("404", why)

    def test_offline_is_quiet(self):
        t = time.monotonic()
        m, why = oi.check_release(closed_port_url(), timeout=2)
        self.assertIsNone(m)
        self.assertTrue(why)
        self.assertLess(time.monotonic() - t, 5)

    def test_format_2_refused(self):
        m, why = oi.check_release(self.srv.publish("9.9.9", format=2))
        self.assertIsNone(m)
        self.assertIn("format", why)

    def test_unsafe_name_refused(self):
        for bad in ("../evil.bin", "a/b.bin", "x y.bin"):
            url = self.srv.publish("9.9.9", files={"meter": (bad, image())})
            m, why = oi.check_release(url)
            self.assertIsNone(m, bad)

    def test_not_json_refused(self):
        (self.srv.dir / "openowon-release.json").write_text("<html>")
        m, why = oi.check_release(self.srv.base + "openowon-release.json")
        self.assertIsNone(m)

    def test_unknown_keys_ignored(self):
        m, why = oi.check_release(self.srv.publish("9.9.9", future={"x": 1}))
        self.assertIsNotNone(m, why)
        self.assertEqual(m["version"], "9.9.9")


class Download(unittest.TestCase):
    def setUp(self):
        self.srv = Served()
        self.cache = tempfile.TemporaryDirectory()
        self.said = []

    def tearDown(self):
        self.srv.close()
        self.cache.cleanup()

    def fetch(self, url):
        m, why = oi.check_release(url)
        self.assertIsNotNone(m, why)
        return oi.download_release(m, url, Path(self.cache.name), say=self.said.append)

    def test_downloads_meter_and_link_full_checked(self):
        got = self.fetch(self.srv.publish("9.9.9"))
        self.assertEqual(sorted(got), ["link-full", "meter"])
        self.assertEqual(got["meter"].name, "OpenOWON-9.9.9-xdm1241.bin")
        self.assertEqual(got["meter"].parent, Path(self.cache.name))
        self.assertEqual(oi.load_image(got["meter"]), image())
        self.assertEqual(got["link-full"].read_bytes()[:1], b"\xe9")

    def test_link_update_is_not_fetched(self):
        files = {"meter": ("OpenOWON-9.9.9-xdm1241.bin", image()),
                 "link-update": ("OpenOWON-Link-9.9.9-c3-update.bin", b"u")}
        got = self.fetch(self.srv.publish("9.9.9", files=files))
        self.assertEqual(list(got), ["meter"])

    def test_missing_file_key_is_skipped(self):
        got = self.fetch(self.srv.publish(
            "9.9.9", files={"meter": ("OpenOWON-9.9.9-xdm1241.bin", image())}))
        self.assertEqual(list(got), ["meter"])
        self.assertTrue(any("Link" in s for s in self.said), self.said)

    def test_bad_sha256_refused(self):
        url = self.srv.publish("9.9.9")
        name = "OpenOWON-9.9.9-xdm1241.bin"
        bad = bytearray(image())
        bad[-1] ^= 1                            # same size, other bytes
        (self.srv.dir / name).write_bytes(bytes(bad))
        with self.assertRaisesRegex(su.UpdateError, "SHA-256"):
            self.fetch(url)
        self.assertEqual([p for p in Path(self.cache.name).iterdir()
                          if p.name.startswith(name)], [])

    def test_wrong_size_refused(self):
        url = self.srv.publish("9.9.9")
        (self.srv.dir / "OpenOWON-9.9.9-xdm1241.bin").write_bytes(image() + b"\xff" * 16)
        with self.assertRaisesRegex(su.UpdateError, "size"):
            self.fetch(url)

    def test_unsafe_name_never_written(self):
        """Even past the manifest reader: each name is checked again."""
        for bad in ("..", ".", "../x.bin"):
            m = {"format": 1, "version": "9.9.9", "tag": "v9.9.9",
                 "files": {"meter": {"name": bad, "size": 1, "sha256": "0" * 64}}}
            with self.assertRaises(su.UpdateError, msg=bad):
                oi.download_release(m, self.srv.base + "openowon-release.json",
                                    Path(self.cache.name), say=self.said.append)

    def test_a_good_cached_copy_is_reused(self):
        url = self.srv.publish("9.9.9")
        self.fetch(url)
        for f in list(self.srv.dir.glob("*.bin")):
            f.unlink()                          # the server no longer has them
        got = self.fetch(url)
        self.assertEqual(oi.load_image(got["meter"]), image())

    def test_offline_download_says_so(self):
        m, _ = oi.check_release(self.srv.publish("9.9.9"))
        with self.assertRaises(su.UpdateError):
            oi.download_release(m, closed_port_url(), Path(self.cache.name),
                                say=self.said.append, timeout=2)


class CheckOnRequest(unittest.TestCase):
    """The window asks for no release at start, only on Check for updates
    (issue #63). Runs the whole window briefly, as --smoke does."""
    def setUp(self):
        r = tk_root()
        if r is None:
            self.skipTest("no usable Tk here")
        r.destroy()
        r = None
        free_tk()
        self.calls = []
        self.real = oi.check_release
        oi.check_release = lambda url, timeout=5: (self.calls.append(url), (None, "offline (test)"))[1]

    def tearDown(self):
        oi.check_release = self.real
        free_tk()

    def run_window(self, **kw):
        import contextlib
        import io
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            oi.run_gui(smoke_ms=800, release="http://127.0.0.1:9/openowon-release.json", **kw)
        return out.getvalue()

    def test_no_check_at_start(self):
        out = self.run_window(press_check=False)
        self.assertEqual(self.calls, [])
        self.assertIn("release check: not asked", out)

    def test_the_button_checks(self):
        out = self.run_window()                           # --smoke presses it
        self.assertEqual(self.calls, ["http://127.0.0.1:9/openowon-release.json"])
        self.assertIn("release check: offline (test)", out)

    def test_the_button_finds_a_newer_release(self):
        oi.check_release = self.real
        srv = Served()
        try:
            import contextlib
            import io
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                oi.run_gui(smoke_ms=800, release=srv.publish("9.9.9"))
        finally:
            srv.close()
        self.assertIn("release check: 9.9.9 at", out.getvalue())
        self.assertIn("OpenOWON 9.9.9 is available", out.getvalue())


class ShortTexts(unittest.TestCase):
    """Issue #64: fewer words, the same safety facts."""
    def test_install_confirmation_says_what_goes_and_what_stays(self):
        t = oi.erase_warning("Install OpenOWON-0.2.1-xdm1241.bin on the meter?")
        for fact in ("settings", "recordings", "saved readings", "Calibration is never written"):
            self.assertIn(fact, t)

    def test_flash_link_confirmation(self):
        t = oi.flash_link_question("OpenOWON-Link-0.2.1-c3-full.bin", "/dev/cu.usbmodem3101")
        for fact in ("ESP32-C3", "/dev/cu.usbmodem3101", "erases the Link's Wi-Fi settings",
                     "WI-FI SETUP", "The meter is not touched", "Close other programs",
                     "⚙ → Firmware"):
            self.assertIn(fact, t)

    def test_stock_status_is_short(self):
        if not STOCK.exists():
            self.skipTest("stock V4.9.1 image not present")
        self.assertEqual(oi.check_stock(STOCK.read_bytes()), "V4.9.1, checked")


class Window(unittest.TestCase):
    """The window as a person sees it (issue #64): buttons in one column,
    headings a few words on one line, status lines one line, and every
    writing button still asks first. Nothing is written: each question is
    answered Cancel, and no port can open."""
    def setUp(self):
        r = tk_root()
        if r is None:
            self.skipTest("no usable Tk here")
        r.destroy()
        self.tmp = tempfile.TemporaryDirectory()
        d = Path(self.tmp.name)
        (d / "OpenOWON-0.2.1-xdm1241.bin").write_bytes(image())
        (d / "OpenOWON-Link-0.2.1-c3-full.bin").write_bytes(b"\xe9" + bytes(4095))
        self.asked, self.opened = [], []
        self.saved = {k: getattr(oi, k) for k in ("ask_confirm", "list_ports", "port_vid",
                                                  "bundled_openowon", "bundled_link",
                                                  "check_release")}
        oi.ask_confirm = lambda parent, message, action: (self.asked.append((action, message)), False)[1]
        oi.list_ports = lambda: [("/dev/test-port", "/dev/test-port  Test  (meter, OpenOWON Link)")]
        oi.port_vid = lambda device: oi.ESPRESSIF_VID
        oi.bundled_openowon = lambda root=None: d / "OpenOWON-0.2.1-xdm1241.bin"
        oi.bundled_link = lambda root=None: d / "OpenOWON-Link-0.2.1-c3-full.bin"
        oi.check_release = lambda url, timeout=5: (None, "offline (test)")
        import serial
        self.serial_cls = serial.Serial

        def no_port(*a, **k):
            self.opened.append(a)
            raise OSError("no ports in tests")
        serial.Serial = no_port
        from tkinter import messagebox                # never a dialog waiting on a person
        self.boxes = {k: getattr(messagebox, k) for k in ("showinfo", "showerror", "askyesno")}
        for k in self.boxes:
            setattr(messagebox, k, lambda *a, _k=k, **kw: self.asked.append((_k, a)))

    def tearDown(self):
        import serial
        from tkinter import messagebox
        serial.Serial = self.serial_cls
        for k, v in self.boxes.items():
            setattr(messagebox, k, v)
        for k, v in self.saved.items():
            setattr(oi, k, v)
        self.tmp.cleanup()
        free_tk()

    def look(self, press=()):
        """Run the window briefly; return what it showed, pressing `press`."""
        import contextlib
        import io
        from tkinter import ttk
        seen = {}

        def walk(w):
            yield w
            for c in w.winfo_children():
                yield from walk(c)

        def probe(root):
            root.update()
            widgets = [w for w in walk(root) if w.winfo_ismapped()]
            seen["width"] = root.winfo_reqwidth()
            seen["buttons"] = [(str(w.cget("text")), w.winfo_rootx(), w.winfo_width())
                               for w in widgets if isinstance(w, ttk.Button)]
            seen["labels"] = []
            for w in widgets:
                if isinstance(w, ttk.Label):
                    tv = str(w.cget("textvariable"))
                    text = w.getvar(tv) if tv else str(w.cget("text"))
                    lh = (w.tk.call("font", "metrics", w.cget("font") or "TkDefaultFont",
                                    "-linespace"))
                    seen["labels"].append((text, str(w.cget("font")), round(w.winfo_reqheight() / int(lh))))
            for name in press:
                next(w for w in widgets if isinstance(w, ttk.Button)
                     and str(w.cget("text")) == name).invoke()
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            oi.run_gui(smoke_ms=1200, release="http://127.0.0.1:9/openowon-release.json",
                       press_check=False, probe=probe)
        self.assertIn("installer window ok", out.getvalue())
        return seen

    def test_buttons_in_one_column(self):
        seen = self.look()
        xs = {(x, w) for _, x, w in seen["buttons"]}
        self.assertEqual(len(xs), 1, seen["buttons"])
        # no wider than the old window (679 on macOS); Linux fonts measure a
        # little wider (682 on Ubuntu 22.04 in CI, 0.2.2's release run)
        self.assertLessEqual(seen["width"], 700)

    def test_headings_and_status_lines_are_short(self):
        seen = self.look()
        headings = [t for t, f, _ in seen["labels"] if "bold" in f and t]
        self.assertEqual(headings, ["1. Back up calibration", "2. Install OpenOWON",
                                    "Stock firmware (way back)", "OpenOWON Link (optional)"])
        for text, font, lines in seen["labels"]:
            if not text:
                continue
            if "bold" in font:
                self.assertLessEqual(len(text.split()), 4, text)
            want = len(text.splitlines())                 # the Link note: one line per fact
            self.assertEqual(lines, want, f"{text!r} wraps")

    def test_install_and_restore_still_ask_and_say_what_is_erased(self):
        if not STOCK.exists():
            self.skipTest("stock V4.9.1 image not present")
        self.look(press=("Install", "Restore stock"))
        self.assertEqual([a for a, _ in self.asked], ["Install", "Put stock back"])
        for _, message in self.asked:
            self.assertIn("settings, recordings and saved readings", message)
            self.assertIn("Calibration is never written", message)
        self.assertEqual(self.opened, [])                 # Cancel: no port opened

    def test_flash_link_still_asks(self):
        self.look(press=("Flash Link…",))
        self.assertEqual([a for a, _ in self.asked], ["Flash Link"])
        self.assertIn("Wi-Fi settings", self.asked[0][1])
        self.assertEqual(self.opened, [])


class FreshInterpreter(unittest.TestCase):
    """--smoke in a new Python, as the packaged app and CI run it: the window
    builds and nothing raises in a callback (which would otherwise wait on a
    dialog)."""
    def test_smoke(self):
        r = tk_root()
        if r is None:
            self.skipTest("no usable Tk here")
        r.destroy()
        import subprocess
        r = subprocess.run([sys.executable, str(HERE / "openowon-installer.py"), "--smoke",
                            "--release-url", "http://127.0.0.1:9/openowon-release.json"],
                           capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("installer window ok", r.stdout)
        self.assertNotIn("Something went wrong", r.stdout)
        self.assertNotIn("Error", r.stderr)


class PackagedBuild(unittest.TestCase):
    """The packaged app carries the manifest reader and certifi."""
    def test_workflow_bundles_release_module_and_certifi(self):
        wf = (HERE.parent / ".github" / "workflows" / "installer.yml").read_text()
        self.assertIn("scripts/openowon_release.py", wf)
        self.assertIn("certifi", wf)
        self.assertIn("release check:", wf)


if __name__ == "__main__":
    unittest.main()
