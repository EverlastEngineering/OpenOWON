/* The Link's health (issue #55). On rc7 a page reloading during an HTTPS
 * check hung the Link: no HTTP answer, the page never reconnected, and
 * only a power cycle brought it back. Two things here, both portable and
 * host-tested (test/test_link_health):
 *
 * The record, kept in RTC memory that a restart leaves alone (health.c):
 * allocations that failed (how many, the last one's size, caps, heap
 * function and task) and the restarts below, with why and the heap then.
 * A power-on, or a record whose sum doesn't match, starts it afresh.
 *
 * When to restart: the web server hasn't answered its probe for
 * HL_WEB_MS, or there has been no network at all (not joined and no setup
 * network) for HL_NET_MS. Never while busy (a Link or meter install, a
 * download, an upload), and the clocks start again after one. No loop:
 * after HL_ROW_MAX restarts in a row it holds instead (stays up, says
 * why), until it has been well for HL_GOOD_MS or is power-cycled.
 */
#ifndef HEALTH_H
#define HEALTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HL_MAGIC     0x4F484C31u  /* "OHL1" */
#define HL_WEB_MS     60000u      /* the web server silent (the issue: over 60 s) */
#define HL_NET_MS    180000u      /* no network: the fallback machine gives a drop 120 s, then the setup network */
#define HL_ROW_MAX        2u      /* restarts in a row, then hold */
#define HL_GOOD_MS   600000u      /* well for 10 min: the row starts again */

typedef enum { HL_OK = 0, HL_WEB = 1, HL_NET = 2 } hl_why_t;

typedef struct {
    uint32_t magic;
    uint32_t starts;                            /* since power-on, this one included */
    uint32_t af_n, af_size, af_caps;            /* failed allocations since power-on; the last one's */
    uint32_t af_start, af_up_s;                 /* ... in which start, at what uptime */
    char     af_fn[28], af_task[16];
    uint32_t rs_n, rs_row, rs_why;              /* restarts by the check since power-on; in a row; the last one's */
    uint32_t rs_start, rs_up_s, rs_free, rs_min, rs_largest;
    uint32_t sum;
} hl_rec_t;

bool     hl_valid(const hl_rec_t *r);
void     hl_seal(hl_rec_t *r);
/* At each start: kept if valid and not a power-on, else cleared; counted. */
void     hl_boot(hl_rec_t *r, bool power_on);
void     hl_alloc_failed(hl_rec_t *r, size_t size, uint32_t caps, const char *fn, const char *task, uint32_t up_s);
/* About to restart: why, and the heap then (free, least since start, largest block). */
void     hl_restarting(hl_rec_t *r, hl_why_t why, uint32_t up_s, uint32_t free_b, uint32_t min_b, uint32_t largest);
/* Did the start before this one end in a restart by the check? Its why, or HL_OK. */
hl_why_t hl_last_restart(const hl_rec_t *r);
const char *hl_why_name(hl_why_t w);           /* "", "web", "net" */
/* /api/status "alloc_fail": {"n"} or {"n","size","caps","fn","task","starts_ago","up_s"}. */
size_t   hl_json_alloc(const hl_rec_t *r, char *out, size_t cap);
/* /api/status "stuck": {"n","row",["why","starts_ago","up_s","heap_free","heap_min","heap_largest",]"held"}. */
size_t   hl_json_restart(const hl_rec_t *r, hl_why_t held, char *out, size_t cap);

typedef struct {
    uint32_t web_at, net_at, good_since;        /* ms: last seen well */
    hl_why_t held;                              /* stuck, but HL_ROW_MAX already: not restarting */
} hl_live_t;

typedef struct {
    uint32_t now;                               /* ms since start */
    bool     web;                               /* the server answered its probe since the last step */
    bool     net;                               /* joined, the setup network up, or no network wanted (radio off, a join or trial) */
    bool     busy;                              /* an install, a download, an upload */
} hl_in_t;

void     hl_live_init(hl_live_t *l, uint32_t now);
/* Once a second or so: HL_OK, or restart now (record it with hl_restarting first). */
hl_why_t hl_live_step(hl_live_t *l, hl_rec_t *r, const hl_in_t *in);

#endif
