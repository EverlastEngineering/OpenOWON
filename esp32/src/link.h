/* The pieces of the OpenOWON Link firmware and how they talk.
 *
 * One task (link.c) owns both UARTs: it feeds the meter's bytes through
 * linkproto (records) and mux (replies, USB passthrough), or to the updater
 * while it owns the line, and runs every tick. The web server (web.c) and
 * Wi-Fi (wifi.c) post requests to it through link_post(); it broadcasts to
 * the pages through web_broadcast_*().
 */
#ifndef LINK_LINK_H
#define LINK_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "health.h"
#include "linkutil.h"
#include "relcheck.h"
#include "ring.h"
#include "wsetup.h"

/* ---- link.c: the meter -------------------------------------------------- */

typedef enum { METER_NONE, METER_PROBING, METER_OURS, METER_STOCK } meter_kind_t;

typedef enum {
    REQ_CMD,          /* a SCPI line from a page (allowlisted), reply broadcast with id */
    REQ_QUERY,        /* a SCPI query for an HTTP handler: the reply lands in the query box (ticket) */
    REQ_INSTALL,      /* install: source in arg (0 uploaded, 1 stock), entry in arg2 (0 auto, 1 wire) */
    REQ_WIFI_STATUS,  /* re-send SYST:LINK:WIFI and the QR codes */
    REQ_TCP,          /* a SCPI line from the SCPI port (allowlisted): reply in the TCP box (ticket) */
} req_kind_t;

typedef struct {
    req_kind_t kind;
    int        id, arg, arg2;
    char       line[384];
    uint32_t   ticket;       /* REQ_QUERY */
} link_req_t;

void         link_start(void);
/* After Wi-Fi and the web server: the backlog gets the RAM that is left
 * (board.h, BACKLOG_RESERVE); link_backlog_items says how much (0: off). */
void         link_alloc_backlog(void);
uint32_t     link_backlog_items(void);
bool         link_post(const link_req_t *r);
/* A query for an HTTP handler: 0 if refused, else a ticket to poll with
 * link_query_result (1 done, 0 waiting, -1 lost or timed out). Nothing
 * points into the caller's stack, so giving up early is safe. */
uint32_t     link_query(const char *scpi);
int          link_query_result(uint32_t ticket, char *out, size_t cap);
/* An install running, or an installer on USB: no uploads, no installs, no OTA. */
bool         link_busy(void);
meter_kind_t link_meter(void);
/* Snapshots, for the web server's task only: each good until its next call. */
const char  *link_idn(void);
const char  *link_state_raw(void);
const char  *link_disp_json(void);
/* The meter's settings list, copied into out (the web server's scratch:
 * no heap, issue #55); false if none. */
bool         link_settings_copy(char *out, size_t cap);
void         link_backlog(void (*send)(void *ctx, const uint8_t *frame, size_t n), void *ctx);
bool         link_usb_busy(void);
/* The SCPI port (tcp.c): a line from its client. 0 if refused (not on the
 * allowlist), else a ticket; *query says whether a reply will come, to poll
 * with link_tcp_result (1 done, 0 waiting, -1 refused or timed out: no
 * OpenOWON on the meter, an install running, or no answer). */
uint32_t     link_tcp_send(const char *line, bool *query);
int          link_tcp_result(uint32_t ticket, char *out, size_t cap);
/* The updater's progress, as JSON for the page. */
void         link_update_json(char *out, size_t cap);
void         link_set_reset_pin(void);

/* ---- wifi.c --------------------------------------------------------------- */

void        wifi_start(void);
void        wifi_page_active(void);
/* The last Wi-Fi events as JSON (/api/wifilog); returns the length. */
size_t      wifi_log_json(char *out, size_t cap);
/* Transmit power, 0.25 dBm: {"qdbm":saved,"now":in use,"trial":bool,
 * "trying":level to save or -1}. set tries the level (two joins) and saves
 * it only if both work (returns the clamped level, -1 if it can't start);
 * a trial joins the saved network n times at qdbm and goes back (false: not
 * connected, setup mode, a join or a trial already running). Setup mode
 * puts the saved level back to the default. */
void        wifi_txpower_json(char *out, size_t cap);
int         wifi_txpower_set(int qdbm);
bool        wifi_txtrial(int qdbm, int n);
/* A network is up (joined, or the setup network), or none is wanted (the
 * radio off by the meter's setting, a join or a power trial running): the
 * health check's "net" (issue #55). Lock-free: an esp_timer reads it. */
bool        wifi_net_ok(void);
/* Join a network from the setup page (async); result in wifi_json(). */
bool        wifi_join(const char *ssid, const char *pass, const char *name);
void        wifi_forget(const char *ssid);
void        wifi_order(int from, int to);
int         wifi_scan_json(char *out, size_t cap);
void        wifi_json(char *out, size_t cap);
void        wifi_setup_request(void);
void        wifi_radio(bool on);
/* For SYST:LINK:WIFI: state, ssid, node, ip, rssi, setup ssid, setup password. */
void        wifi_report(char *state, char *ssid, char *node, char *ip, int *rssi, char *ap_ssid, char *ap_pass);
const char *wifi_node(void);

/* ---- web.c ---------------------------------------------------------------- */

void web_start(void);
/* The health check's probe (issue #55): the link task sends one every few
 * seconds (web_probe, never during an install); the server runs it on its
 * own task, and web_probe_at says when it last did (ms). */
void     web_probe(uint32_t now_ms);
uint32_t web_probe_at(void);
/* An image or a Link update being uploaded to the server. */
bool     web_busy(void);

/* ---- tcp.c: SCPI over TCP, port LINK_SCPI_PORT, one client at a time ------ */

void tcp_start(void);
void web_broadcast_text(const char *json);
void web_broadcast_bin(const uint8_t *b, size_t n);

/* ---- ntp.c: the meter's clock by NTP (issue #20) --------------------------- */

void ntp_start(void);
/* The station joined (got an address) or left: SNTP runs only while joined. */
void ntp_net(bool up);
/* The settings (page): false and why if refused; "" server is the default. */
bool ntp_set(bool on, const char *server, const char *tz, char *why, size_t cap);
void ntp_json(char *out, size_t cap);
/* On and synced: the Link keeps the meter's clock, the page leaves it be. */
bool ntp_active(void);
/* The link task: OpenOWON claimed (set its clock again); every pass, the
 * two commands when due (true), and ntp_meter_sent once they're queued. */
void ntp_meter_claimed(void);
bool ntp_meter_due(char *time_cmd, char *date_cmd, size_t cap);
void ntp_meter_sent(void);
/* A Check now needs the C3's own clock (HTTPS: release.c, issue #51): SNTP
 * runs while joined, even with the meter's clock setting off, until the
 * check is done (false). The setting still governs the meter. */
void ntp_need(bool need);

/* ---- release.c: new releases on GitHub (issue #40) -------------------------- */

void release_start(void);
/* The station joined or left (wifi.c, beside ntp_net). */
void release_net(bool up);
/* The page's POST /api/release: check now (the only way a check starts,
 * issue #51), the developer's manifest URL (NULL unchanged, "" the default;
 * a new one forgets the last result). false and why if refused. */
bool release_set(int check_now, const char *url, char *why, size_t cap);
/* GET /api/release: {"url","default","net","clock","checking","pending"
 * (a Check now not yet answered: waiting for the clock, or checking),
 * "checked_s" (-1 not since the Link started),"error","latest","tag","date","notes",
 * "files":{"meter","link"},"newer":{"link","meter"},"link_ver","meter_ver"}. */
void release_json(char *out, size_t cap);
/* The last good manifest and the URL it came from (for installs, issue #41;
 * a file's URL is rc_file_url(url, m->tag, name)). false if none yet. */
bool release_latest(rc_manifest_t *m, char *url, size_t cap);
/* One click on the page (issue #41): fetch the release's file for part and
 * install it (the Link: spare OTA slot, then restart; the meter: its image
 * partition, then the usual install). false and why if refused
 * (rc_may_install). Progress in release_json's "job". */
bool release_install(rc_part_t part, char *why, size_t cap);
/* A download (or the restart after one) running: no uploads, installs or OTA. */
bool release_busy(void);
/* Rollback: the server is up (web.c) and the Wi-Fi is up (joined, or the
 * setup network): with both, a new Link marks itself valid. */
#define APP_OK_WEB 1u
#define APP_OK_NET 2u
void release_app_ok(unsigned what);
/* The running slot's state (/api/status "boot_state"): "pending" (a
 * rollback bootloader, a new firmware's first start), "new" (the same under
 * an older bootloader), each until marked valid; "valid", "undefined". */
const char *release_boot_state(void);
/* /api/status "tls_arena" (issue #53): {"size" (bytes it can give, at
 * start),"free","min" (the least free since start, Wi-Fi's supplicant
 * included),"largest","spills" (allocations it couldn't take, from the
 * heap instead),"spill_max","check_min" (the least free during any check
 * or download since start, -1 before the first; issue #55),"check_last"
 * (during the last one)}. */
void release_tls_json(char *out, size_t cap);

/* ---- health.c: failed allocations, and restarting a stuck Link (issue #55) ---- */

/* First thing at start: the record kept across a restart, the hook. */
void     health_start(void);
/* Once the web server and Wi-Fi are up: the check, once a second. */
void     health_run(void);
/* The start before this one ended in a restart by the check: why (HL_OK: no). */
hl_why_t health_last_restart(void);
/* /api/status "alloc_fail" and "stuck" (health.h), and "stacks". */
void     health_json(char *alloc, size_t acap, char *stuck, size_t scap);
void     health_stacks_json(char *out, size_t cap);

/* ---- store.c: NVS ---------------------------------------------------------- */

void store_init(void);
bool store_get_str(const char *key, char *out, size_t cap);
void store_set_str(const char *key, const char *v);
bool store_get_blob(const char *key, void *out, size_t len);
void store_set_blob(const char *key, const void *v, size_t len);

/* ---- update.c: the image partitions --------------------------------------- */

/* Write a received image (chunk by chunk); finish checks it. */
bool update_begin(int which, size_t total);       /* which: 0 uploaded image, 1 stock way back */
bool update_write(int which, const uint8_t *b, size_t n);
bool update_finish(int which, bool restore, char *why, size_t cap);
/* Forget a stored image (its header erased): never installable. */
void update_discard(int which);
/* The stored image (mapped flash), or NULL. */
const uint8_t *update_image(int which, size_t *len, bool *restore);
bool update_way_back_ok(void);
/* May the stored image `source` (0 uploaded, 1 the way back) go on now,
 * with the meter as `meter`? OpenOWON over OpenOWON needs no way back;
 * from stock, an unknown meter, or a restore it does (mupd_way_back_gate,
 * issue #75). false with the reason in why. */
bool update_may_install(int source, meter_kind_t meter, char *why, size_t cap);

#endif
