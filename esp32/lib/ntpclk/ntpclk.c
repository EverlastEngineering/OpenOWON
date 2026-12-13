/* The meter's clock by NTP: settings and decisions (ntpclk.h). */
#include "ntpclk.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* digits in lo..hi, at most n of them; NULL if not */
static const char *num(const char *s, long lo, long hi, int n)
{
    long v = 0;
    int k = 0;
    for (; k < n && isdigit((unsigned char)*s); k++, s++) v = v * 10 + (*s - '0');
    return k && v >= lo && v <= hi ? s : NULL;
}

/* ---- POSIX TZ: std offset [dst [offset] [,rule,rule]] ---------------------- */

static const char *p_name(const char *s)
{
    const char *e = s;
    if (*s == '<') {
        for (e++; isalnum((unsigned char)*e) || *e == '+' || *e == '-'; e++) {}
        return *e == '>' && e - s - 1 >= 3 ? e + 1 : NULL;
    }
    while (isalpha((unsigned char)*e)) e++;
    return e - s >= 3 ? e : NULL;
}

static const char *p_time(const char *s, long maxh)   /* [+-]hh[:mm[:ss]] */
{
    if (*s == '+' || *s == '-') s++;
    s = num(s, 0, maxh, 3);
    for (int i = 0; s && i < 2 && *s == ':'; i++) s = num(s + 1, 0, 59, 2);
    return s;
}

static const char *p_rule(const char *s)              /* Mm.w.d | Jn | n, then [/time] */
{
    if (*s == 'M') {
        s = num(s + 1, 1, 12, 2);
        if (s && *s == '.') s = num(s + 1, 1, 5, 1); else s = NULL;
        if (s && *s == '.') s = num(s + 1, 0, 6, 1); else s = NULL;
    } else if (*s == 'J') {
        s = num(s + 1, 1, 365, 3);
    } else {
        s = num(s, 0, 365, 3);
    }
    if (s && *s == '/') s = p_time(s + 1, 167);
    return s;
}

static bool posix_ok(const char *s)
{
    if (!(s = p_name(s)) || !(s = p_time(s, 24))) return false;
    if (!*s) return true;
    if (!(s = p_name(s))) return false;
    if (*s && *s != ',' && !(s = p_time(s, 24))) return false;
    if (!*s) return true;
    if (*s != ',' || !(s = p_rule(s + 1)) || *s != ',' || !(s = p_rule(s + 1))) return false;
    return !*s;
}

static bool prefix(const char *s, const char *p)    /* case-blind */
{
    for (; *p; s++, p++) if (toupper((unsigned char)*s) != *p) return false;
    return true;
}

/* [UTC|GMT] sign hh[[:]mm], minutes east: 1 read, 0 not this shape (maybe
 * POSIX), -1 this shape but out of range ("UTC+15" is not read as POSIX). */
static int offset(const char *s, int *east)
{
    if (prefix(s, "UTC") || prefix(s, "GMT")) s += 3;
    if (*s != '+' && *s != '-') return 0;
    if (!s[1] || strspn(s + 1, "0123456789:") != strlen(s + 1)) return 0;
    int sign = *s++ == '-' ? -1 : 1;
    const char *e = num(s, 0, 99, 2);
    if (!e) return -1;
    int h = 0, m = 0;
    for (const char *p = s; p < e; p++) h = h * 10 + (*p - '0');
    if (*e == ':') e++;
    if (*e) {
        const char *f = num(e, 0, 59, 2);
        if (!f || f - e != 2 || *f) return -1;
        m = (e[0] - '0') * 10 + (e[1] - '0');
    }
    *east = sign * (h * 60 + m);
    return *east <= 14 * 60 && *east >= -12 * 60 ? 1 : -1;
}

bool nc_tz(const char *in, char *posix, size_t cap)
{
    char s[NC_TZ_MAX + 2];
    while (isspace((unsigned char)*in)) in++;
    size_t n = strlen(in);
    while (n && isspace((unsigned char)in[n - 1])) n--;
    snprintf(posix, cap, "UTC0");
    if (n > NC_TZ_MAX) return false;
    memcpy(s, in, n);
    s[n] = 0;
    if (!n || ((n == 3 && (prefix(s, "UTC") || prefix(s, "GMT"))) || (n == 1 && prefix(s, "Z")))) return true;
    int e = 0, k = offset(s, &e);
    if (k < 0) return false;
    if (k) {
        int a = e < 0 ? -e : e;
        if (!e) return true;
        /* POSIX counts west: an hour ahead is "<+01>-1" */
        if (a % 60) snprintf(posix, cap, "<%c%02d%02d>%c%d:%02d", e < 0 ? '-' : '+', a / 60, a % 60, e < 0 ? '+' : '-', a / 60, a % 60);
        else snprintf(posix, cap, "<%c%02d>%c%d", e < 0 ? '-' : '+', a / 60, e < 0 ? '+' : '-', a / 60);
        return true;
    }
    if (!posix_ok(s)) return false;
    snprintf(posix, cap, "%s", s);
    return true;
}

bool nc_server_ok(const char *s)
{
    size_t n = strlen(s);
    if (!n || n > NC_SERVER_MAX) return false;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '.' && *s != '-') return false;
    return true;
}

bool nc_time_valid(time_t utc) { return utc >= (time_t)1735689600; }   /* 2025-01-01 */

void nc_clock_cmds(const struct tm *t, char *time_cmd, char *date_cmd, size_t cap)
{
    snprintf(time_cmd, cap, "SYST:TIME %d,%d,%d", t->tm_hour, t->tm_min, t->tm_sec);
    snprintf(date_cmd, cap, "SYST:DATE %d,%d,%d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
}

bool nc_due(const nc_state_t *s, const struct tm *t, long usec)
{
    if (!s->want || !s->on || !s->valid || !s->ours) return false;
    if (usec < 0 || usec >= NC_EDGE_US) return false;
    return !(t->tm_hour == 23 && t->tm_min == 59 && t->tm_sec >= 57);
}
