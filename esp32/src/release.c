/* New releases on GitHub (issue #40): the Link fetches the newest release's
 * manifest (relcheck.h) over HTTPS, checked against ESP-IDF's certificate
 * bundle, only when the person presses Check now on the page (issue #51):
 * never at start, on a timer or when the network comes up. It announces:
 * the page shows a banner, and installs only on the person's click (issue
 * #41, below). With no valid clock, Check now starts SNTP (ntp.c) and
 * waits up to RC_CLOCK_WAIT_S for it; SNTP stops again after the check
 * unless the meter's NTP setting keeps it. The result lasts until the
 * Link restarts.
 * The work runs on a task of its own with a static stack, asleep until
 * asked. mbedTLS takes its memory from an arena of its own (tlsarena.h,
 * issue #53): taken from the main heap, a page connecting during a check
 * fragmented it, and after two checks no block was big enough for a
 * third. The manifest's body, a download's chunk and the fetched manifest
 * come from the arena too.
 * Settings in NVS: "relurl" (a developer's manifest URL, "" for the
 * default). The old on/off key is no longer read. */
#include "link.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "board.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "multi_heap.h"
#include "ntpclk.h"
#include "tlsarena.h"

/* mbedtls/platform.h declares it only under mbedTLS's own config
 * (MBEDTLS_PLATFORM_MEMORY, esp_config.h), which the IDF components get
 * and this one, built by PlatformIO, does not: the library has it. */
int mbedtls_platform_set_calloc_free(void *(*calloc_func)(size_t, size_t), void (*free_func)(void *));

static const char *TAG = "release";

#define NO_MEM "not enough free memory for HTTPS just now"
#define NO_MEM_FOR(u) (rc_url_tls(u) ? NO_MEM : "not enough free memory just now")

/* ---- TLS's own memory (issue #53) ----------------------------------------------
 * ESP-IDF's multi_heap over a static block, with its own lock (mbedTLS
 * also runs in Wi-Fi's tasks), handed to mbedTLS by
 * mbedtls_platform_set_calloc_free (CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC). */
static uint8_t arena_mem[LINK_TLS_ARENA] __attribute__((aligned(16)));
static multi_heap_handle_t arena;
static portMUX_TYPE arena_mux = portMUX_INITIALIZER_UNLOCKED;
static size_t arena_size;                       /* what it can give, at start */

static void *a_alloc(void *ctx, size_t n) { return multi_heap_malloc(ctx, n); }
static void a_free(void *ctx, void *p) { multi_heap_free(ctx, p); }
static size_t a_free_size(void *ctx) { return multi_heap_free_size(ctx); }
static long check_min = -1, check_last = -1;    /* the arena's least free during checks: all, the last (issue #55) */
static ta_t ta = { .h_alloc = malloc, .h_free = free };     /* the heap alone until the arena is up */

static void *tls_calloc(size_t n, size_t size) { return ta_calloc(&ta, n, size); }
static void tls_free(void *p) { ta_free(&ta, p); }

static void arena_start(void)
{
    arena = multi_heap_register(arena_mem, sizeof arena_mem);
    if (!arena) return;
    multi_heap_set_lock(arena, &arena_mux);
    arena_size = multi_heap_free_size(arena);
    ta.ctx = arena;
    ta.lo = arena_mem;
    ta.hi = arena_mem + sizeof arena_mem;
    ta.a_free = a_free;
    ta.a_free_size = a_free_size;
    ta.a_alloc = a_alloc;
    mbedtls_platform_set_calloc_free(tls_calloc, tls_free);
}

static size_t arena_largest(void)
{
    if (!arena) return 0;
    multi_heap_info_t i;
    multi_heap_get_info(arena, &i);
    return i.largest_free_block;
}

void release_tls_json(char *out, size_t cap)
{
    snprintf(out, cap, "{\"size\":%u,\"free\":%u,\"min\":%u,\"largest\":%u,\"spills\":%lu,\"spill_max\":%lu,"
             "\"check_min\":%ld,\"check_last\":%ld}",
             (unsigned)arena_size, (unsigned)(arena ? multi_heap_free_size(arena) : 0),
             (unsigned)(arena ? multi_heap_minimum_free_size(arena) : 0), (unsigned)arena_largest(),
             (unsigned long)ta.spills, (unsigned long)ta.spill_max, check_min, check_last);
}

/* A check or a download starts, and ends: the arena's least free in
 * between, which sizes the arena (the bench, issue #55). */
static void watch_start(void) { if (arena) ta_watch(&ta); }
static void watch_end(void)
{
    if (!arena) return;
    check_last = (long)ta.low;
    if (check_min < 0 || check_last < check_min) check_min = check_last;
}

/* Memory to start a check or a download from u, with its buffer of buf:
 * plain http:// needs no TLS (bench, rc6: with the heap fragmented, an
 * http:// developer manifest was refused for HTTPS's memory). */
static bool room(const char *u, size_t buf)
{
    return ta_room(rc_url_tls(u), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), arena_largest(),
                   buf, LINK_TLS_NEED);
}

static SemaphoreHandle_t lock;
static TaskHandle_t task_h;                     /* the worker, asleep until kick() */
static bool net_up, now_req, checking, have, checked;
static uint32_t asked_at, checked_at;           /* s since boot: the Check now, the last result */
static char url[RC_URL_MAX + 1];                /* "" is RC_URL_DEFAULT */
static char from[RC_URL_MAX + 1];               /* the URL the manifest came from */
static char err[120];
static rc_manifest_t latest;

static uint32_t up_s(void) { return (uint32_t)(esp_timer_get_time() / 1000000); }

/* ---- the fetch ---------------------------------------------------------------- */

typedef struct { char *b; size_t n; bool over; } body_t;

static esp_err_t on_http(esp_http_client_event_t *e)
{
    body_t *d = e->user_data;
    /* a redirect's own body comes through here too: only the 200's counts */
    if (e->event_id != HTTP_EVENT_ON_DATA || esp_http_client_get_status_code(e->client) != 200) return ESP_OK;
    if (d->n + (size_t)e->data_len >= RC_BODY_MAX) { d->over = true; return ESP_OK; }
    memcpy(d->b + d->n, e->data, (size_t)e->data_len);
    d->n += (size_t)e->data_len;
    return ESP_OK;
}

/* Fetch and read the manifest: true and *m, or false and why in words. */
static bool fetch(const char *u, rc_manifest_t *m, char *why, size_t cap)
{
    if (!room(u, RC_BODY_MAX)) {
        snprintf(why, cap, "%s", NO_MEM_FOR(u));
        return false;
    }
    body_t d = { tls_calloc(1, RC_BODY_MAX), 0, false };
    if (!d.b) { snprintf(why, cap, "out of memory"); return false; }
    esp_http_client_config_t c = {
        .url = u,
        .crt_bundle_attach = esp_crt_bundle_attach,     /* https: checked against the bundle */
        .event_handler = on_http,
        .user_data = &d,
        .timeout_ms = 15000,
        .max_redirection_count = 5,                     /* github.com -> objects.githubusercontent.com */
        .user_agent = "OpenOWON-Link/" LINK_FW_VERSION,
        .buffer_size_tx = 1024,                         /* the redirect's long signed URL */
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    bool ok = false;
    if (!h) snprintf(why, cap, "couldn't start HTTP");
    else {
        esp_err_t e = esp_http_client_perform(h);
        int st = esp_http_client_get_status_code(h);
        if (e != ESP_OK) snprintf(why, cap, "couldn't fetch the manifest (%s)", esp_err_to_name(e));
        else if (st == 404) snprintf(why, cap, "no manifest there (404)");
        else if (st != 200) snprintf(why, cap, "the server answered %d", st);
        else if (d.over) snprintf(why, cap, "too long for a release manifest");
        else ok = rc_parse(d.b, d.n, m, why, cap);
        esp_http_client_cleanup(h);
    }
    tls_free(d.b);
    return ok;
}

/* A request's result (under lock): the manifest from u, or NULL and why.
 * The request is answered: SNTP back to the meter's setting alone. */
static void record(const rc_manifest_t *m, const char *u, const char *why)
{
    now_req = false;
    checked = true;
    checked_at = up_s();
    snprintf(err, sizeof err, "%s", m ? "" : why);
    if (m) {
        latest = *m;
        have = true;
        snprintf(from, sizeof from, "%s", u);
    }
    ntp_need(false);
}

static void check(void)
{
    char u[RC_URL_MAX + 1], why[sizeof err] = "";
    xSemaphoreTake(lock, portMAX_DELAY);
    snprintf(u, sizeof u, "%s", url[0] ? url : RC_URL_DEFAULT);
    checking = true;
    xSemaphoreGive(lock);

    ESP_LOGI(TAG, "checking %s (heap %u KB, largest block %u KB; TLS arena %u KB free)", u,
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024),
             (unsigned)(arena ? multi_heap_free_size(arena) / 1024 : 0));
    watch_start();
    rc_manifest_t *m = tls_calloc(1, sizeof *m);    /* only while it checks: no static copy */
    bool ok = m && fetch(u, m, why, sizeof why);
    watch_end();
    if (!m) snprintf(why, sizeof why, "%s", NO_MEM_FOR(u));
    if (ok) ESP_LOGI(TAG, "latest: %s", m->version);
    else ESP_LOGW(TAG, "failed: %s", why);
    /* the bench sizes the floor and the arena by these */
    ESP_LOGI(TAG, "heap after the check %u KB, least since start %u KB; TLS arena least free during it %ld B, %lu spilled",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
             (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT) / 1024), check_last,
             (unsigned long)ta.spills);

    xSemaphoreTake(lock, portMAX_DELAY);
    checking = false;
    if (strcmp(u, url[0] ? url : RC_URL_DEFAULT)) {     /* the URL changed meanwhile: not its answer */
        now_req = false;                                /* and not asked of the new one */
        ntp_need(false);
    } else record(ok ? m : NULL, u, why);
    xSemaphoreGive(lock);
    tls_free(m);
}

static void kick(void);

/* ---- one-click installs (issue #41) --------------------------------------------
 * The page's click streams the release's file from where the manifest came
 * from (rc_file_url), checked against its size and SHA-256 (rc_dl_t), into
 * the spare OTA slot (the Link: then boot it and restart) or the meter-image
 * partition (the meter: then the usual install request to link.c, which
 * is mupd's area 5 by DIAG:RESET with OpenOWON running). Nothing else
 * reaches the meter from here (test_link_release checks). One job at a
 * time, on this task. */

typedef enum { JOB_IDLE, JOB_FETCH, JOB_RESTART, JOB_INSTALL, JOB_FAILED } job_st_t;
static const char *const job_names[] = { "idle", "fetching", "restarting", "installing", "failed" };
static struct {
    job_st_t st;
    bool     req;                               /* waiting for the task */
    rc_part_t part;
    rc_file_t f;                                /* copied at the click */
    char     tag[RC_VER_MAX + 1], from[RC_URL_MAX + 1], ver[RC_VER_MAX + 1];
    uint32_t got, at;                           /* bytes so far; s since boot at the hand-over */
    char     err[120];
} job;

#define DL_CHUNK 2048

/* Where the bytes go: the first chunk (at least 64 bytes unless the file is
 * smaller) is the image's head. false and why stops the download. */
typedef bool (*sink_t)(void *ctx, const uint8_t *b, size_t n, bool first, char *why, size_t cap);

/* Stream u through d (size and hash) into sink: true once all of it came
 * and matched. Redirects are followed by hand (an HTTPS origin only to
 * https://, ESP-IDF refuses the rest); the length is checked before the
 * sink sees a byte. */
static bool download(const char *u, rc_dl_t *d, sink_t sink, void *ctx, char *why, size_t cap)
{
    esp_http_client_config_t c = {
        .url = u,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .user_agent = "OpenOWON-Link/" LINK_FW_VERSION,
        .buffer_size_tx = 1024,                         /* the redirect's long signed URL */
    };
    uint8_t *buf = tls_calloc(1, DL_CHUNK);
    esp_http_client_handle_t h = buf ? esp_http_client_init(&c) : NULL;
    bool ok = false;
    if (!h) { snprintf(why, cap, "out of memory"); goto out; }
    int st = 0;
    int64_t len = 0;
    for (int hops = 0;; hops++) {
        esp_err_t e = esp_http_client_open(h, 0);
        if (e != ESP_OK) { snprintf(why, cap, "couldn't connect (%s)", esp_err_to_name(e)); goto out; }
        len = esp_http_client_fetch_headers(h);
        st = esp_http_client_get_status_code(h);
        if (len < 0) { snprintf(why, cap, "no answer from the server"); goto out; }
        if (st != 301 && st != 302 && st != 303 && st != 307 && st != 308) break;
        if (hops == 5) { snprintf(why, cap, "too many redirects"); goto out; }
        if (esp_http_client_set_redirection(h) != ESP_OK) { snprintf(why, cap, "refused a redirect (only to https:// from GitHub)"); goto out; }
        esp_http_client_flush_response(h, NULL);
    }
    if (st == 404) { snprintf(why, cap, "the file isn't there (404)"); goto out; }
    if (st != 200) { snprintf(why, cap, "the server answered %d", st); goto out; }
    if (!rc_dl_length(d, len > 0 ? (long)len : -1, why, cap)) goto out;
    for (bool first = true;;) {
        size_t n = 0;
        int r = 1;
        while (n < DL_CHUNK && (r = esp_http_client_read(h, (char *)buf + n, DL_CHUNK - (int)n)) > 0) n += (size_t)r;
        if (r < 0) { snprintf(why, cap, "the download broke off at %lu bytes", (unsigned long)(d->got + n)); goto out; }
        if (!n) break;
        if (!rc_dl_feed(d, buf, n)) break;              /* longer than it should be: rc_dl_end says so */
        if (!sink(ctx, buf, n, first, why, cap)) goto out;
        first = false;
        job.got = d->got;                               /* one word: the page reads it as it goes */
        if (!r) break;
    }
    ok = rc_dl_end(d, why, cap);
out:
    if (h) esp_http_client_cleanup(h);
    tls_free(buf);
    return ok;
}

static bool to_ota(void *ctx, const uint8_t *b, size_t n, bool first, char *why, size_t cap)
{
    esp_ota_handle_t *oh = ctx;
    if (first && !lu_esp_app_image(b, n)) {             /* the full image would brick the C3 */
        snprintf(why, cap, "not a Link update image (the -c3-update.bin)");
        return false;
    }
    if (esp_ota_write(*oh, b, n) != ESP_OK) { snprintf(why, cap, "writing the Link's spare slot failed"); return false; }
    return true;
}

static bool to_meterimg(void *ctx, const uint8_t *b, size_t n, bool first, char *why, size_t cap)
{
    (void)ctx; (void)first;
    if (!update_write(0, b, n)) { snprintf(why, cap, "writing the meter image failed"); return false; }
    return true;
}

/* The Link: into the spare slot; booted only once its size, hash and
 * ESP-IDF's own image check all pass. */
static bool job_link(const char *u, rc_dl_t *d, char *why, size_t cap)
{
    const esp_partition_t *p = esp_ota_get_next_update_partition(NULL);
    esp_ota_handle_t oh;
    if (!p || d->size > p->size) { snprintf(why, cap, "the file doesn't fit the Link's spare slot"); return false; }
    /* sequential: each sector is erased as the download reaches it */
    esp_err_t e = esp_ota_begin(p, OTA_WITH_SEQUENTIAL_WRITES, &oh);
    if (e != ESP_OK) { snprintf(why, cap, "can't start the Link update (%s)", esp_err_to_name(e)); return false; }
    if (!download(u, d, to_ota, &oh, why, cap)) { esp_ota_abort(oh); return false; }
    if (esp_ota_end(oh) != ESP_OK) { snprintf(why, cap, "ESP-IDF's image check failed: not used"); return false; }
    if (esp_ota_set_boot_partition(p) != ESP_OK) { snprintf(why, cap, "couldn't select the new firmware"); return false; }
    return true;
}

/* The meter: into the meter-image partition, checked as an uploaded image
 * is (mupd_check: OpenOWON, ending below its log), and hashed again as it
 * lies in flash, before the installer may have it. */
static bool job_meter(const char *u, rc_dl_t *d, char *why, size_t cap)
{
    char want[65];
    snprintf(want, sizeof want, "%s", d->sha256);
    if (!update_begin(0, d->size)) { snprintf(why, cap, "the meter image partition is busy or too small"); return false; }
    if (!download(u, d, to_meterimg, NULL, why, cap)) return false;     /* no header: never installable */
    if (!update_finish(0, false, why, cap)) return false;
    size_t n;
    uint8_t h[32];
    char hex[65];
    const uint8_t *img = update_image(0, &n, NULL);
    if (img) mupd_sha256(img, n, h);
    for (int i = 0; img && i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", h[i]);
    if (!img || n != d->size || strcmp(hex, want)) {
        update_discard(0);
        snprintf(why, cap, "the stored image doesn't read back right: not used");
        return false;
    }
    return true;
}

static void run_job(void)
{
    char u[RC_URL_MAX + RC_NAME_MAX + 64], why[sizeof job.err] = "";
    xSemaphoreTake(lock, portMAX_DELAY);
    job.req = false;
    rc_part_t part = job.part;
    rc_dl_t d;
    rc_dl_begin(&d, &job.f);
    bool ok = rc_file_url(job.from, job.tag, job.f.name, u, sizeof u);
    xSemaphoreGive(lock);

    ESP_LOGI(TAG, "%s update: %s (heap %u KB, largest block %u KB)", part == RC_LINK ? "Link" : "meter", u,
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
    if (!ok) snprintf(why, sizeof why, "can't make the file's address");
    else if (!room(u, DL_CHUNK)) {
        ok = false;
        snprintf(why, sizeof why, "%s", NO_MEM_FOR(u));
    } else {
        watch_start();
        ok = part == RC_LINK ? job_link(u, &d, why, sizeof why) : job_meter(u, &d, why, sizeof why);
        watch_end();
    }

    if (ok && part == RC_METER) {
        /* the meter may have gone while it downloaded: never wait for a power cycle */
        link_req_t r = { .kind = REQ_INSTALL, .arg = 0, .arg2 = 0 };
        if (link_meter() != METER_OURS || link_busy()) { ok = false; snprintf(why, sizeof why, "the meter stopped answering as OpenOWON: nothing sent"); }
        else if (!link_post(&r)) { ok = false; snprintf(why, sizeof why, "the Link is busy: nothing sent"); }
    }
    if (ok) ESP_LOGI(TAG, "update: %s", part == RC_LINK ? "restarting into the new Link firmware" : "handed to the installer");
    else ESP_LOGW(TAG, "update failed: %s", why);
    xSemaphoreTake(lock, portMAX_DELAY);
    job.st = !ok ? JOB_FAILED : part == RC_LINK ? JOB_RESTART : JOB_INSTALL;
    job.at = up_s();
    snprintf(job.err, sizeof job.err, "%s", ok ? "" : why);
    xSemaphoreGive(lock);
    if (ok && part == RC_LINK) {
        vTaskDelay(pdMS_TO_TICKS(3000));                /* the page sees "restarting" first */
        esp_restart();
    }
}

bool release_install(rc_part_t part, char *why, size_t cap)
{
    bool way_back = part == RC_METER && update_way_back_ok();       /* hashes: outside the lock */
    xSemaphoreTake(lock, portMAX_DELAY);
    rc_now_t s = { .have = have, .busy = link_busy() || job.st == JOB_FETCH || job.st == JOB_RESTART,
                   .meter_ours = link_meter() == METER_OURS, .way_back = way_back,
                   .link_ver = LINK_FW_VERSION, .meter_idn = link_idn() };
    bool ok = rc_may_install(&latest, part, &s, why, cap);
    if (ok && !room(from, DL_CHUNK)) {          /* the file is where the manifest was: same scheme */
        ok = false;
        snprintf(why, cap, "%s", NO_MEM_FOR(from));
    }
    if (ok) {
        job.st = JOB_FETCH;
        job.req = true;
        job.part = part;
        job.f = latest.file[part];
        job.got = 0;
        job.err[0] = 0;
        snprintf(job.tag, sizeof job.tag, "%s", latest.tag);
        snprintf(job.from, sizeof job.from, "%s", from);
        snprintf(job.ver, sizeof job.ver, "%s", latest.version);
    }
    xSemaphoreGive(lock);
    if (ok) kick();
    return ok;
}

bool release_busy(void)
{
    return job.st == JOB_FETCH || job.st == JOB_RESTART;
}

/* ---- rollback (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) ---------------------------
 * A new Link marks itself valid once the page can be reached: the web
 * server runs and the Wi-Fi is up (joined, or the setup network). With a
 * bootloader built with rollback, a restart before then boots the old one;
 * with an older bootloader (a Link flashed before this release) the state
 * is never checked, and marking it is harmless. */
static unsigned app_ok;
static const char *boot_state = "none";

const char *release_boot_state(void) { return boot_state; }

/* The running slot's state, for the bench (/api/status "boot_state"): read
 * at start, and again once marked valid (the bench saw "new" stay after
 * that). "pending" (PENDING_VERIFY) only ever comes from a bootloader with
 * rollback, on a new firmware's first start; "new" is the same start under
 * an older bootloader; "undefined" a slot written by a firmware without
 * rollback, or by USB. The start's state is in the log ("marked valid"). */
static void read_boot_state(void)
{
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) != ESP_OK) return;
    boot_state = st == ESP_OTA_IMG_PENDING_VERIFY ? "pending" : st == ESP_OTA_IMG_NEW ? "new"
               : st == ESP_OTA_IMG_VALID ? "valid" : st == ESP_OTA_IMG_UNDEFINED ? "undefined" : "other";
}

void release_app_ok(unsigned what)
{
    unsigned was = __atomic_fetch_or(&app_ok, what, __ATOMIC_RELAXED);
    if ((was | what) != (APP_OK_WEB | APP_OK_NET) || was == (APP_OK_WEB | APP_OK_NET)) return;
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) != ESP_OK) return;
    if (st == ESP_OTA_IMG_PENDING_VERIFY || st == ESP_OTA_IMG_NEW) {
        esp_err_t e = esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "this firmware is up: was %s, marked valid (%s)", boot_state, esp_err_to_name(e));
        read_boot_state();
    }
}

/* ---- the worker ---------------------------------------------------------------- */

/* Under lock: where the Check now stands (rc_step). */
static rc_step_t step_locked(void)
{
    rc_sched_t s = { .asked = now_req, .net = net_up, .clock = nc_time_valid(time(NULL)),
                     .tls = rc_url_tls(url), .busy = link_busy(), .asked_at = asked_at };
    return rc_step(&s, up_s());
}

/* Asleep until kick(), then works while anything asked for is left. A
 * kick during the work leaves the notification set, so it looks again:
 * no request is missed. Its stack is static (issue #53): #49's task made
 * for each request took 8 KB from the heap each time. */
static StackType_t worker_stack[LINK_RELEASE_STACK];   /* ESP-IDF: StackType_t is a byte, depth in bytes */
static StaticTask_t worker_tcb;

static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            if (job.req) { run_job(); continue; }
            xSemaphoreTake(lock, portMAX_DELAY);
            rc_step_t st = step_locked();
            if (st != RC_IDLE && st != RC_CHECK && st != RC_WAIT_CLOCK) record(NULL, NULL, rc_step_why(st));
            xSemaphoreGive(lock);
            if (st == RC_IDLE) break;
            if (st == RC_WAIT_CLOCK) vTaskDelay(pdMS_TO_TICKS(500));    /* SNTP, asked for by release_set */
            else if (st == RC_CHECK) check();
        }
    }
}

/* Something was asked for: wake the worker. */
static void kick(void)
{
    if (task_h) xTaskNotifyGive(task_h);
}

/* ---- the rest of the Link ---------------------------------------------------- */

void release_start(void)
{
    _Static_assert(sizeof(StackType_t) == 1, "xTaskCreateStatic's depth is in bytes here");
    lock = xSemaphoreCreateMutex();
    read_boot_state();
    if (!store_get_str("relurl", url, sizeof url) || !rc_url_ok(url)) url[0] = 0;
    arena_start();
    ESP_LOGI(TAG, "TLS arena %u bytes (%s)", (unsigned)arena_size, arena ? "mbedTLS allocates from it" : "not set up: the heap");
    task_h = xTaskCreateStatic(worker, "release", LINK_RELEASE_STACK, NULL, 4, worker_stack, &worker_tcb);
}

void release_net(bool up)
{
    if (!lock) return;
    net_up = up;                                /* a bool: the task reads it under its lock */
    if (up) release_app_ok(APP_OK_NET);
}

bool release_set(int check_now, const char *u, char *why, size_t cap)
{
    if (u && !rc_url_ok(u)) {
        snprintf(why, cap, "manifest URL: http:// or https://, or empty for the default");
        return false;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    if (u && strcmp(u, url)) {
        snprintf(url, sizeof url, "%s", u);
        store_set_str("relurl", url);
        have = false;                           /* another source: forget the old answer, */
        checked = false;                        /* and wait for Check now */
        err[0] = 0;
    }
    if (check_now && !now_req) {
        now_req = true;
        asked_at = up_s();
        if (rc_url_tls(url) && !nc_time_valid(time(NULL))) ntp_need(true);   /* TLS needs the clock */
    }
    xSemaphoreGive(lock);
    if (check_now) kick();
    return true;
}

bool release_latest(rc_manifest_t *m, char *u, size_t cap)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = have;
    if (ok) { *m = latest; snprintf(u, cap, "%s", from); }
    xSemaphoreGive(lock);
    return ok;
}

void release_json(char *out, size_t cap)
{
    static const char *const tf[] = { "false", "true" };
    char eu[2 * RC_URL_MAX + 2], en[2 * RC_NOTES_MAX + 2], ee[2 * sizeof err + 2], mv[40] = "", em[80],
         je[2 * sizeof job.err + 2];
    const char *idn = link_idn();
    rc_idn_version(idn, mv, sizeof mv);
    lu_json_esc(em, sizeof em, mv);
    xSemaphoreTake(lock, portMAX_DELAY);
    rc_offer_t o = have ? rc_offer(&latest, LINK_FW_VERSION, idn) : (rc_offer_t){ false, false };
    lu_json_esc(eu, sizeof eu, url);
    lu_json_esc(en, sizeof en, have ? latest.notes : "");
    lu_json_esc(ee, sizeof ee, err);
    lu_json_esc(je, sizeof je, job.err);
    time_t t = time(NULL);
    bool clock = nc_time_valid(t);
    long ago = checked ? (long)(up_s() - checked_at) : -1;       /* -1: not since the Link started */
    /* from the hand-over the meter's install is the updater's, its progress
     * and result on the socket ("upd"): the job says "installing" while it
     * runs (or is about to), then goes back to idle */
    job_st_t js = job.st == JOB_INSTALL && !link_busy() && up_s() - job.at > 10 ? JOB_IDLE : job.st;
    snprintf(out, cap,
             "{\"url\":\"%s\",\"default\":\"%s\",\"net\":%s,\"clock\":%s,\"checking\":%s,\"pending\":%s,"
             "\"checked_s\":%ld,\"error\":\"%s\",\"latest\":\"%s\",\"tag\":\"%s\",\"date\":\"%s\",\"notes\":\"%s\","
             "\"files\":{\"meter\":%s,\"link\":%s},\"newer\":{\"link\":%s,\"meter\":%s},\"link_ver\":\"%s\",\"meter_ver\":\"%s\","
             "\"job\":{\"part\":\"%s\",\"state\":\"%s\",\"version\":\"%s\",\"got\":%lu,\"size\":%lu,\"error\":\"%s\"}}",
             eu, RC_URL_DEFAULT, tf[net_up], tf[clock], tf[checking], tf[now_req], ago, ee,
             have ? latest.version : "", have ? latest.tag : "", have ? latest.date : "", en,
             tf[have && latest.file[RC_METER].ok], tf[have && latest.file[RC_LINK].ok], tf[o.link], tf[o.meter],
             LINK_FW_VERSION, em, job.part == RC_LINK ? "link" : "meter", job_names[js], job.ver,
             (unsigned long)job.got, (unsigned long)job.f.size, je);
    xSemaphoreGive(lock);
}
