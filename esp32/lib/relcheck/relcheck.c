/* New releases on GitHub: the manifest, versions, when (relcheck.h). */
#include "relcheck.h"

#include "mupd.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* ---- JSON, just enough: a walk over one object's members, depth-aware,
 * so a "version" inside something else is never the release's. ---------- */

#define DEPTH_MAX 8

typedef struct { const char *p, *e; } cur_t;

static void ws(cur_t *c) { while (c->p < c->e && (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r')) c->p++; }

/* A string at c->p, into out (NULL: skip). Escapes \" \\ \/ only are kept;
 * any other escape still skips, but *plain is false. false if malformed. */
static bool str(cur_t *c, char *out, size_t cap, bool *plain)
{
    size_t n = 0;
    bool ok = true;
    if (c->p >= c->e || *c->p != '"') return false;
    for (c->p++; c->p < c->e && *c->p != '"'; c->p++) {
        char ch = *c->p;
        if ((unsigned char)ch < 0x20) return false;
        if (ch == '\\') {
            if (++c->p >= c->e) return false;
            ch = *c->p;
            if (ch == 'u') {
                for (int i = 0; i < 4; i++) if (++c->p >= c->e || !isxdigit((unsigned char)*c->p)) return false;
                ok = false;
                continue;
            }
            if (!strchr("\"\\/bfnrt", ch)) return false;
            if (ch != '"' && ch != '\\' && ch != '/') { ok = false; continue; }
        }
        if (out) { if (n + 1 < cap) out[n++] = ch; else ok = false; }
    }
    if (c->p >= c->e) return false;
    c->p++;
    if (out && cap) out[n] = 0;
    if (plain) *plain = ok;
    return true;
}

static bool value(cur_t *c, int depth);

static bool lit(cur_t *c, const char *w)
{
    size_t n = strlen(w);
    if ((size_t)(c->e - c->p) < n || memcmp(c->p, w, n)) return false;
    c->p += n;
    return true;
}

static bool number(cur_t *c)
{
    const char *s = c->p;
    if (c->p < c->e && *c->p == '-') c->p++;
    while (c->p < c->e && (isdigit((unsigned char)*c->p) || strchr(".eE+-", *c->p))) c->p++;
    return c->p > s && isdigit((unsigned char)c->p[-1]);
}

/* Call fn for each member of the object at c->p (value at c->p when called;
 * fn reads it or leaves it, and the walk skips whatever is left of it). */
typedef void (*member_fn)(void *ctx, const char *key, cur_t at);

static bool object(cur_t *c, int depth, member_fn fn, void *ctx)
{
    if (depth > DEPTH_MAX || c->p >= c->e || *c->p != '{') return false;
    c->p++;
    ws(c);
    if (c->p < c->e && *c->p == '}') { c->p++; return true; }
    for (;;) {
        char key[24];
        bool plain = true;
        ws(c);
        if (!str(c, key, sizeof key, &plain)) return false;
        ws(c);
        if (c->p >= c->e || *c->p != ':') return false;
        c->p++;
        ws(c);
        if (fn && plain) fn(ctx, key, *c);
        if (!value(c, depth + 1)) return false;
        ws(c);
        if (c->p < c->e && *c->p == ',') { c->p++; continue; }
        if (c->p < c->e && *c->p == '}') { c->p++; return true; }
        return false;
    }
}

static bool value(cur_t *c, int depth)
{
    if (depth > DEPTH_MAX || c->p >= c->e) return false;
    switch (*c->p) {
    case '{': return object(c, depth, NULL, NULL);
    case '"': return str(c, NULL, 0, NULL);
    case 't': return lit(c, "true");
    case 'f': return lit(c, "false");
    case 'n': return lit(c, "null");
    case '[':
        c->p++;
        ws(c);
        if (c->p < c->e && *c->p == ']') { c->p++; return true; }
        for (;;) {
            ws(c);
            if (!value(c, depth + 1)) return false;
            ws(c);
            if (c->p < c->e && *c->p == ',') { c->p++; continue; }
            if (c->p < c->e && *c->p == ']') { c->p++; return true; }
            return false;
        }
    default: return number(c);
    }
}

/* A string value, plain (no \u or control escapes) and fitting: else "". */
static bool get_str(cur_t at, char *out, size_t cap)
{
    bool plain = false;
    if (!str(&at, out, cap, &plain) || !plain) { out[0] = 0; return false; }
    return true;
}

/* A whole non-negative integer up to 10 digits; -1 if not that. */
static long long get_uint(cur_t at)
{
    long long v = 0;
    int k = 0;
    for (; at.p < at.e && isdigit((unsigned char)*at.p); at.p++, k++) v = v * 10 + (*at.p - '0');
    if (!k || k > 10 || (at.p < at.e && strchr(".eE+-", *at.p))) return -1;
    return v;
}

/* ---- the manifest ---------------------------------------------------------- */

bool rc_name_ok(const char *s)
{
    size_t n = s ? strlen(s) : 0;
    if (!n || n > RC_NAME_MAX || !strcmp(s, ".") || !strcmp(s, "..")) return false;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '.' && *s != '_' && *s != '-') return false;
    return true;
}

typedef struct { rc_file_t *f; uint32_t max; bool name, size, sha; } file_ctx_t;

static void file_member(void *ctx, const char *key, cur_t at)
{
    file_ctx_t *x = ctx;
    if (!strcmp(key, "name")) x->name = get_str(at, x->f->name, sizeof x->f->name) && rc_name_ok(x->f->name);
    else if (!strcmp(key, "size")) {
        long long v = get_uint(at);
        x->size = v > 0 && v <= (long long)x->max;
        x->f->size = x->size ? (uint32_t)v : 0;
    } else if (!strcmp(key, "sha256")) {
        char h[66];
        x->sha = get_str(at, h, sizeof h) && strlen(h) == 64;
        for (int i = 0; x->sha && i < 64; i++) {
            if (!isxdigit((unsigned char)h[i])) x->sha = false;
            x->f->sha256[i] = (char)tolower((unsigned char)h[i]);
        }
        x->f->sha256[x->sha ? 64 : 0] = 0;
    }
}

static void files_member(void *ctx, const char *key, cur_t at)
{
    rc_manifest_t *m = ctx;
    int i = !strcmp(key, "meter") ? RC_METER : !strcmp(key, "link-update") ? RC_LINK : -1;
    if (i < 0) return;
    rc_file_t *f = &m->file[i];
    memset(f, 0, sizeof *f);
    file_ctx_t x = { f, i == RC_METER ? RC_METER_MAX : RC_LINK_MAX, false, false, false };
    if (object(&at, 2, file_member, &x)) f->ok = x.name && x.size && x.sha;
    if (!f->ok) memset(f, 0, sizeof *f);
}

typedef struct { rc_manifest_t *m; long long format; bool version, tag; } top_ctx_t;

static void top_member(void *ctx, const char *key, cur_t at)
{
    top_ctx_t *x = ctx;
    rc_manifest_t *m = x->m;
    if (!strcmp(key, "format")) x->format = get_uint(at);
    else if (!strcmp(key, "version")) {
        rc_ver_t v;
        x->version = get_str(at, m->version, sizeof m->version) && rc_ver(m->version, &v);
    } else if (!strcmp(key, "tag")) x->tag = get_str(at, m->tag, sizeof m->tag) && rc_name_ok(m->tag);
    else if (!strcmp(key, "notes")) {
        if (!get_str(at, m->notes, sizeof m->notes) || !m->notes[0] || !rc_url_ok(m->notes)) m->notes[0] = 0;
    } else if (!strcmp(key, "date")) {
        if (!get_str(at, m->date, sizeof m->date) || strspn(m->date, "0123456789-") != strlen(m->date)) m->date[0] = 0;
    } else if (!strcmp(key, "files")) {
        object(&at, 1, files_member, m);         /* malformed: the walk refuses it anyway */
    }
}

bool rc_parse(const char *json, size_t n, rc_manifest_t *m, char *why, size_t cap)
{
    memset(m, 0, sizeof *m);
    const char *w = NULL;
    top_ctx_t x = { m, -1, false, false };
    cur_t c = { json, json + n };
    if (!json || n >= RC_BODY_MAX) w = "too long for a release manifest";
    else {
        ws(&c);
        if (!object(&c, 0, top_member, &x)) w = "not a release manifest (not JSON)";
        else if (ws(&c), c.p != c.e) w = "not a release manifest (something after it)";
        else if (x.format != 1) w = "a manifest format this Link doesn't read: update the Link by hand";
        else if (!x.version) w = "the manifest's version can't be read";
        else if (!x.tag) w = "the manifest's tag can't be read";
    }
    if (w) {
        memset(m, 0, sizeof *m);
        snprintf(why, cap, "%s", w);
        return false;
    }
    if (cap) why[0] = 0;
    return true;
}

/* ---- versions ---------------------------------------------------------------- */

static bool prefix(const char *s, const char *p)    /* case-blind */
{
    for (; *p; s++, p++) if (tolower((unsigned char)*s) != *p) return false;
    return true;
}

static const char *num16(const char *s, uint16_t *v)
{
    unsigned long n = 0;
    int k = 0;
    for (; isdigit((unsigned char)*s); s++, k++) { n = n * 10 + (unsigned long)(*s - '0'); if (k > 5) return NULL; }
    if (!k || n > 65535) return NULL;
    *v = (uint16_t)n;
    return s;
}

bool rc_ver(const char *s, rc_ver_t *v)
{
    if (!s) return false;
    if (prefix(s, "openowon-")) s += 9;
    else if (prefix(s, "link-")) s += 5;
    memset(v, 0, sizeof *v);
    if (!(s = num16(s, &v->x)) || *s++ != '.' || !(s = num16(s, &v->y)) || *s++ != '.' || !(s = num16(s, &v->z))) return false;
    if (!*s) return true;
    if (strncmp(s, "-rc", 3) || !(s = num16(s + 3, &v->rc))) return false;
    v->pre = true;
    return !*s;
}

int rc_ver_cmp(const rc_ver_t *a, const rc_ver_t *b)
{
    if (a->x != b->x) return a->x < b->x ? -1 : 1;
    if (a->y != b->y) return a->y < b->y ? -1 : 1;
    if (a->z != b->z) return a->z < b->z ? -1 : 1;
    if (a->pre != b->pre) return a->pre ? -1 : 1;  /* the release beats its rcs */
    return a->rc == b->rc ? 0 : a->rc < b->rc ? -1 : 1;
}

bool rc_newer(const char *latest, const char *ours)
{
    rc_ver_t a, b;
    return rc_ver(latest, &a) && rc_ver(ours, &b) && rc_ver_cmp(&a, &b) > 0;
}

bool rc_idn_version(const char *idn, char *out, size_t cap)
{
    if (cap) out[0] = 0;
    if (!idn) return false;
    const char *f = strrchr(idn, ',');
    f = f ? f + 1 : idn;
    size_t n = strcspn(f, "\r\n ");
    if (!prefix(f, "openowon-") || n >= cap) return false;
    memcpy(out, f, n);
    out[n] = 0;
    return true;
}

rc_offer_t rc_offer(const rc_manifest_t *m, const char *link_ver, const char *meter_idn)
{
    char mv[RC_VER_MAX + 12];
    rc_offer_t o = { false, false };
    o.link = m->file[RC_LINK].ok && rc_newer(m->version, link_ver);
    o.meter = m->file[RC_METER].ok && rc_idn_version(meter_idn, mv, sizeof mv) && rc_newer(m->version, mv);
    return o;
}

/* ---- where from, and when ---------------------------------------------------------- */

bool rc_url_ok(const char *u)
{
    if (!u) return false;
    if (!*u) return true;
    size_t n = strlen(u), h;
    if (n > RC_URL_MAX) return false;
    if (!strncmp(u, "https://", 8)) h = 8;
    else if (!strncmp(u, "http://", 7)) h = 7;
    else return false;
    if (!u[h] || u[h] == '/') return false;      /* a host */
    for (; *u; u++) if ((unsigned char)*u <= 0x20 || (unsigned char)*u >= 0x7f || strchr("\"'<>\\`", *u)) return false;
    return true;
}

bool rc_file_url(const char *murl, const char *tag, const char *name, char *out, size_t cap)
{
    int n;
    if (!rc_name_ok(name) || !rc_url_ok(murl)) return false;
    if (!murl[0] || !strcmp(murl, RC_URL_DEFAULT)) {
        if (!rc_name_ok(tag)) return false;
        n = snprintf(out, cap, "%s%s/%s", RC_DL_BASE, tag, name);
    } else {
        size_t h = strncmp(murl, "https://", 8) ? 7 : 8;
        size_t q = strcspn(murl, "?#");
        const char *slash = NULL;
        for (const char *p = murl + h; p < murl + q; p++) if (*p == '/') slash = p;
        size_t dir = slash ? (size_t)(slash - murl) : q;     /* up to, not including, the last '/' */
        n = snprintf(out, cap, "%.*s/%s", (int)dir, murl, name);
    }
    return n > 0 && (size_t)n < cap;
}

rc_step_t rc_step(const rc_sched_t *s, uint32_t now_s)
{
    if (!s->asked) return RC_IDLE;
    if (!s->net) return RC_NO_NET;
    if (s->busy) return RC_BUSY;
    if (s->clock || !s->tls) return RC_CHECK;
    return now_s - s->asked_at < RC_CLOCK_WAIT_S ? RC_WAIT_CLOCK : RC_NO_CLOCK;
}

const char *rc_step_why(rc_step_t st)
{
    return st == RC_NO_NET ? "the Link isn't joined to a network"
         : st == RC_NO_CLOCK ? "couldn't set the Link's clock by NTP, which HTTPS needs"
         : st == RC_BUSY ? "an install is running: check again after it" : "";
}

bool rc_url_tls(const char *u)
{
    return !u[0] || !strncmp(u, "https://", 8);
}

/* ---- one-click installs (issue #41) ------------------------------------------- */

void rc_dl_begin(rc_dl_t *d, const rc_file_t *f)
{
    memset(d, 0, sizeof *d);
    d->size = f->size;
    memcpy(d->sha256, f->sha256, sizeof d->sha256);
    d->sha256[64] = 0;
    mupd_sha_init(&d->sha);
}

bool rc_dl_length(const rc_dl_t *d, long content_length, char *why, size_t cap)
{
    if (content_length < 0 || (unsigned long)content_length == d->size) return true;
    snprintf(why, cap, "the server's file is %ld bytes, the release says %lu", content_length, (unsigned long)d->size);
    return false;
}

bool rc_dl_feed(rc_dl_t *d, const void *b, size_t n)
{
    if (d->over || n > d->size - d->got) { d->over = true; return false; }
    mupd_sha_update(&d->sha, b, n);
    d->got += (uint32_t)n;
    return true;
}

bool rc_dl_end(rc_dl_t *d, char *why, size_t cap)
{
    if (d->over) { snprintf(why, cap, "the file is longer than the release says (%lu bytes)", (unsigned long)d->size); return false; }
    if (d->got != d->size) {
        snprintf(why, cap, "the download stopped at %lu of %lu bytes", (unsigned long)d->got, (unsigned long)d->size);
        return false;
    }
    uint8_t h[32];
    char hex[65];
    mupd_sha_final(&d->sha, h);
    for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", h[i]);
    if (strcmp(hex, d->sha256)) { snprintf(why, cap, "the file's SHA-256 doesn't match the release's: not used"); return false; }
    return true;
}

bool rc_may_install(const rc_manifest_t *m, rc_part_t p, const rc_now_t *s, char *why, size_t cap)
{
    const char *no = NULL;
    rc_offer_t o = s->have ? rc_offer(m, s->link_ver, s->meter_idn) : (rc_offer_t){ false, false };
    if (!s->have) no = "no release known yet: check first";
    else if (p != RC_LINK && p != RC_METER) no = "nothing to install";
    else if (s->busy) no = "an install is running (here or over USB)";
    else if (!m->file[p].ok) no = "this release has no file for it";
    else if (p == RC_LINK) no = o.link ? NULL : "the Link already runs this version or newer";
    else if (!s->meter_ours) no = "the meter isn't running OpenOWON now (switch it on)";
    else if (!o.meter) no = "the meter already runs this version or newer";
    else if (o.link) no = "update the Link first, then the meter";
    if (no) { snprintf(why, cap, "%s", no); return false; }
    /* OpenOWON answering (checked above): no way back needed (#75) */
    return p == RC_LINK || mupd_way_back_gate(MUPD_METER_OURS, false, s->way_back, why, cap);
}
