/* OpenOWON Link on an ESP32-C3 "Super Mini" (docs/link.md for the wiring).
 *
 * Pins avoid the strapping pins (2, 8, 9) and the C3's own USB (18, 19),
 * which carries the console and the first flash.
 */
#ifndef LINK_BOARD_H
#define LINK_BOARD_H

#ifndef LINK_FW_VERSION                 /* a build can name itself: -DLINK_FW_VERSION=\"link-0.2.0-rc6\" */
#define LINK_FW_VERSION     "link-0.2.5-rc1"
#endif

/* The meter's main board (GD32 USART0, PA9/PA10), 3.3 V. Not GPIO21: the
 * C3's boot ROM prints its banner on GPIO21 (U0TXD) at every reset, and
 * that must reach the PC, never the meter's serial input. */
#define PIN_METER_TX        7       /* -> GD32 RX (PA10) */
#define PIN_METER_RX        6       /* <- GD32 TX (PA9) */
#define METER_UART          UART_NUM_1

/* The meter's USB board (CH340): its RX/TX, level to be measured (divider if 5 V).
 * UART0 on its own pins, so the boot banner goes to the PC. */
/* The computer side is the C3's own USB serial port (it replaces the meter's
 * CH340 board). UART0 (GPIO21 TX, GPIO20 RX) carries the C3's log output:
 * unconnected in the meter, a USB-serial adapter reads it on the bench. */

/* Reset wire to CO5 RST (the GD32's NRST): open drain, pulled low to reset,
 * released (high impedance) otherwise. Never driven high. GPIO10 has no
 * strapping role and comes up as a floating input. */
#define PIN_METER_RESET     10

#define LINK_BAUD           115200
#define LINK_SCPI_PORT      5025    /* SCPI over TCP (raw socket): sigrok's tcp-raw, socat for RustyMeter */
/* Transmit power cap, in 0.25 dBm (esp_wifi_set_max_tx_power): 20 = 5 dBm.
 * The ESP32-C3 "Super Mini" has a poorly matched antenna, and at higher
 * power its transmissions don't get through. Measured with our board inside
 * the meter, signal from the router -40 dBm (bench, 2026-12-04): full power,
 * nothing connects; 8.5 dBm, the setup network works but joining a network
 * fails every time; 7 dBm, joins on the second attempt; 5 dBm, joins at the
 * first. Out of the case, 8.5 dBm was enough. Plenty for a meter in the same
 * room as the router; revisit if it lives further away.
 * This is the default: the level is a setting saved on the C3 (POST
 * /api/txpower), and /api/txtrial tries another (scripts/link-txsweep.py). */
#define LINK_WIFI_MAX_TX_QDBM  20

/* The Wi-Fi setup task (wifi.c tick_task): joins, setup mode, the scan
 * before a join. 4 KB left 548 B free at the least on rc8 (issue #59). */
#define LINK_WSETUP_STACK   4608

/* The release check's memory is its own, static (issue #53): its task's
 * stack, and an arena for mbedTLS, the manifest's body and a download's
 * chunk (release.c, tlsarena.h). Taken from the heap while a check ran
 * (#49), TLS's 36 KB left the heap fragmented by whatever a page connecting
 * allocated meanwhile: after two checks no block could hold a third (rc6).
 * Anything the arena can't take spills to the heap, counted in
 * /api/status "tls_arena".
 * Sized to the peak (issue #59): rc8's 40 KB arena had 20,300 B free at
 * the least through a check (github.com, 404), so a check used 19.9 KB,
 * its 4 KB body and the manifest included. A download holds one TLS
 * session at a time (a redirect to another host closes the first before
 * the second opens: esp_http_client_set_url), and at most a 16 KB record
 * (~16.7 KB in the dynamic RX buffer), the session's keys (~2 KB; the
 * peer's certificates go after the handshake) and its 2 KB chunk: ~21 KB.
 * 28 KB leaves 4 KB over either; the 12 KB saved went to the heap. */
#define LINK_RELEASE_STACK  8192          /* the release task: HTTPS on its stack */
#define LINK_TLS_ARENA      (28 * 1024)   /* mbedTLS's buffers, the bundle's checks, the body */
#define LINK_TLS_NEED       (20 * 1024)   /* a download's TLS, in one place, or HTTPS isn't started */

/* The backlog takes the heap left at start-up above BACKLOG_RESERVE
 * (link_alloc_backlog): LINK_HEAP_FLOOR, for sockets, frames, the join
 * (DHCP, mDNS, SNTP), pages, and during a check its HTTP client and
 * esp-tls's context (a few KB: they use the heap, not mbedTLS's calloc).
 * The main task's 8 KB stack comes back on top once app_main returns.
 * rc4 kept 48 KB and the release task's 8 KB for good: 45 KB was left at
 * start, the backlog got nothing and the first reading crashed (issue #49).
 * #49's 72 KB reserve held the check's 48 KB too: now static, above.
 * rc7 kept 24 KB: 30 KB free when idle, 12 KB at the least, and a page
 * reloading during an HTTPS check hung the Link (issue #55). 48 KB keeps
 * the target, 32 KB at the least through checks with reloads, above the
 * transients: Wi-Fi's join and the meter's settings list at start (~6
 * KB), a check's HTTP client and socket (~4 KB), a page reloading (~10 KB:
 * sockets and their TCP send buffers). Its 24 KB more came out of IRAM
 * and Wi-Fi's static RX buffers (sdkconfig.defaults), so the backlog
 * keeps rc7's size or more. rc8 still went down to 21.6 KB free with
 * live view and page loads (issue #59): the 12 KB the TLS arena gave
 * back stays in the heap, here, and the backlog keeps its size. */
#define LINK_HEAP_FLOOR     (60 * 1024)   /* never given to the backlog */
#define BACKLOG_RESERVE     LINK_HEAP_FLOOR
#define BACKLOG_ITEMS       6000    /* at most: ~6 min at 16 readings/s, 96 KB */
#define BACKLOG_MIN         256     /* ~16 s; with the reserve at the floor, rg_items_for never dips into it for these */

#endif
