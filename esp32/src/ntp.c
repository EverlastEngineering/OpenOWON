/* The meter's clock by NTP (EEVblog #337, issue #20). ESP-IDF's SNTP runs
 * only while the Link is joined to a network as a station and the setting
 * is on, or briefly for a Check now that needs the C3's clock (ntp_need,
 * issue #51); each time it syncs, and each time OpenOWON is claimed, the link
 * task sends the meter the page's two commands in the zone set here (the
 * meter keeps local time). Settings in NVS: "ntp" (on), "ntpsrv", "tz"
 * (as typed; ntpclk turns it into POSIX). Off by default: docs/link.md. */
#include "link.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "ntpclk.h"

static const char *TAG = "ntp";

static SemaphoreHandle_t lock;                  /* the settings, starting and stopping */
static bool on, need, net_up, running;         /* need: the C3's own clock, for a Check now (release.c) */
static char server[NC_SERVER_MAX + 1] = NC_SERVER_DEFAULT, tz[NC_TZ_MAX + 1];
static char srv_live[NC_SERVER_MAX + 1];        /* lwIP keeps this pointer: changed only while stopped */

/* What SNTP's callback (lwIP's task) and the link task share: no mutex,
 * so stopping SNTP under the lock can't wait on a callback waiting on it. */
static portMUX_TYPE mx = portMUX_INITIALIZER_UNLOCKED;
static volatile bool want;
static time_t last_sync, last_set;

static void on_sync(struct timeval *tv)
{
    taskENTER_CRITICAL(&mx);
    last_sync = tv ? tv->tv_sec : time(NULL);
    want = true;
    taskEXIT_CRITICAL(&mx);
    ESP_LOGI(TAG, "synced from %s", srv_live);
}

static void apply_tz(void)
{
    char p[NC_TZ_MAX + 16];
    nc_tz(tz, p, sizeof p);
    setenv("TZ", p, 1);
    tzset();
}

/* SNTP to match the setting and the network (under the lock). */
static void run(void)
{
    bool go = (on || need) && net_up;
    if (running && (!go || strcmp(srv_live, server))) {
        esp_netif_sntp_deinit();
        running = false;
    }
    if (go && !running) {
        snprintf(srv_live, sizeof srv_live, "%s", server);
        esp_sntp_config_t c = ESP_NETIF_SNTP_DEFAULT_CONFIG(srv_live);
        c.wait_for_sync = false;
        c.sync_cb = on_sync;
        running = esp_netif_sntp_init(&c) == ESP_OK;
        ESP_LOGI(TAG, "%s %s", running ? "asking" : "couldn't start for", srv_live);
    }
}

void ntp_start(void)
{
    lock = xSemaphoreCreateMutex();
    int32_t v = 0;
    on = store_get_blob("ntp", &v, sizeof v) && v;
    if (!store_get_str("ntpsrv", server, sizeof server) || !nc_server_ok(server))
        snprintf(server, sizeof server, "%s", NC_SERVER_DEFAULT);
    char p[NC_TZ_MAX + 16];
    if (!store_get_str("tz", tz, sizeof tz) || !nc_tz(tz, p, sizeof p)) tz[0] = 0;
    apply_tz();
}

void ntp_need(bool n)
{
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    need = n;
    run();
    xSemaphoreGive(lock);
}

void ntp_net(bool up)
{
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    net_up = up;
    run();
    xSemaphoreGive(lock);
}

bool ntp_set(bool on_, const char *srv, const char *zone, char *why, size_t cap)
{
    char p[NC_TZ_MAX + 16];
    if (!srv[0]) srv = NC_SERVER_DEFAULT;
    if (!nc_server_ok(srv)) { snprintf(why, cap, "server: a host name or address"); return false; }
    if (strlen(zone) > NC_TZ_MAX || !nc_tz(zone, p, sizeof p)) {
        snprintf(why, cap, "time zone: a UTC offset (UTC+1, -5:30) or a POSIX TZ string");
        return false;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    on = on_;
    snprintf(server, sizeof server, "%s", srv);
    snprintf(tz, sizeof tz, "%s", zone);
    int32_t v = on;
    store_set_blob("ntp", &v, sizeof v);
    store_set_str("ntpsrv", server);
    store_set_str("tz", tz);
    apply_tz();
    run();
    want = true;                                /* a new zone: the meter again */
    xSemaphoreGive(lock);
    return true;
}

bool ntp_active(void)
{
    taskENTER_CRITICAL(&mx);
    bool a = on && last_sync;
    taskEXIT_CRITICAL(&mx);
    return a;
}

void ntp_meter_claimed(void) { want = true; }

bool ntp_meter_due(char *time_cmd, char *date_cmd, size_t cap)
{
    if (!want || !on) return false;             /* the link task asks every pass: cheap first */
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm lt;
    localtime_r(&tv.tv_sec, &lt);
    nc_state_t s = { want, on, nc_time_valid(tv.tv_sec), true };
    if (!nc_due(&s, &lt, (long)tv.tv_usec)) return false;
    nc_clock_cmds(&lt, time_cmd, date_cmd, cap);
    return true;
}

void ntp_meter_sent(void)
{
    taskENTER_CRITICAL(&mx);
    want = false;
    last_set = time(NULL);
    taskEXIT_CRITICAL(&mx);
}

void ntp_json(char *out, size_t cap)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    char es[2 * NC_SERVER_MAX + 2], ez[2 * NC_TZ_MAX + 2], now[24] = "";
    lu_json_esc(es, sizeof es, server);
    lu_json_esc(ez, sizeof ez, tz);
    bool on_ = on, run_ = running;
    xSemaphoreGive(lock);
    taskENTER_CRITICAL(&mx);
    time_t ls = last_sync, lm = last_set;
    taskEXIT_CRITICAL(&mx);
    time_t t = time(NULL);
    struct tm lt;
    if (nc_time_valid(t)) { localtime_r(&t, &lt); strftime(now, sizeof now, "%Y-%m-%d %H:%M:%S", &lt); }
    snprintf(out, cap, "{\"on\":%s,\"server\":\"%s\",\"tz\":\"%s\",\"running\":%s,\"sync_s\":%ld,\"set_s\":%ld,\"time\":\"%s\"}",
             on_ ? "true" : "false", es, ez, run_ ? "true" : "false",
             ls ? (long)(t - ls) : -1L, lm ? (long)(t - lm) : -1L, now);
}
