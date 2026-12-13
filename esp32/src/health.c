/* The Link's health (issue #55, health.h). On rc7 a page reloading during
 * an HTTPS check hung the Link until a power cycle: the heap ran out, and
 * lwIP, the web server or Wi-Fi stalled instead of failing.
 *
 * Failed allocations (ESP-IDF's hook) and the restarts below are kept in
 * RTC memory, which a restart leaves alone: /api/status "alloc_fail" and
 * "stuck", and a W event in /api/wifilog after such a restart.
 *
 * The check runs once a second on an esp_timer, and only reads: the web
 * server's probe (web.c; the link task sends it, so a lwIP call that
 * blocks never stops the check), the network (wifi.c) and whether an
 * install runs. Stuck (health.h): it records why, then restarts. With a
 * rollback bootloader, a restart during a new firmware's first start
 * boots the previous one, as any restart then would. */
#include "link.h"

#include <stdio.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "health.h"

static const char *TAG = "health";

static RTC_NOINIT_ATTR hl_rec_t rec;           /* kept across a restart; checked by its sum */
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;   /* the hook writes it from any task */
static hl_live_t live;
static uint32_t probe_seen, af_said;
static hl_why_t held_said;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void on_alloc_failed(size_t size, uint32_t caps, const char *fn)
{
    const char *task = xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED ? "start" : pcTaskGetName(NULL);
    uint32_t up = now_ms() / 1000;
    portENTER_CRITICAL_SAFE(&mux);
    hl_alloc_failed(&rec, size, caps, fn, task, up);
    portEXIT_CRITICAL_SAFE(&mux);
}

static void copy_rec(hl_rec_t *r)
{
    portENTER_CRITICAL(&mux);
    *r = rec;
    portEXIT_CRITICAL(&mux);
}

void health_start(void)
{
    portENTER_CRITICAL(&mux);
    hl_boot(&rec, esp_reset_reason() == ESP_RST_POWERON);
    portEXIT_CRITICAL(&mux);
    heap_caps_register_failed_alloc_callback(on_alloc_failed);
    hl_rec_t r;
    copy_rec(&r);
    af_said = r.af_n;
    if (hl_last_restart(&r))
        ESP_LOGW(TAG, "restarted itself last time: %s stuck at %lu s (heap free %lu, least %lu, largest block %lu)",
                 hl_why_name(hl_last_restart(&r)), (unsigned long)r.rs_up_s, (unsigned long)r.rs_free,
                 (unsigned long)r.rs_min, (unsigned long)r.rs_largest);
    if (r.af_n)
        ESP_LOGW(TAG, "%lu allocations failed since power-on; the last: %lu bytes in %s (%s), %lu start(s) ago",
                 (unsigned long)r.af_n, (unsigned long)r.af_size, r.af_task, r.af_fn,
                 (unsigned long)(r.starts - r.af_start));
}

static void tick(void *arg)
{
    (void)arg;
    uint32_t t = now_ms(), p = web_probe_at();
    hl_in_t in = { .now = t, .web = p != probe_seen, .net = wifi_net_ok(),
                   .busy = link_busy() || release_busy() || web_busy() };
    probe_seen = p;
    portENTER_CRITICAL(&mux);
    hl_why_t why = hl_live_step(&live, &rec, &in);
    uint32_t af = rec.af_n, sz = rec.af_size;
    portEXIT_CRITICAL(&mux);

    if (af != af_said) {                        /* the hook can't log: here, at most once a second */
        af_said = af;
        ESP_LOGW(TAG, "allocation failed (%lu since power-on; the last %lu bytes); heap free %u, largest block %u",
                 (unsigned long)af, (unsigned long)sz, (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
    if (live.held != held_said) {
        held_said = live.held;
        if (held_said) ESP_LOGE(TAG, "%s stuck, but %u restarts in a row already: staying up", hl_why_name(held_said), HL_ROW_MAX);
    }
    if (!why) return;
    uint32_t f = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT);
    uint32_t m = (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    uint32_t l = (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    portENTER_CRITICAL(&mux);
    hl_restarting(&rec, why, t / 1000, f, m, l);
    portEXIT_CRITICAL(&mux);
    ESP_LOGE(TAG, "%s stuck: restarting (heap free %lu, least %lu, largest block %lu)", hl_why_name(why),
             (unsigned long)f, (unsigned long)m, (unsigned long)l);
    esp_restart();
}

void health_run(void)
{
    hl_live_init(&live, now_ms());
    probe_seen = web_probe_at();
    const esp_timer_create_args_t a = { .callback = tick, .name = "health" };
    esp_timer_handle_t h;
    if (esp_timer_create(&a, &h) == ESP_OK) esp_timer_start_periodic(h, 1000000);
}

hl_why_t health_last_restart(void)
{
    hl_rec_t r;
    copy_rec(&r);
    return hl_last_restart(&r);
}

void health_json(char *alloc, size_t acap, char *stuck, size_t scap)
{
    hl_rec_t r;
    copy_rec(&r);
    hl_json_alloc(&r, alloc, acap);
    hl_json_restart(&r, live.held, stuck, scap);
}

/* The least free stack each task has had (bytes), for the bench to size
 * them by (uxTaskGetStackHighWaterMark: ESP-IDF counts bytes). */
void health_stacks_json(char *out, size_t cap)
{
    static const char *const names[] = { "link", "httpd", "release", "scpi-tcp", "wsetup", "dns",
                                         "tcpip", "wifi", "sys_evt", "esp_timer", "mdns" };
    size_t k = (size_t)snprintf(out, cap, "{");
    for (size_t i = 0; i < sizeof names / sizeof names[0] && k < cap; i++) {
        TaskHandle_t h = xTaskGetHandle(names[i]);
        if (!h) continue;
        k += (size_t)snprintf(out + k, cap - k, "%s\"%s\":%u", k > 1 ? "," : "", names[i],
                              (unsigned)uxTaskGetStackHighWaterMark(h));
    }
    if (k < cap) snprintf(out + k, cap - k, "}");
}
