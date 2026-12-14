# OpenOWON Link: the meter on your Wi-Fi

An ESP32-C3 Super Mini inside the meter, in place of its USB board. It
gives you:

- a live page in any browser, phone or computer: the reading, every
  setting, statistics, a histogram and a trend plot (**Clear** starts
  those afresh in your browser; reloading the page brings back the
  recent readings the Link keeps, as many as its memory holds);
- SCPI over the network on TCP port 5025;
- installing OpenOWON, or putting stock back, from the page.

USB keeps working through it, so the installer app and SCPI tools work as
before.

It's a hardware mod: you open the meter and solder four wires. If you only
want the page on your computer, the installer app's **Live view** shows it
over the USB cable with nothing to build ([install guide](install.md#live-view)).

Tested on the developer's XDM1241. One owner reports it working in an
XDM1041 too (forum #348, jm_araujo; versions not given).

## What you need

| Part | Notes |
| --- | --- |
| ESP32-C3 Super Mini | |
| Schottky diode, 1N5819 or SS14 (a 1N5817 has worked too, forum #348) | lets the meter power the C3, and stops the computer's USB 5 V reaching the meter |
| 5-pin JST XH plug (2.5 mm) and four wires | into the meter's CO2 socket |
| Holder | 3D-printed: [STL](../hardware/openowon-esp32-holder.stl), [CAD source on Onshape](https://cad.onshape.com/documents/91628394608e5586f246cb80/w/e9e487b2ec21095feabc7493/e/c9943abd643cd7a11c415283). It screws onto the old USB board's two posts, with the C3's USB-C at the case's USB hole. Perfboard cut to the old board's shape works too |
| Optional: one more wire | C3 GPIO10 to the debug header CO5's RST pin ([the reset wire](#the-reset-wire)) |

Install OpenOWON 0.2.0 or later first, with the meter's own USB board
still fitted ([install guide](install.md)).

## Build it

![Wiring: the meter's 5-pin cable to the ESP32-C3 Super Mini, top view. Meter TX to GPIO6, meter RX to GPIO7, GND to G, 5V through a Schottky diode to 5V; VDC not connected.](link-wiring-simple.svg)

| C3 pin | Meter |
| --- | --- |
| 5V | CO2 5V, through the diode (band toward the C3) |
| GND | CO2 GND |
| GPIO7 | CO2 RX |
| GPIO6 | CO2 TX |
| GPIO10 (optional) | CO5 RST |

CO2 is labelled `VDC · GND · RX · TX · 5V`. Leave VDC unconnected. No
resistors are needed. Full schematic: [link-wiring.svg](link-wiring.svg).

1. **Flash the C3** before fitting it: plug it into the computer, open the
   installer app, choose its port and press **Flash Link**.
2. **Fit it** with the meter switched off and unplugged: unscrew the USB
   board, screw the holder onto the same two posts, and plug the C3's lead
   into CO2. Keep the old board; putting it back is just moving the plug.
3. **Check the cables** before closing the case, above all the one between
   the battery board and the digital board. Partly unplugged, the meter
   still starts but its serial port doesn't work.
4. **Switch on.** After a few seconds Utility shows **WI-FI** and
   **WI-FI SETUP**: the meter has found the Link.

| The C3 in the holder | The holder in the meter |
| --- | --- |
| ![The ESP32-C3 Super Mini in the 3D-printed holder, its four wires coming out of the back](photos/link_holder.jpg) | ![The holder screwed onto the old USB board's two posts inside the case, its wires running to the 5-pin plug](photos/link_holder_fitted.jpg) |

### The reset wire

Only needed when OpenOWON isn't running on the meter: installing over
stock, or after an install that stopped. Without it you switch the meter
on when asked; with it the Link restarts the meter itself.

## Wi-Fi setup

1. On the meter, **Utility → WI-FI SETUP** shows a setup network
   (password `openowon`) and two QR codes. Scan the left one with your
   phone to join it, then the right one to open the setup page.
2. Pick your network, type its password, choose a name for the meter
   (lower-case letters, digits, hyphens) and press **Connect**. The page
   shows the new address, or why it failed.
3. Open `http://<name>.local/` on any device on that network.

When the page opens it also sets the meter's clock from that device if
the clock isn't set or has drifted (it asks first if it's more than 5
minutes out). The Link can keep the clock itself instead, by NTP (next
section).

## The meter's clock by NTP

⚙ → **Meter clock by NTP**. When it's on and the Link is on a network
with internet access, the Link gets the time from an NTP server and sets
the meter's clock: each time it syncs (hourly), and whenever OpenOWON
starts on the meter. The page then leaves the clock alone when it opens;
**Sync from this computer** still works, until the next sync.

- **Time zone:** the meter keeps local time, so the Link needs your zone.
  Pick it by place from the list ("US & Canada Eastern (New York,
  Toronto)", "UK (London)",
  "Central Europe (Paris, Berlin)", "India", "Australia Eastern
  (Sydney)" and a dozen more), daylight saving included. **This
  device's** picks the zone of the phone or computer showing the page: its
  entry if one has the same rules (Lisbon shows as UK), else
  "This device's: UTC−5, daylight saving" (turning NTP on with no zone
  does the same). **Other…** opens a box for a UTC offset as people write
  it (`UTC+1`, `+5:30`, `-8`: no daylight saving) or a POSIX TZ string
  (`CET-1CEST,M3.5.0,M10.5.0/3`, `EST5EDT,M3.2.0,M11.1.0`). The Link
  stores a POSIX string either way; the list is only the page's
  (`OO.TZ` in `esp32/web/js/core.js`).
- **Server:** `pool.ntp.org` if left empty; your router or a local time
  server works too.

It's off until you turn it on: the Link can't know your time zone, and
the page already sets the clock when it opens, so on by default would put
UTC on clocks set correctly from the page. NTP runs only while the Link
is joined to your network, not in setup mode. (A **Check now** for new
releases, below, also asks the NTP server for the Link's own time when
it hasn't got it yet, which HTTPS needs, and stops asking once the check
is done; that time never goes to the meter unless this setting is on.)

The Link contacts nothing outside your network unless you ask it to.
Two things do: this setting, and **Check now** for new releases.

The Link remembers five networks and joins the strongest. If none
connects, setup mode starts by itself. **F1 SETUP** on the meter's Wi-Fi
page, or "Change network…" in the page's settings, starts it any time.
Utility → **WI-FI** turns the radio off; USB keeps working.

The Link transmits at low power (higher power fails to connect from inside
the case). That's enough for a meter in the same room as the router.

## Updating

### New releases

The Link looks on GitHub for a newer OpenOWON release only when you
press **Check now** in ⚙ → **Updates**, while it is on a network with
internet access (issue #51). It never checks by itself: not when it
starts, not on a timer, not when the network comes up. When the release
is newer than the Link or the meter, a bar on the page says so, for
example "OpenOWON 0.2.3 is available: Link and meter · What's new ·
Update the Link to 0.2.3". The Link only tells you. It never installs
anything by itself: each update is one click of yours (next section).

HTTPS needs the time. If the Link hasn't got it yet, Check now first asks
the NTP server (the one set under "Meter clock by NTP"), for up to 15 s,
and ⚙ says "Setting the Link's clock…"; then it checks. If no time comes,
the check fails and says so. It reads one small file,
`openowon-release.json`, from the newest release
(`https://github.com/halucinatedhex/OpenOWON/releases/latest/download/openowon-release.json`),
over HTTPS with the certificate checked. Release candidates are never
offered.

⚙ → **Updates** shows the result, or what went wrong, until the Link
restarts. After a restart it says "Not checked yet" until you press Check
now again.

- Only a part whose file the release carries is offered, and only if
  its version can be read: a meter running stock is offered nothing.
- **Developer → Manifest URL…** points the check at another manifest,
  for testing a release candidate: serve a folder holding an
  `openowon-release.json` from a computer (`python3 -m http.server`)
  and enter `http://<computer>:8000/openowon-release.json`, then press
  **Check now** (saving the URL forgets the last result and checks
  nothing). A plain `http://` manifest needs no clock. Clear the box to
  go back to GitHub. The update buttons below then fetch the files from
  the same folder.

### Updating from GitHub in one click

The bar's button, also in ⚙ → **Updates**, updates one part at a time.
When both are newer it offers the Link first, then the meter.

**The Link** ("Update the Link to 0.2.3"): one click. The Link downloads
`link-update` from the release into its spare firmware slot, with the
bar showing how far it has got. It checks the file's size and SHA-256
against the release's manifest, and ESP-IDF checks the image itself; a
full image (`-c3-full.bin`) is refused. Only then does it switch to the
new firmware and restart. The page reconnects by itself and says "The
Link now runs link-0.2.3". Wi-Fi settings stay, and the meter isn't
touched.

**The meter** ("Update the meter to 0.2.3"): offered only while the meter
runs OpenOWON. The page first asks you to confirm that the update
**erases the meter's settings, recordings and saved readings** (every
OpenOWON install does; calibration is never touched), and that the meter
must **stay switched on** until it shows the new version. The Link then
downloads the `meter` file into its meter-image store and checks its size
and SHA-256 against the manifest, then checks it again as it lies in
flash. It installs it the usual way: OpenOWON restarts into its
bootloader on `DIAG:RESET`, and only the application area is sent. There
is no way from here to send any other area. Since the meter already runs
OpenOWON, the Link needs no way back kept for this (stock V4.9.1, below).

Anything that fails says why in words, in the bar and in ⚙: no memory for
HTTPS, the file missing (404), a size or SHA-256 that doesn't match, a
meter that stopped answering. A file that fails a check is never used:
the Link keeps running its firmware, and nothing is sent to the meter.
HTTPS takes its memory from an arena of its own, kept for it from the
start (Memory, below), so checks and downloads don't wear down the rest
of the Link's memory; one over plain `http://` needs only its 2-4 KB
buffer.

**Rollback.** A new Link firmware marks itself good once its page can be
reached: the web server is running and the Wi-Fi is up (joined to your
network, or its setup network). If it crashes or restarts before then,
the C3's bootloader goes back to the firmware it had. This is a
bootloader feature (ESP-IDF's `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`),
and an update from the page never replaces the bootloader. So:

- A Link **flashed with a full image from this release on** (the
  installer app's **Flash Link**, or `scripts/link-flash.sh`) has
  rollback.
- A Link flashed with an older full image keeps its old bootloader
  through every page update. It updates in the same way but has no
  rollback: if a new firmware never comes up, flash it over USB with
  Flash Link (which erases the Wi-Fi settings).

The firmware works with either bootloader. With an old one, marking
itself good changes nothing.

**The meter, other ways:**

- **Over USB:** plug the Link's USB-C into the computer and use the
  installer app as usual, choosing the port listed as "OpenOWON Link".
- **From the page:** ⚙ → Firmware → **Choose a firmware file…**, then
  `OpenOWON-<version>-xdm1241.bin`. The page shows what the file is and
  one button, with a line on what it does: the install erases the meter's
  settings, recordings and saved readings (calibration is untouched), and
  from stock you switch the meter off and on when asked. Over OpenOWON it
  installs straight away; from stock, or while the Link can't tell what
  the meter runs, it asks for the way back first (below).

**The Link, other ways:**

- **From the page:** the same, with `OpenOWON-Link-<version>-c3-update.bin`.
  It keeps the Wi-Fi settings. It takes about a minute with nothing shown;
  then reload the page.
- **Over USB:** the installer app's **Flash Link**, with the full image
  (`OpenOWON-Link-<version>-c3-full.bin`, which the page refuses). This is
  the way for a new Link or one that won't start. It erases the Wi-Fi
  settings, so set Wi-Fi up again afterwards.

**The way back, and putting stock back from the page:** the Link keeps
OWON's stock file, `XDM1041_OS_V4.9.1_20260111.bin` (in the repo's
[`firmware/`](../firmware/),
[on GitHub](https://github.com/halucinatedhex/OpenOWON/blob/main/firmware/XDM1041_OS_V4.9.1_20260111.bin)),
as the way back: choose it with **Choose a firmware file…** and it is
checked by its SHA-256 and kept. **Put stock back…** then restores it, in
place of OpenOWON. The Link asks for it before an install only where it
matters (issue #75):

| The meter runs | Install OpenOWON (a chosen file, or from GitHub) | Put stock back |
| --- | --- | --- |
| OpenOWON | goes ahead, way back kept or not | needs the way back kept |
| stock | needs the way back kept first | needs the way back kept |
| not known (off, not answering) | needs the way back kept first | needs the way back kept |

The page and the Link both check this (`OO.fwCard` in `web/js/core.js`;
`mupd_way_back_gate` in `lib/mupd`, asked by `/api/install` and by the
installer itself). While none is kept, ⚙ → Firmware says so under "Way
back to stock" and links the file. A meter that came to OpenOWON another
way (the installer app, `serial-update.py`) can be updated from the page
without it; keep it anyway if you may want stock back.

With OpenOWON running, no power button is needed. Every install clears
OpenOWON's settings, recordings and saved readings; calibration is never
touched. If an install stops part-way, the meter shows a full progress bar
and then nothing: install again, switching the meter on when asked.

## SCPI over the network (port 5025)

Programs that talk to the meter over USB can use TCP port 5025 instead
(advertised as `_scpi-raw._tcp`). Send one command per line; a query gets
one line back.

```sh
nc <name>.local 5025        # then type *IDN? and Enter
```

- One client at a time. A client silent for 10 minutes is disconnected.
- Commands that could enter the bootloader or touch calibration are
  refused, with no reply. Installs go through USB or the page.
- Replies are at most 4 KB: fetch long recordings in pieces
  (`LOG:DATA? 0,200`, `LOG:DATA? 200,200`, …).
- It answers only when OpenOWON is on the meter.

**sigrok:** `sigrok-cli --driver=scpi-dmm:conn=tcp-raw/<name>.local/5025 --continuous`.
sigrok knows the XDM1041; the XDM1241 isn't in its model list yet.

**RustyMeter** opens only serial ports, so give it one that leads to the
network port. On macOS or Linux:
`socat pty,link=/tmp/owon,raw,echo=0 tcp:<name>.local:5025`, then choose
`/tmp/owon`. On Windows, use a virtual COM port bridged to TCP (com0com,
for example).

The commands both programs send work over the port. Neither program has
been run against it yet, so reports are welcome.

## Troubleshooting

- **No WI-FI rows in Utility:** the meter hasn't found the Link. Check the
  plug in CO2, and that the C3 was flashed.
- **It won't join your network:** `http://<name>.local/api/wifilog`, or
  the setup page, lists the last 48 Wi-Fi events with their reasons. A
  weak signal (rssi below about −75) with timeouts suggests trying more
  transmit power (Hardware notes below); at the router, joins that fail
  only at higher power point the other way.
- **The page stops answering but USB still works:** the Link restarts
  itself after a minute (never during an install). If it doesn't, switch
  the meter off and on. Afterwards `http://<name>.local/api/status` says
  why: `stuck` and `alloc_fail`.
- **Strange serial errors after the case was open:** check the cable
  between the battery board and the digital board.

---

## For developers

Design: [`superpowers/specs/2026-12-04-openowon-link-design.md`](superpowers/specs/2026-12-04-openowon-link-design.md)
(backlog B42; the reset wire is B43).

**What the Link never does:**

- send the bootloader's calibration area. The installer can't build
  another area (`esp32/lib/mupd`; a test fails if it ever sends area 2);
- send `DOWNLOAD`, `VERSION <arg>`, `INT:START`, `MODEL`, `PROduce` or the
  hidden menus' keys. Page and network commands pass an allowlist
  (`esp32/lib/linkutil`);
- hold the meter in reset. GPIO10 is open drain and released at power-up.

### The page without an ESP32

The installer app's Live view runs `scripts/link-bridge.py` over the
meter's USB cable and hides what only the ESP32 does (Wi-Fi, installs).
From a clone:

```sh
make -C tools pipe
scripts/link-bridge.py --pipe build/meter-pipe          # the real firmware, simulated input
~/.platformio/penv/bin/python scripts/link-bridge.py --port /dev/cu.usbserial-XXXX   # the meter
open http://localhost:8080/
```

`scripts/link-bridge.py --sim` needs nothing. With `--port`, the bridge
claims link mode and releases it on exit.

### Building

`make link-fw` builds the C3 firmware. `scripts/link-flash.sh
/dev/cu.usbmodemXXXX` flashes it; it accepts only an Espressif port, and
PlatformIO's own upload is blocked by the project's flash guard.
`make link-release` writes `OpenOWON-Link-<ver>-c3-full.bin` (merged at
0x0) and `-c3-update.bin` (the app alone) to `build/link/`, each with a
`.sha256`. The release workflow (`.github/workflows/installer.yml`, job
`link`) attaches them and bundles the full image into the installer apps.

`esp32/sdkconfig.c3` is generated from `esp32/sdkconfig.defaults` and then
wins over it: an option added to the defaults later (app rollback, the
TLS buffers) stays off in an older one. `make link-release` stops with a
list of what it lacks; delete `esp32/sdkconfig.c3` and build again.

**Rollback, as checked offline** (issue #41, ESP-IDF 6.1 source, no C3):

- `bootloader_utility.c`: only a bootloader built with
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` turns a new slot's `NEW` state
  into `PENDING_VERIFY` at boot, and `PENDING_VERIFY` into `ABORTED` at
  the next boot (back to the other slot). Without it,
  `bootloader_common_ota_select_valid` only refuses `INVALID` and
  `ABORTED`, so `NEW` boots as any other.
- `esp_ota_ops.c`: with the option the app writes `NEW` on
  `esp_ota_set_boot_partition` (without it, `UNDEFINED`; `link-0.2.1`
  and the release check's build are such), and
  `esp_ota_begin` refuses while the running app is `PENDING_VERIFY`.
  `esp_ota_mark_app_valid_cancel_rollback` rewrites the state to `VALID`
  whichever bootloader runs. `release_app_ok` calls it only for `NEW` or
  `PENDING_VERIFY`, so a Link flashed by USB writes nothing.
- The build: `esp32/sdkconfig.c3` and the bootloader's own
  `config/sdkconfig.h` both have the option. `bootloader.bin` is
  18,864 bytes and fits below the partition table at 0x8000.

What only the bench can show: `http://<name>.local/api/status` has
`boot_state`, the running slot's state. Right after a page update, until
the Link marks itself valid (seconds after start, once joined), it reads
`pending` on a Link flashed with this release's full image (its
bootloader has rollback) and `new` on one with an older bootloader; then
`valid` (issue #51: before, it kept the start's state, and the bench saw
`new` after the marking). `undefined` means the update was made by a
firmware older than this one (it writes no state), and a USB flash reads
`none`. Every update works either way; the UART0 log says `this firmware
is up: was pending, marked valid (ESP_OK)` (or `was new`) when it marks
itself, which is where the start's state stays.

**Memory** (issues #49, #53, #55). The C3's heap is shared by Wi-Fi, the web
server and the backlog (the readings a page gets when it connects or
reloads). The backlog takes what is left at start above
`BACKLOG_RESERVE` (`esp32/src/board.h`): the 60 KB floor that is never
given to it (sockets, frames, the join, pages, and a check's HTTP client).
With none at all it is off: readings still reach open pages, a reload
starts empty, and the Link's row in ⚙ says so. `link-0.2.2-rc4` kept its
release task for good: 45 KB was left at start, the backlog got nothing
and the first reading crashed it.

The release check has memory of its own, static: its task's 8 KB stack,
and a 28 KB arena (`LINK_TLS_ARENA`) that mbedTLS allocates from (ESP-IDF's
`CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC`, `mbedtls_platform_set_calloc_free`, a
`multi_heap` over the block), with the manifest's body and a download's
chunk. Until rc6 TLS's 36 KB came from the heap while a check ran, and a
page connecting meanwhile left blocks in the middle of it: after two
checks 70 KB was free but the largest block was 27 KB, and a third check
was refused (issue #53). Whatever the arena can't take comes from the
heap instead, counted (`spills`), so the bench can size it. Before a check
or a download the Link looks for room: over `https://`, a 20 KB block
(`LINK_TLS_NEED`, a download's TLS) in the arena or the heap and the buffer beside it; over
plain `http://` the buffer alone (rc6 refused an `http://` developer
manifest for HTTPS's memory).

Static RAM (`riscv32-esp-elf-size -A`, `.dram0.data` + `.dram0.bss`):
rc2 109,116 bytes; rc4 113,012; with issue #49 83,388 (`link.c`'s
snapshots sized to their sources, one buffer for the web handlers, the
backlog's frames straight from the ring); with issue #53 132,164 (the
arena and the release task's stack, 49,152, out of the heap's 72 KB
reserve); with issue #55 132,220, and IRAM 57,344 instead of 77,312;
with issue #59 119,932 (the arena 12 KB smaller).

On rc7 the floor was 24 KB: 30 KB was free when idle, 12 KB at the least,
and a page reloading during an HTTPS check hung the Link until a power
cycle (issue #55). The floor is now 48 KB, paid for without shrinking
the backlog:

| Saving | Where | Heap |
| --- | --- | --- |
| Wi-Fi's IRAM speed-ups back in flash (`# CONFIG_ESP_WIFI_IRAM_OPT is not set`, `..._RX_IRAM_OPT`): on the C3 code in IRAM and data share one SRAM | `sdkconfig.defaults` | +19,912 B (heap start, measured) |
| Wi-Fi static RX buffers 10 → 6 (held from `esp_wifi_init`, ~1.6 KB each), no fewer than the AMPDU RX window (6) | `sdkconfig.defaults` | ~+6.4 KB |
| A page's hello sends the settings list as WebSocket fragments from a 512 B stack buffer (was a copy and an escaped copy: up to 12 KB) | `web.c` | up to 12 KB less at each connect |
| The settings broadcast is sized to the list (was a fixed 8 KB) | `link.c` | ~5 KB less at each change |

Kept as they were, so the live view doesn't stutter and uploads stay
quick: lwIP's TCP windows (5,760 B send and receive, 4 segments), Wi-Fi's
dynamic RX and TX buffers (32 each: taken only while packets wait), the
AMPDU windows and every task stack (`stacks` below measures them first). The certificate bundle is flash only: a check
takes one CA's shell (~0.6 KB) whichever bundle is chosen.
`CONFIG_MBEDTLS_ASYMMETRIC_CONTENT_LEN` was already on (ESP-IDF 6.1's
default: 16 KB in, 4 KB out). Moving the heap's own code out of IRAM
(`CONFIG_HEAP_PLACE_FUNCTION_INTO_FLASH`, 9 KB) was left alone: it is
safe only if no IRAM interrupt allocates, which the closed Wi-Fi library
can't be shown not to do, and the flash is written during installs.

Expected (estimates from rc7's figures; the bench confirms): about 61 KB
free when the backlog is sized, so ~770 readings (rc7 669, rc6 ~650);
`heap_free` ~55 KB idle with a page open; `heap_min` ~45 KB after start
and ~40 KB through a check with a page reloading, against the target of
32 KB. If TLS spills out of the arena (`spills` > 0), the heap takes it.

**Sized from rc8** (issue #59). `link-0.2.2-rc8` measured `heap_min`
21.6 KB from live view and page loads alone, under the 32 KB target, and
a check (github.com, 404) used 19.9 KB of the 40 KB arena
(`check_min` 20,300 of 40,156), its 4 KB body and the manifest included.
A one-click download holds one TLS session at a time: a redirect to
another host (github.com to GitHub's file server) closes the first
connection before the second opens (`esp_http_client_set_url`, ESP-IDF
6.1). Its peak is a full 16 KB record in mbedTLS's dynamic RX buffer
(~16.7 KB with its overhead), the session's keys (~2 KB: TLS 1.3 is off,
and the peer's certificates are freed after the handshake) and the 2 KB
chunk, about 21 KB. The arena is now 28 KB, 4 KB over either, and the 12
KB it gave back went to the floor (48 KB to 60 KB), not the backlog,
which keeps its size: `heap_min` should come out near 33 KB. A spill
still works; `spills` > 0 on the bench means the estimate was short.
The `wsetup` task (joins, setup mode) had 548 B of 4 KB left at the
least: the scan before a join held twenty scan records (92 B each) on
its stack. They now come one at a time (the frame went from 2,720 B to
960 B), and the stack is 4.5 KB (`LINK_WSETUP_STACK`): about 2.8 KB
should stay free.

**When it gets stuck anyway** (issue #55). A failed allocation is kept
(ESP-IDF's `heap_caps_register_failed_alloc_callback`) in RTC memory that
a restart leaves alone: how many since power-on, and the last one's size,
caps, heap function and task. Once a second a check (`esp32/lib/health`,
`esp32/src/health.c`) looks at the web server, through a probe that the
link task queues to the server's own task every 5 s (it runs only if the
server and lwIP do), and at the network. When the server has been silent
for 60 s, or there has been no network at all for 180 s (not joined and
no setup network: the fallback machine gives a dropped network 120 s),
it records why and the heap, then restarts. Never during a Link or meter
install, a download or an upload, and the clocks start again after one.
No loop: after two restarts in a row it stays up and says so, until it
has been well for 10 minutes or is power-cycled. With a rollback
bootloader, a restart during a new firmware's first start boots the
previous firmware, as any restart then would.

`/api/status` shows it on the bench: `heap_free`, `heap_largest` (the
largest block), `heap_min` (the least free since start), `backlog`
(readings; 0 is off), and `tls_arena`: `size` (what it can give),
`free`, `min` (the least free since start, Wi-Fi's own use of mbedTLS
included), `largest`, `spills` and `spill_max` (allocations the arena
couldn't take, and the largest), `check_min` and `check_last` (the least
free during any check or download since start, and during the last one;
-1 before the first: what a check needs, so `size` − `check_min` sizes the
arena). Then `alloc_fail` (`n` since power-on; the last one's `size`,
`caps`, `fn`, `task`, `starts_ago` (0 this start) and `up_s`), `stuck`
(the check's restarts since power-on: `n`, `row` (in a row), the last
one's `why` (`web` or `net`), `starts_ago`, `up_s` and the heap then;
`held` when stuck but not restarting) and `stacks` (each task's least
free stack since start, bytes). `/api/wifilog` has a `W` event after such
a restart (why: 1 the web server, 2 the network). The UART0 log has the
same at start (`backlog: ... readings`, `TLS arena ... bytes`,
`restarted itself last time: ...`), around each check (`checking ...
(heap ...; TLS arena ...)`, `heap after the check ...; TLS arena least
free during it ...`), and at once when an allocation fails or the check
restarts (`health:` lines).

The first `make link-fw` installs ESP-IDF through PlatformIO (about 5 GB).
ESP-IDF 6.1's tools need Python 3.10 or newer. On macOS PlatformIO may use
Apple's 3.9: the install then fails quietly and the build stops at
`No module named 'idf_component_manager'`. Fix it once with Homebrew
Python (again after a Homebrew upgrade of 3.13):

```sh
V=~/.platformio/penv/.espidf-6.1.0
/opt/homebrew/bin/python3.13 -m venv --clear $V
$V/bin/python -m pip install "urllib3<2" "cryptography~=46.0.0" "pyparsing>=3.1.0,<4" \
    "idf-component-manager~=3.1" "esp-idf-kconfig~=3.13.0" "pydantic~=2.12.0" "chardet>=3.0.2,<4"
PV=$($V/bin/python -c "import sys;print('{0}.{1}.{2}-{3}.{4}'.format(*sys.version_info))")
printf '{"version": "1.0.0", "python_version": "%s"}' "$PV" > $V/pio-idf-venv.json
```

### Hardware notes

- The computer-side port is the C3's built-in USB serial; opening it
  doesn't reset the C3. Its log goes to UART0 (GPIO21, unconnected).
- The GD32's TX idles at 2.85 V, which the C3 reads as high. The C3's
  3.3 V is fine on the GD32's RX (PA10 tolerates 5 V).
- The meter switches CO2's 5 V off with the meter, so the C3 draws nothing
  from it while the meter is off.
- Transmit power is 5 dBm by default (`LINK_WIFI_MAX_TX_QDBM` in
  `esp32/src/board.h`): on 2026-12-04, at 8.5 dBm and above, joins timed
  out from inside the case. It's a setting saved on the C3:
  `curl -X POST -d '{"qdbm":34}' http://<name>.local/api/txpower` (0.25 dBm
  steps, 8-80) tries the level with two joins and saves it only if both
  work; if the Link ever falls back to setup mode, the saved level goes
  back to 5 dBm. `scripts/link-txsweep.py http://<name>.local` measures
  levels: for each, the C3 joins its network 10 times at that level
  (`/api/txtrial`), logs every attempt, then goes back to the saved level
  by itself, so a bad level can't leave it unreachable.
- `/api/wifilog` keeps the last 48 events, each with the power then in
  use, and the reason for the last restart (`B`; 9 is a brown-out).
- `scripts/link-wiring.py` draws the schematic:
  `python3 scripts/link-wiring.py /tmp/w.svg docs/link-wiring.svg`.

### Where the code is

| What | Where | Tested by |
| --- | --- | --- |
| The meter's side | `lib/app/link.c`, `setreg.c`, `wifipage.c` | `test/test_app` |
| Stream parser | `esp32/lib/linkproto` | `test/test_link_proto` |
| UART sharing | `esp32/lib/mux` | `test/test_link_mux` |
| Backlog and frames | `esp32/lib/ring` | `test/test_link_ring` |
| Installer | `esp32/lib/mupd` | `test/test_link_mupd` (a simulated bootloader) |
| Wi-Fi setup, QR codes | `esp32/lib/wsetup` (+ `lib/qr`, Nayuki, MIT) | `test/test_link_wsetup` |
| Allowlist, JSON | `esp32/lib/linkutil` | `test/test_link_util` |
| Failed allocations, restarting when stuck | `esp32/lib/health` (+ `esp32/src/health.c`) | `test/test_link_health` |
| TLS's own memory | `esp32/lib/tlsarena` (+ `esp32/src/release.c`) | `test/test_link_tlsarena` |
| The clock by NTP: zones, when to set | `esp32/lib/ntpclk` (+ `esp32/src/ntp.c`, `GET`/`POST /api/ntp`) | `test/test_link_ntp` |
| New releases: the manifest, versions, when to check | `esp32/lib/relcheck` (+ `esp32/src/release.c`, `GET`/`POST /api/release`) | `test/test_link_release` |
| One-click updates: what may be installed, size and SHA-256 of a download | `esp32/lib/relcheck` (`rc_may_install`, `rc_dl_*`; SHA-256 in `esp32/lib/mupd`) + `esp32/src/release.c` (`POST /api/release {"install":…}`) | `test/test_link_release`, `test/test_link_mupd`, `scripts/test-web.sh` |
| ESP-IDF glue | `esp32/src` | the bench |
| The page | `esp32/web` | `scripts/test-web.sh` (its layout in headless Chrome, `esp32/web/test/layout.js`, where one is installed; skipped otherwise) |
| The bridge | `scripts/link-bridge.py` | `scripts/test_link_bridge.py` |
| Release images | `scripts/link-release.sh` | its own checks |
| Flash Link | `scripts/openowon-installer.py` | `scripts/test_openowon_installer.py` |

`make check` runs all of these except the ESP-IDF build.
