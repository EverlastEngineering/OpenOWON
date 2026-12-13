/* The meter's clock by NTP (EEVblog #337, issue #20): the Link's settings
 * and the decisions around them, host-tested. The glue (esp32/src/ntp.c)
 * runs ESP-IDF's SNTP while joined to a network as a station; libc turns
 * its UTC into local time with the zone set here, since the meter keeps
 * local time. The meter gets the same two commands the page sends. */
#ifndef NTPCLK_H
#define NTPCLK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define NC_SERVER_DEFAULT "pool.ntp.org"
#define NC_SERVER_MAX     63
#define NC_TZ_MAX         63

/* The time-zone setting, as typed, to a POSIX TZ string for setenv("TZ").
 * Either a UTC offset as people write it ("UTC+1", "+5:30", "GMT-8",
 * "-0330"), which comes out as "<+0530>-5:30" (POSIX counts west), or a
 * POSIX TZ string itself ("CET-1CEST,M3.5.0,M10.5.0/3"), checked and kept.
 * "" and "UTC" are UTC. false: neither (posix is then "UTC0"). */
bool nc_tz(const char *in, char *posix, size_t cap);

/* An NTP server: a host name or address, 1..NC_SERVER_MAX characters of
 * letters, digits, '.' and '-'. */
bool nc_server_ok(const char *s);

/* SNTP has set the C3's clock: before 2025 is the boot default. */
bool nc_time_valid(time_t utc);

/* The two commands for a local time, time first: each keeps the other
 * half of the meter's clock, so date first could let the meter's own
 * midnight fall between them (as the page, OO.clockCmds). */
void nc_clock_cmds(const struct tm *local, char *time_cmd, char *date_cmd, size_t cap);

/* Send now? Wanted (after a sync, a claim of the meter or a new setting),
 * the setting on, a valid time, OpenOWON on the meter, and the first
 * NC_EDGE_US of a second: the meter takes whole seconds, so a set sent
 * then is out by the link's delay only (as the page, OO.clockDelay). Not
 * in the last 3 s of a day: two commands could straddle midnight. */
#define NC_EDGE_US 50000
typedef struct { bool want, on, valid, ours; } nc_state_t;
bool nc_due(const nc_state_t *s, const struct tm *local, long usec);

#endif
