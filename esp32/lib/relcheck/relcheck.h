/* New releases on GitHub (issue #40): the release manifest each OpenOWON
 * release carries (openowon-release.json, the shared spec in issue #40),
 * read and checked; versions compared; when to check; where a file comes
 * from. Host-tested (test_link_release). The glue, esp32/src/release.c,
 * fetches the manifest over HTTPS and announces; it never installs. */
#ifndef RELCHECK_H
#define RELCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mupd.h"

/* Always the newest release's manifest, without GitHub's API: it redirects
 * to objects.githubusercontent.com. Pre-releases are never "latest". */
#define RC_URL_DEFAULT "https://github.com/halucinatedhex/OpenOWON/releases/latest/download/openowon-release.json"
#define RC_DL_BASE     "https://github.com/halucinatedhex/OpenOWON/releases/download/"

#define RC_BODY_MAX   4096       /* a manifest is smaller: anything this long is refused */
#define RC_URL_MAX    200        /* the developer's manifest URL */
#define RC_NAME_MAX   63
#define RC_VER_MAX    23
#define RC_NOTES_MAX  159
#define RC_METER_MAX  0x40000    /* the Link's meter image partition */
#define RC_LINK_MAX   0x180000   /* an OTA slot */

/* The files the Link can use: "meter" and "link-update". The others
 * (link-full, the installer apps) are for computers and are skipped. */
typedef enum { RC_METER, RC_LINK, RC_NFILES } rc_part_t;

typedef struct {
    bool     ok;                  /* present, and its name, size and sha256 all good */
    char     name[RC_NAME_MAX + 1];
    uint32_t size;
    char     sha256[65];          /* lower-case hex */
} rc_file_t;

typedef struct {
    char      version[RC_VER_MAX + 1];   /* "0.2.2" or "0.2.3-rc1" */
    char      tag[RC_VER_MAX + 1];       /* "v0.2.2": names the release's download folder */
    char      date[11];                  /* "2026-12-12", or "" */
    char      notes[RC_NOTES_MAX + 1];   /* an http(s) URL, or "" */
    rc_file_t file[RC_NFILES];
} rc_manifest_t;

/* Read a manifest (n bytes, not NUL-terminated). false, and why in words,
 * if it isn't one: not JSON, format other than 1, a version or tag that
 * can't be read. A file with a bad name, size or sha256 is left out
 * (file[].ok false) like a missing one; unknown keys are ignored. */
bool rc_parse(const char *json, size_t n, rc_manifest_t *m, char *why, size_t cap);

/* A file name as the spec allows: ^[A-Za-z0-9._-]+$, at most RC_NAME_MAX,
 * and not "." or "..". The only manifest text that goes into a URL (with
 * the tag, checked the same way). */
bool rc_name_ok(const char *s);

/* Versions: x.y.z or x.y.z-rcN, after an optional "OpenOWON-" or "link-"
 * (any case). A release is newer than its own rcs; rcs compare by number. */
typedef struct { uint16_t x, y, z; bool pre; uint16_t rc; } rc_ver_t;
bool rc_ver(const char *s, rc_ver_t *v);
int  rc_ver_cmp(const rc_ver_t *a, const rc_ver_t *b);   /* <0, 0, >0 */
/* latest is newer than ours. Anything unreadable is never older: false. */
bool rc_newer(const char *latest, const char *ours);

/* The meter's version from its *IDN? ("OWON,XDM1241,123,OpenOWON-0.2.1"):
 * the last field, if it is OpenOWON's. false for stock or nothing. */
bool rc_idn_version(const char *idn, char *out, size_t cap);

/* What the manifest offers: newer than the Link (link_ver, "link-0.2.1")
 * and than the meter (its *IDN?), each only if its file is there. */
typedef struct { bool link, meter; } rc_offer_t;
rc_offer_t rc_offer(const rc_manifest_t *m, const char *link_ver, const char *meter_idn);

/* The developer's manifest URL: "" (the default) or http(s)://host...,
 * printable, no quotes, spaces or angle brackets, at most RC_URL_MAX. */
bool rc_url_ok(const char *u);

/* Where a file comes from: for the default manifest ("" or RC_URL_DEFAULT)
 * RC_DL_BASE <tag>/<name>; for a developer's manifest, its directory plus
 * <name> (a test server on the LAN). false if it doesn't fit or the name
 * or tag is bad. */
bool rc_file_url(const char *manifest_url, const char *tag, const char *name, char *out, size_t cap);

/* When to check: only when the person asks, with Check now (issue #51);
 * never at start, on a timer or when the network comes up. A request on a
 * network checks at once if the Link's clock is valid or the manifest is
 * plain http://; HTTPS (TLS) otherwise waits up to RC_CLOCK_WAIT_S for
 * SNTP. Past that, with no network, or during an install, the request
 * fails in words (rc_step_why). Times in s since boot (wrap-safe). */
#define RC_CLOCK_WAIT_S 15u
typedef enum { RC_IDLE, RC_WAIT_CLOCK, RC_CHECK, RC_NO_NET, RC_NO_CLOCK, RC_BUSY } rc_step_t;
typedef struct { bool asked, net, clock, tls, busy; uint32_t asked_at; } rc_sched_t;
rc_step_t rc_step(const rc_sched_t *s, uint32_t now_s);
const char *rc_step_why(rc_step_t st);       /* "" unless the request failed */
/* The manifest URL needs a clock: https://, or "" (the default). */
bool rc_url_tls(const char *u);

/* ---- one-click installs (issue #41) ------------------------------------------
 * A file on its way down from the release: it never takes more than the
 * manifest's size, and is good only if its size and SHA-256 both match at
 * the end. rc_dl_length checks the server's Content-Length (-1 unknown)
 * before anything is written. */
typedef struct { uint32_t size, got; char sha256[65]; bool over; mupd_sha_t sha; } rc_dl_t;
void rc_dl_begin(rc_dl_t *d, const rc_file_t *f);
bool rc_dl_length(const rc_dl_t *d, long content_length, char *why, size_t cap);
bool rc_dl_feed(rc_dl_t *d, const void *b, size_t n);     /* false: more than its size */
bool rc_dl_end(rc_dl_t *d, char *why, size_t cap);

/* May the page's click install part p from m now? Only what rc_offer
 * offers; the meter only while OpenOWON runs on it and after the Link when
 * both are newer. OpenOWON over OpenOWON needs no way back kept
 * (mupd_way_back_gate, issue #75). */
typedef struct {
    bool have;                 /* a manifest from a good check */
    bool busy;                 /* an install, an installer on USB, or a download running */
    bool meter_ours;           /* OpenOWON answering on the meter now */
    bool way_back;             /* stock V4.9.1 kept on the Link */
    const char *link_ver, *meter_idn;
} rc_now_t;
bool rc_may_install(const rc_manifest_t *m, rc_part_t p, const rc_now_t *s, char *why, size_t cap);

#endif
