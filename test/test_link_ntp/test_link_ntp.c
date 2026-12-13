/* esp32/lib/ntpclk: the Link's NTP settings and when it sets the meter's
 * clock (EEVblog #337, issue #20). The zone strings are checked against
 * the host's own libc, which reads POSIX TZ strings as the C3's does. */
#define _POSIX_C_SOURCE 200809L
#include <unity.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ntpclk.h"

void setUp(void) {}
void tearDown(void) {}

/* The local time libc gives for a UTC instant in a POSIX zone. */
static void local_in(const char *posix, time_t utc, struct tm *out)
{
    setenv("TZ", posix, 1);
    tzset();
    localtime_r(&utc, out);
}

static void want_local(const char *typed, time_t utc, int h, int m, int d)
{
    char p[NC_TZ_MAX + 1];
    TEST_ASSERT_TRUE_MESSAGE(nc_tz(typed, p, sizeof p), typed);
    struct tm t;
    local_in(p, utc, &t);
    char msg[120];
    snprintf(msg, sizeof msg, "%s -> %s: %02d:%02d day %d", typed, p, t.tm_hour, t.tm_min, t.tm_mday);
    TEST_ASSERT_EQUAL_INT_MESSAGE(h, t.tm_hour, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(m, t.tm_min, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(d, t.tm_mday, msg);
}

#define JUL1_1200 ((time_t)1782907200)   /* 2026-07-01 12:00:00 UTC */
#define JAN15_1200 ((time_t)1768478400)  /* 2026-01-15 12:00:00 UTC */

/* A UTC offset reads as people write it: UTC+1 is an hour ahead. */
static void test_offsets_read_as_people_write_them(void)
{
    want_local("UTC+1", JUL1_1200, 13, 0, 1);
    want_local("+5:30", JUL1_1200, 17, 30, 1);
    want_local("GMT-8", JUL1_1200, 4, 0, 1);
    want_local("-0330", JUL1_1200, 8, 30, 1);
    want_local("utc+14", JUL1_1200, 2, 0, 2);
    want_local(" UTC-12 ", JUL1_1200, 0, 0, 1);
    want_local("+05:45", JUL1_1200, 17, 45, 1);
}

static void test_empty_and_utc_are_utc(void)
{
    char p[NC_TZ_MAX + 1];
    const char *u[] = { "", "UTC", "utc", "GMT", "Z", "  " };
    for (size_t i = 0; i < sizeof u / sizeof u[0]; i++) {
        TEST_ASSERT_TRUE_MESSAGE(nc_tz(u[i], p, sizeof p), u[i]);
        TEST_ASSERT_EQUAL_STRING("UTC0", p);
    }
    want_local("UTC0", JUL1_1200, 12, 0, 1);
}

/* POSIX strings are kept: daylight saving follows their rules. */
static void test_posix_strings_keep_their_rules(void)
{
    want_local("CET-1CEST,M3.5.0,M10.5.0/3", JUL1_1200, 14, 0, 1);
    want_local("CET-1CEST,M3.5.0,M10.5.0/3", JAN15_1200, 13, 0, 15);
    want_local("EST5EDT,M3.2.0,M11.1.0", JUL1_1200, 8, 0, 1);
    want_local("EST5EDT,M3.2.0,M11.1.0", JAN15_1200, 7, 0, 15);
    want_local("<+0530>-5:30", JUL1_1200, 17, 30, 1);
    want_local("AEST-10AEDT,M10.1.0,M4.1.0/3", JAN15_1200, 23, 0, 15);
    /* what the page's "This device's zone" makes (OO.posixTZ) */
    want_local("<+01>-1<+02>,M3.5.0,M10.5.0/3", JUL1_1200, 14, 0, 1);
    want_local("<-05>5<-04>,M3.2.0,M11.1.0", JAN15_1200, 7, 0, 15);
    want_local("<+10>-10<+11>,M10.1.0,M4.1.0/3", JAN15_1200, 23, 0, 15);
    want_local("<-0330>3:30<-0230>,M3.2.0,M11.1.0", JUL1_1200, 9, 30, 1);
    want_local("<+00>0", JUL1_1200, 12, 0, 1);
    /* the change itself: Europe, last Sunday of March, 01:00 UTC */
    want_local("CET-1CEST,M3.5.0,M10.5.0/3", (time_t)1774745999, 1, 59, 29);
    want_local("CET-1CEST,M3.5.0,M10.5.0/3", (time_t)1774746000, 3, 0, 29);
    char p[NC_TZ_MAX + 1];
    TEST_ASSERT_TRUE(nc_tz("CET-1CEST,M3.5.0,M10.5.0/3", p, sizeof p));
    TEST_ASSERT_EQUAL_STRING("CET-1CEST,M3.5.0,M10.5.0/3", p);
    const char *ok[] = { "JST-9", "IST-5:30", "NZST-12NZDT,M9.5.0,M4.1.0/3", "<-03>3", "EST5EDT",
                         "WET0WEST,J60/1,J300/2", "XYZ3ABC,60,300" };
    for (size_t i = 0; i < sizeof ok / sizeof ok[0]; i++) TEST_ASSERT_TRUE_MESSAGE(nc_tz(ok[i], p, sizeof p), ok[i]);
}

/* The page's zones by place (esp32/web/js/core.js OO.TZ, issue #35): each
 * accepted as is, winter and summer as there (checked against zoneinfo
 * when the table was made). */
static void test_the_pages_zones(void)
{
    static const struct { const char *tz; int jh, jm, jd, uh, um, ud; } z[] = {
        { "<-10>10", 2, 0, 15, 2, 0, 1 },
        { "<-08>8<-07>,M3.2.0,M11.1.0", 4, 0, 15, 5, 0, 1 },
        { "<-07>7", 5, 0, 15, 5, 0, 1 },
        { "<-07>7<-06>,M3.2.0,M11.1.0", 5, 0, 15, 6, 0, 1 },
        { "<-06>6<-05>,M3.2.0,M11.1.0", 6, 0, 15, 7, 0, 1 },
        { "<-05>5<-04>,M3.2.0,M11.1.0", 7, 0, 15, 8, 0, 1 },
        { "<-03>3", 9, 0, 15, 9, 0, 1 },
        { "<+00>0", 12, 0, 15, 12, 0, 1 },
        { "<+00>0<+01>,M3.5.0/1,M10.5.0", 12, 0, 15, 13, 0, 1 },
        { "<+01>-1<+02>,M3.5.0,M10.5.0/3", 13, 0, 15, 14, 0, 1 },
        { "<+02>-2<+03>,M3.5.0/3,M10.5.0/4", 14, 0, 15, 15, 0, 1 },
        { "<+03>-3", 15, 0, 15, 15, 0, 1 },
        { "<+04>-4", 16, 0, 15, 16, 0, 1 },
        { "<+0530>-5:30", 17, 30, 15, 17, 30, 1 },
        { "<+08>-8", 20, 0, 15, 20, 0, 1 },
        { "<+09>-9", 21, 0, 15, 21, 0, 1 },
        { "<+10>-10<+11>,M10.1.0,M4.1.0/3", 23, 0, 15, 22, 0, 1 },
        { "<+12>-12<+13>,M9.5.0,M4.1.0/3", 1, 0, 16, 0, 0, 2 },
    };
    char p[NC_TZ_MAX + 1];
    for (size_t i = 0; i < sizeof z / sizeof z[0]; i++) {
        TEST_ASSERT_TRUE_MESSAGE(nc_tz(z[i].tz, p, sizeof p), z[i].tz);
        TEST_ASSERT_EQUAL_STRING(z[i].tz, p);
        want_local(z[i].tz, JAN15_1200, z[i].jh, z[i].jm, z[i].jd);
        want_local(z[i].tz, JUL1_1200, z[i].uh, z[i].um, z[i].ud);
    }
    /* the EU's changes at 01:00 UTC, as the UK and eastern Europe see them */
    want_local("<+00>0<+01>,M3.5.0/1,M10.5.0", (time_t)1774745999, 0, 59, 29);
    want_local("<+00>0<+01>,M3.5.0/1,M10.5.0", (time_t)1774746000, 2, 0, 29);
    want_local("<+00>0<+01>,M3.5.0/1,M10.5.0", (time_t)1792889999, 1, 59, 25);
    want_local("<+00>0<+01>,M3.5.0/1,M10.5.0", (time_t)1792890000, 1, 0, 25);
    want_local("<+02>-2<+03>,M3.5.0/3,M10.5.0/4", (time_t)1774745999, 2, 59, 29);
    want_local("<+02>-2<+03>,M3.5.0/3,M10.5.0/4", (time_t)1774746000, 4, 0, 29);
    want_local("<+02>-2<+03>,M3.5.0/3,M10.5.0/4", (time_t)1792889999, 3, 59, 25);
    want_local("<+02>-2<+03>,M3.5.0/3,M10.5.0/4", (time_t)1792890000, 3, 0, 25);
}

static void test_nonsense_is_refused(void)
{
    char p[NC_TZ_MAX + 1];
    const char *no[] = { "5", "Europe/Paris", "CET", "UTC+15", "+25", "-13", "UTC+1:60", "AB1", "CET-1CEST,M13.5.0,M10.5.0",
                         "CET-1CEST,M3.6.0,M10.5.0", "CET-1CEST,M3.5.7,M10.5.0", "CET-1CEST,M3.5.0", "CET-1;rm",
                         "EST5EDT,M3.2.0,M11.1.0,", "+", "UTC+", "<+01", "CET-1CEST,J0,J300",
                         "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLM-1" };
    for (size_t i = 0; i < sizeof no / sizeof no[0]; i++) {
        TEST_ASSERT_FALSE_MESSAGE(nc_tz(no[i], p, sizeof p), no[i]);
        TEST_ASSERT_EQUAL_STRING("UTC0", p);
    }
}

static void test_servers(void)
{
    TEST_ASSERT_TRUE(nc_server_ok("pool.ntp.org"));
    TEST_ASSERT_TRUE(nc_server_ok("192.168.1.1"));
    TEST_ASSERT_TRUE(nc_server_ok("time-a.nist.gov"));
    TEST_ASSERT_FALSE(nc_server_ok(""));
    TEST_ASSERT_FALSE(nc_server_ok("pool ntp"));
    TEST_ASSERT_FALSE(nc_server_ok("a\"b"));
    TEST_ASSERT_FALSE(nc_server_ok("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));   /* 64 */
}

static void test_time_valid_only_once_set(void)
{
    TEST_ASSERT_FALSE(nc_time_valid(0));
    TEST_ASSERT_FALSE(nc_time_valid((time_t)1735689600 - 1));   /* 2024-12-31 */
    TEST_ASSERT_TRUE(nc_time_valid(JAN15_1200));
}

/* The same commands as the page's OO.clockCmds, time first. */
static void test_clock_commands_match_the_page(void)
{
    struct tm t = { 0 };
    t.tm_year = 2026 - 1900; t.tm_mon = 11; t.tm_mday = 8;
    t.tm_hour = 14; t.tm_min = 5; t.tm_sec = 3;
    char a[32], b[32];
    nc_clock_cmds(&t, a, b, sizeof a);
    TEST_ASSERT_EQUAL_STRING("SYST:TIME 14,5,3", a);
    TEST_ASSERT_EQUAL_STRING("SYST:DATE 2026,12,8", b);
}

static void test_due_only_when_everything_holds(void)
{
    struct tm t = { 0 };
    t.tm_year = 126; t.tm_mon = 6; t.tm_mday = 1; t.tm_hour = 12;
    nc_state_t s = { true, true, true, true };
    TEST_ASSERT_TRUE(nc_due(&s, &t, 0));
    TEST_ASSERT_TRUE(nc_due(&s, &t, NC_EDGE_US - 1));
    TEST_ASSERT_FALSE_MESSAGE(nc_due(&s, &t, NC_EDGE_US), "mid-second: wait for the next");
    TEST_ASSERT_FALSE_MESSAGE(nc_due(&s, &t, 500000), "mid-second");
    nc_state_t n = s; n.want = false;  TEST_ASSERT_FALSE(nc_due(&n, &t, 0));
    n = s; n.on = false;               TEST_ASSERT_FALSE(nc_due(&n, &t, 0));
    n = s; n.valid = false;            TEST_ASSERT_FALSE(nc_due(&n, &t, 0));
    n = s; n.ours = false;             TEST_ASSERT_FALSE_MESSAGE(nc_due(&n, &t, 0), "stock gets nothing");
    t.tm_hour = 23; t.tm_min = 59; t.tm_sec = 56;
    TEST_ASSERT_TRUE(nc_due(&s, &t, 0));
    t.tm_sec = 57;
    TEST_ASSERT_FALSE_MESSAGE(nc_due(&s, &t, 0), "the last 3 s of a day");
    t.tm_sec = 59;
    TEST_ASSERT_FALSE(nc_due(&s, &t, 0));
    t.tm_sec = 60;                     /* a leap second, if libc ever shows one */
    TEST_ASSERT_FALSE(nc_due(&s, &t, 0));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_offsets_read_as_people_write_them);
    RUN_TEST(test_empty_and_utc_are_utc);
    RUN_TEST(test_posix_strings_keep_their_rules);
    RUN_TEST(test_the_pages_zones);
    RUN_TEST(test_nonsense_is_refused);
    RUN_TEST(test_servers);
    RUN_TEST(test_time_valid_only_once_set);
    RUN_TEST(test_clock_commands_match_the_page);
    RUN_TEST(test_due_only_when_everything_holds);
    return UNITY_END();
}
