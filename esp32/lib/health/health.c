/* The Link's health (issue #55): health.h. */
#include "health.h"

#include <stdio.h>
#include <string.h>

/* FNV-1a over everything before the sum. */
static uint32_t sum_of(const hl_rec_t *r)
{
    const uint8_t *p = (const uint8_t *)r;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < offsetof(hl_rec_t, sum); i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

bool hl_valid(const hl_rec_t *r) { return r->magic == HL_MAGIC && r->sum == sum_of(r); }
void hl_seal(hl_rec_t *r) { r->sum = sum_of(r); }

void hl_boot(hl_rec_t *r, bool power_on)
{
    if (power_on || !hl_valid(r)) {
        memset(r, 0, sizeof *r);
        r->magic = HL_MAGIC;
    }
    r->starts++;
    hl_seal(r);
}

/* A name as JSON can carry it without escaping, cut to fit. */
static void name_copy(char *out, size_t cap, const char *s)
{
    size_t n = 0;
    for (; s && *s && n + 1 < cap; s++, n++) {
        char c = *s;
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ' ';
        out[n] = ok ? c : '_';
    }
    out[n] = 0;
}

void hl_alloc_failed(hl_rec_t *r, size_t size, uint32_t caps, const char *fn, const char *task, uint32_t up_s)
{
    r->af_n++;
    r->af_size = (uint32_t)size;
    r->af_caps = caps;
    r->af_start = r->starts;
    r->af_up_s = up_s;
    name_copy(r->af_fn, sizeof r->af_fn, fn);
    name_copy(r->af_task, sizeof r->af_task, task);
    hl_seal(r);
}

void hl_restarting(hl_rec_t *r, hl_why_t why, uint32_t up_s, uint32_t free_b, uint32_t min_b, uint32_t largest)
{
    r->rs_n++;
    r->rs_row++;
    r->rs_why = (uint32_t)why;
    r->rs_start = r->starts;
    r->rs_up_s = up_s;
    r->rs_free = free_b;
    r->rs_min = min_b;
    r->rs_largest = largest;
    hl_seal(r);
}

hl_why_t hl_last_restart(const hl_rec_t *r)
{
    return r->rs_n && r->rs_start + 1 == r->starts ? (hl_why_t)r->rs_why : HL_OK;
}

const char *hl_why_name(hl_why_t w) { return w == HL_WEB ? "web" : w == HL_NET ? "net" : ""; }

size_t hl_json_alloc(const hl_rec_t *r, char *out, size_t cap)
{
    int n = r->af_n == 0 ? snprintf(out, cap, "{\"n\":0}")
          : snprintf(out, cap, "{\"n\":%lu,\"size\":%lu,\"caps\":%lu,\"fn\":\"%s\",\"task\":\"%s\",\"starts_ago\":%lu,\"up_s\":%lu}",
                     (unsigned long)r->af_n, (unsigned long)r->af_size, (unsigned long)r->af_caps, r->af_fn, r->af_task,
                     (unsigned long)(r->starts - r->af_start), (unsigned long)r->af_up_s);
    return n < 0 ? 0 : (size_t)n < cap ? (size_t)n : cap - 1;
}

size_t hl_json_restart(const hl_rec_t *r, hl_why_t held, char *out, size_t cap)
{
    int n = r->rs_n == 0
          ? snprintf(out, cap, "{\"n\":0,\"row\":0,\"held\":\"%s\"}", hl_why_name(held))
          : snprintf(out, cap, "{\"n\":%lu,\"row\":%lu,\"why\":\"%s\",\"starts_ago\":%lu,\"up_s\":%lu,"
                     "\"heap_free\":%lu,\"heap_min\":%lu,\"heap_largest\":%lu,\"held\":\"%s\"}",
                     (unsigned long)r->rs_n, (unsigned long)r->rs_row, hl_why_name((hl_why_t)r->rs_why),
                     (unsigned long)(r->starts - r->rs_start), (unsigned long)r->rs_up_s, (unsigned long)r->rs_free,
                     (unsigned long)r->rs_min, (unsigned long)r->rs_largest, hl_why_name(held));
    return n < 0 ? 0 : (size_t)n < cap ? (size_t)n : cap - 1;
}

void hl_live_init(hl_live_t *l, uint32_t now)
{
    l->web_at = l->net_at = l->good_since = now;
    l->held = HL_OK;
}

hl_why_t hl_live_step(hl_live_t *l, hl_rec_t *r, const hl_in_t *in)
{
    uint32_t t = in->now;
    if (in->busy) {                             /* never now; and from the end of it, a fresh start */
        l->web_at = l->net_at = t;
        return HL_OK;
    }
    if (in->web) l->web_at = t;
    if (in->net) l->net_at = t;
    hl_why_t why = t - l->web_at > HL_WEB_MS ? HL_WEB : t - l->net_at > HL_NET_MS ? HL_NET : HL_OK;
    if (why == HL_OK) {
        l->held = HL_OK;
        if (r->rs_row && t - l->good_since >= HL_GOOD_MS) {
            r->rs_row = 0;
            hl_seal(r);
        }
        return HL_OK;
    }
    l->good_since = t;
    if (r->rs_row >= HL_ROW_MAX) {
        l->held = why;
        return HL_OK;
    }
    return why;
}
