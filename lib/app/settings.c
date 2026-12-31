/* See settings.h. Layout, version 1 (all bytes unless noted):
 *   0      function
 *   1..11  range per function
 *   12     autorange
 *   13     frequency shows period
 *   14     dBm reference index
 *   15..16 continuity threshold, ohms (u16 LE)
 *   17     beeper
 *   18     backlight %
 *   19     theme index
 *   20     rate (0 S, 1 M, 2 F; 3 VLO, 4 ULO since issue #70, which older
 *          builds ignore: they keep LOW)
 *   21     temperature unit (0 C, 1 F, 2 K)
 *   22     backlight dim timeout index (menu_dim_s)
 *   23     baud index (menu_baud)
 *   24     graph span index (app_span_decim)
 *   25     recording interval index (app_rec_interval_ms)
 *   26     recording mode (0 timed, 1 manual)
 *   27     diode beep threshold, 0.1 V steps (1..30)
 *   28     auto-hold (0 off, 1 on)
 *   29     bar graph (0 off, 1 on, 2 centre; 2 since issue #38: older
 *          builds ignore it and keep theirs, off)
 *   30..31 beep pitch, Hz (u16 LE)
 *   32     beep volume, % (10..100)
 *   33     beep style (0 classic, 1 soft, 2 chirp, 3 custom)
 *   34     beep attack, ms (0..50)
 *   35..36 beep release, ms (u16 LE, 0..300)
 *   37     beep glide, % (0..50)
 *   38     key click length, ms (10..80)
 *   39..40 PT100 lead resistance, milliohms (u16 LE, 0..5000)
 *   41     cold-junction offset, 0.1 C (int8, -50..50)
 *   42     recording when full (0 stop, 1 roll over the oldest)
 *   43     SCPI terminal mode (0 off, 1 echo + CR + editing)
 *   44     beep pattern (0 single, 1 double, 2 two-tone, 3 warble)
 *   45     battery gauge (0 auto, 1 on, 2 off; issue #1)
 *   46     Wi-Fi of the ESP32 front end (0 off, 1 on; B42)
 *   47     click volume, % (0 off, 10..100; 0.2.0)
 *   48     the F5 shortcut, unused now: F5 is always "More" (it is kept
 *          so the bytes after it keep their places)
 *   49     equal-width digits (0 stock, 1 fixed; 0.2.0)
 *   50     auto power-off index (pwr_auto_min; B48)
 *   51     power off on an empty cell (0 off, 1 on; B48)
 *   52     serial number shown (0 full, 1 last 4, 2 hidden; issue #19)
 *   53     HI-RES, one digit more in DC volts (0 off, 1 on; issue #24)
 *   54..55 dB reference, 0.01 dBm (int16 LE, -20000..20000; issue #28)
 *   56..   shared fields allocated in lib/app/settings_record.map; the
 *          generated settings_record_map.h gives their positions and
 *          accessors, and app_t.extra holds them in RAM.  Nothing is
 *          reserved per function: an absent byte leaves its field at its
 *          current (default) value.
 * Byte 37 (glide) is signed since 2026-11-12 (-50..50); older records held
 * 0..50, which read the same. Byte 28 (auto-hold) is written 0 and ignored:
 * auto-hold is a RUN/STOP state now, not a preference.
 * Bytes are only ever appended; a shorter record leaves the rest at defaults.
 * The old 232-byte eight-shelf card (0.2.6-rc1) is skipped for the shared
 * region by its length (SETTINGS_OLD_SHELF_LEN); preferences 0..55 still load.
 */
#include "settings.h"

#include <string.h>

#include "app.h"
#include "store.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit 18 bootloader packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

_Static_assert(SETTINGS_MAX_LEN <= SETTINGS_RECORD_SIZE - STORE_HEADER_SIZE,
               "a settings record must fit one store record");
_Static_assert(SETTINGS_PREFS_LEN == SETTINGS_SHARED_BASE,
               "the legacy preferences must end where the shared map starts");
_Static_assert(SETTINGS_FULL_LEN <= SETTINGS_MAX_LEN,
               "the record map must fit the payload");
_Static_assert(SETTINGS_FULL_LEN < SETTINGS_OLD_SHELF_LEN,
               "0.2.6-rc1 reads a record of 232 bytes or more as its old shelf layout");

/* The map's field descriptors (settings_record_map.h).  An empty map has one
 * dummy entry and SETTINGS_NFIELDS == 0. */
const settings_field_t settings_fields[SETTINGS_NFIELDS ? SETTINGS_NFIELDS : 1] = SETTINGS_FIELDS_INIT;

size_t settings_extra_pack(const uint8_t *extra, size_t cap, uint8_t *buf, size_t len)
{
    if (!extra || !buf || len <= SETTINGS_PREFS_LEN) return 0;
    size_t n = len - SETTINGS_PREFS_LEN;
    if (n > cap) n = cap;
    if (n) memcpy(buf + SETTINGS_PREFS_LEN, extra, n);
    return n;
}

size_t settings_extra_apply(uint8_t *extra, size_t cap, const uint8_t *buf, size_t len)
{
    if (!extra || !buf || !cap) return 0;
    if (len == SETTINGS_OLD_SHELF_LEN || len <= SETTINGS_PREFS_LEN) return 0;
    size_t n = len - SETTINGS_PREFS_LEN;
    if (n > cap) n = cap;
    memcpy(extra, buf + SETTINGS_PREFS_LEN, n);
    return n;
}

void settings_defaults(app_t *a)
{
    memset(a->extra, 0, sizeof a->extra);
#if SETTINGS_EXTRA_BYTES > 0
    static const uint8_t defaults[SETTINGS_EXTRA_BYTES] = SETTINGS_EXTRA_DEFAULTS_INIT;
    memcpy(a->extra, defaults, SETTINGS_EXTRA_BYTES);
#endif
}

size_t settings_pack(const app_t *a, uint8_t *b, size_t cap)
{
    if (cap < SETTINGS_FULL_LEN) return 0;
    b[0] = (uint8_t)a->fn;
    for (int f = 0; f < MEAS_NFUNC; f++) b[1 + f] = (uint8_t)a->range[f];
    b[12] = a->autorange;
    b[13] = a->period;
    b[14] = (uint8_t)a->rref_idx;
    b[15] = (uint8_t)a->cont_threshold;
    b[16] = (uint8_t)(a->cont_threshold >> 8);
    b[17] = a->beeper;
    b[18] = a->backlight_pct;
    b[19] = (uint8_t)a->theme_idx;
    b[20] = a->rate;
    b[21] = (uint8_t)a->temp_unit;
    b[22] = a->dim_idx;
    b[23] = a->baud_idx;
    b[24] = a->span_idx;
    b[25] = a->rec_int_idx;
    b[26] = a->rec_manual;
    b[27] = a->diode_th_dv;
    b[28] = 0;                             /* was auto-hold: a RUN/STOP state now */
    b[29] = a->bargraph;
    b[30] = (uint8_t)a->snd.pitch_hz;
    b[31] = (uint8_t)(a->snd.pitch_hz >> 8);
    b[32] = a->snd.volume;
    b[33] = (uint8_t)a->snd.style;
    b[34] = a->snd.attack_ms;
    b[35] = (uint8_t)a->snd.release_ms;
    b[36] = (uint8_t)(a->snd.release_ms >> 8);
    b[37] = a->snd.glide_pct;
    b[38] = a->snd.click_ms;
    b[39] = (uint8_t)a->rtd_lead_mohm;
    b[40] = (uint8_t)(a->rtd_lead_mohm >> 8);
    b[41] = (uint8_t)a->cj_offset_dc;
    b[42] = a->rec_roll;
    b[43] = a->terminal;
    b[44] = (uint8_t)a->snd.pattern;
    b[45] = a->batt_gauge;
    b[46] = a->wifi_on;
    b[47] = a->snd.click_vol;                           /* 0.2.0 */
    b[48] = 0;                        /* was the F5 shortcut: F5 is always More now */
    b[49] = a->fixed_digits;
    b[50] = a->auto_off_idx;                            /* B48 */
    b[51] = a->low_batt_off;
    b[52] = a->serial_show;                             /* issue #19 */
    b[53] = a->hires;                                   /* issue #24 */
    b[54] = (uint8_t)a->db_ref_centi;                   /* issue #28 */
    b[55] = (uint8_t)((uint16_t)a->db_ref_centi >> 8);
    /* 56..SETTINGS_FULL_LEN-1: the shared fields (settings_record.map);
     * bytes a field does not use stay zero. */
    (void)settings_extra_pack(a->extra, SETTINGS_EXTRA_BYTES, b, SETTINGS_FULL_LEN);
    return SETTINGS_FULL_LEN;
}

void settings_apply(app_t *a, const uint8_t *b, size_t len, uint16_t version)
{
    if (version != SETTINGS_VERSION || len < 20) return;
    for (int f = 0; f < MEAS_NFUNC; f++)
        if (b[1 + f] < meas_nranges((meas_fn_t)f)) a->range[f] = b[1 + f];
    if (b[0] < MEAS_NFUNC) a->fn = b[0] == MEAS_OHM4 ? MEAS_OHM2 : (meas_fn_t)b[0];   /* no 4-wire */
    if (b[12] <= 1) a->autorange = b[12];
    if (b[13] <= 1) a->period = b[13];
    if (b[14] < MEAS_NRREF) a->rref_idx = b[14];
    uint16_t th = (uint16_t)(b[15] | b[16] << 8);
    if (th >= 1 && th <= 1000) a->cont_threshold = th;
    if (b[17] <= 1) a->beeper = b[17];
    if (b[18] <= 100) a->backlight_pct = b[18];
    if (b[19] < APP_NTHEMES) a->theme_idx = b[19];
    if (len >= 22) {                       /* added after the first layout */
        if (b[20] < APP_NSPEED) a->rate = b[20];
        if (b[21] <= 2) a->temp_unit = (meas_tunit_t)b[21];
    }
    if (len >= 25) {
        if (b[22] < MENU_NDIM) a->dim_idx = b[22];
        if (b[23] < MENU_NBAUD) a->baud_idx = b[23];
        if (b[24] < APP_NSPAN) a->span_idx = b[24];
    }
    if (len >= 27) {
        if (b[25] < APP_NREC_INT) a->rec_int_idx = b[25];
        if (b[26] <= 1) a->rec_manual = b[26];
    }
    if (len >= 28 && b[27] >= APP_DIODE_TH_MIN && b[27] <= APP_DIODE_TH_MAX) a->diode_th_dv = b[27];
    /* byte 28 (auto-hold) ignored: not restored across power cycles */
    if (len >= 30 && b[29] < APP_NBAR) a->bargraph = b[29];
    if (len >= 34) {
        uint16_t hz = (uint16_t)(b[30] | b[31] << 8);
        if (hz >= SND_PITCH_MIN && hz <= SND_PITCH_MAX) a->snd.pitch_hz = hz;
        if (b[32] >= SND_VOL_MIN && b[32] <= 100) a->snd.volume = b[32];
        if (b[33] < SND_NSTYLE) sound_style(&a->snd, (snd_style_t)b[33]);
    }
    if (len >= 39) {
        a->snd.attack_ms = b[34];
        a->snd.release_ms = (uint16_t)(b[35] | b[36] << 8);
        a->snd.glide_pct = (int8_t)b[37];
        a->snd.click_ms = b[38];
    }
    sound_sanitise(&a->snd);
    if (len >= 41) {
        uint16_t lead = (uint16_t)(b[39] | b[40] << 8);
        if (lead <= APP_RTD_LEAD_MAX_MOHM) a->rtd_lead_mohm = lead;
    }
    if (len >= 42) {
        int8_t off = (int8_t)b[41];
        if (off >= -APP_CJ_OFFSET_MAX && off <= APP_CJ_OFFSET_MAX) a->cj_offset_dc = off;
    }
    if (len >= 43 && b[42] <= 1) a->rec_roll = b[42];
    if (len >= 44 && b[43] <= 1) a->terminal = b[43];
    if (len >= 45 && b[44] < SND_NPAT) a->snd.pattern = (snd_pat_t)b[44];
    if (len >= 46 && b[45] < APP_NGAUGE) a->batt_gauge = b[45];
    if (len >= 47 && b[46] <= 1) a->wifi_on = b[46];
    if (len >= 48 && (b[47] == 0 || (b[47] >= SND_VOL_MIN && b[47] <= 100))) a->snd.click_vol = b[47];
    /* byte 48 was the F5 shortcut: F5 is always "More" now, so it is ignored */
    if (len >= 50 && b[49] <= 1) a->fixed_digits = b[49];
    if (len >= 51 && b[50] < PWR_NAUTO) a->auto_off_idx = b[50];
    if (len >= 52 && b[51] <= 1) a->low_batt_off = b[51];
    if (len >= 53 && b[52] < APP_NSERIAL) a->serial_show = b[52];
    if (len >= 54 && b[53] <= 1) a->hires = b[53];
    if (len >= 56) {
        int16_t ref = (int16_t)(b[54] | b[55] << 8);
        if (ref >= -APP_DB_REF_MAX_CENTI && ref <= APP_DB_REF_MAX_CENTI) a->db_ref_centi = ref;
    }
    /* Shared fields (the record map).  The old 232-byte shelf card had other
     * data there, so the helper skips it by length; a shorter record applies
     * only the bytes it contains and leaves newer fields at their current
     * values. */
    (void)settings_extra_apply(a->extra, SETTINGS_EXTRA_BYTES, b, len);
}
