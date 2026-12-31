/* Generated from lib/app/settings_record.map by scripts/record-map.py.
 * Do not edit by hand: change the map and run
 *   python3 scripts/record-map.py --emit
 * (--add updates both the map and this file).
 *
 * The record starts with 56 legacy preference bytes (settings.c); the
 * shared bytes after them live in app_t.extra.  The REC_* bit offsets
 * below are inside the shared bytes, i.e. record bit minus 56 * 8.
 */
#ifndef APP_SETTINGS_RECORD_MAP_H
#define APP_SETTINGS_RECORD_MAP_H

#include <stdbool.h>
#include <stdint.h>

#define SETTINGS_SHARED_BASE 56u
#define SETTINGS_EXTRA_BYTES 20u
#define SETTINGS_FULL_LEN (SETTINGS_SHARED_BASE + SETTINGS_EXTRA_BYTES)
#define SETTINGS_NFIELDS 4u

/* Field descriptor flags. */
#define SETTINGS_FIELD_SIGNED 0x01u
#define SETTINGS_FIELD_PER_FN 0x02u
#define SETTINGS_FIELD_PER_SCR 0x04u

/* One stored field a menu row can edit (lib/app/panel.c). */
typedef struct {
    uint16_t bit;    /* bit offset in the shared bytes */
    uint8_t  bits;   /* width of one element, 1..32 */
    uint8_t  stride; /* bits from one element to the next */
    uint8_t  count;  /* elements; 1 for a plain field */
    uint8_t  flags;  /* SETTINGS_FIELD_* */
} settings_field_t;

/* Shared fields, generated from the map.  Empty map: one dummy entry,
 * SETTINGS_NFIELDS == 0. */
extern const settings_field_t settings_fields[];
#define SETTINGS_FIELDS_INIT { \
    [0] = { .bit = 0u, .bits = 16u, .stride = 16u, .count = 9u, .flags = 0x04u }, /* alarm_th */ \
    [1] = { .bit = 144u, .bits = 1u, .stride = 1u, .count = 9u, .flags = 0x04u }, /* alarm_armed */ \
    [2] = { .bit = 153u, .bits = 1u, .stride = 1u, .count = 3u, .flags = 0x00u }, /* alarm_sign */ \
    [3] = { .bit = 156u, .bits = 1u, .stride = 1u, .count = 1u, .flags = 0x00u }, /* alarm_powerup */ \
}

#define SETTINGS_EXTRA_DEFAULTS_INIT { 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 16u }

#define REC_FIELD_ALARM_TH 0u
#define REC_ALARM_TH_BIT 0u
#define REC_ALARM_TH_BITS 16u
#define REC_ALARM_TH_STRIDE 16u
#define REC_ALARM_TH_COUNT 9u
#define REC_ALARM_TH_FLAGS 0x04u
#define REC_ALARM_TH_DEFAULT 0

#define REC_FIELD_ALARM_ARMED 1u
#define REC_ALARM_ARMED_BIT 144u
#define REC_ALARM_ARMED_BITS 1u
#define REC_ALARM_ARMED_STRIDE 1u
#define REC_ALARM_ARMED_COUNT 9u
#define REC_ALARM_ARMED_FLAGS 0x04u
#define REC_ALARM_ARMED_DEFAULT 0

#define REC_FIELD_ALARM_SIGN 2u
#define REC_ALARM_SIGN_BIT 153u
#define REC_ALARM_SIGN_BITS 1u
#define REC_ALARM_SIGN_STRIDE 1u
#define REC_ALARM_SIGN_COUNT 3u
#define REC_ALARM_SIGN_FLAGS 0x00u
#define REC_ALARM_SIGN_DEFAULT 0

#define REC_FIELD_ALARM_POWERUP 3u
#define REC_ALARM_POWERUP_BIT 156u
#define REC_ALARM_POWERUP_BITS 1u
#define REC_ALARM_POWERUP_STRIDE 1u
#define REC_ALARM_POWERUP_COUNT 1u
#define REC_ALARM_POWERUP_FLAGS 0x00u
#define REC_ALARM_POWERUP_DEFAULT 1

/* Type bits, LSB first; n is 1..32.  With constant arguments these
 * fold into a load, shift and mask. */
static inline uint32_t settings_bits_get(const uint8_t *b, uint16_t bit, uint8_t n)
{
    if (n == 0u) return 0u;
    uint64_t raw = 0;
    uint8_t shift = (uint8_t)(bit & 7u);
    uint8_t bytes = (uint8_t)((shift + n + 7u) >> 3);
    for (uint8_t i = 0; i < bytes; i++)
        raw |= (uint64_t)b[(bit >> 3) + i] << (8u * i);
    uint32_t v = (uint32_t)(raw >> shift);
    return n < 32u ? v & ((1u << n) - 1u) : v;
}

static inline void settings_bits_set(uint8_t *b, uint16_t bit, uint8_t n, uint32_t v)
{
    if (n == 0u) return;
    uint64_t keep = ((uint64_t)1u << n) - 1u;
    uint8_t shift = (uint8_t)(bit & 7u);
    uint8_t bytes = (uint8_t)((shift + n + 7u) >> 3);
    uint64_t field = keep << shift;
    uint64_t raw = ((uint64_t)(v & (uint32_t)keep)) << shift;
    for (uint8_t i = 0; i < bytes; i++) {
        uint8_t m = (uint8_t)(field >> (8u * i));
        uint8_t x = (uint8_t)(raw >> (8u * i));
        b[(bit >> 3) + i] = (uint8_t)((b[(bit >> 3) + i] & (uint8_t)~m) | (x & m));
    }
}

static inline bool settings_bit_get(const uint8_t *b, uint16_t bit)
{
    return ((b[bit >> 3] >> (bit & 7u)) & 1u) != 0u;
}

static inline void settings_bit_set(uint8_t *b, uint16_t bit, bool on)
{
    uint8_t m = (uint8_t)(1u << (bit & 7u));
    if (on) b[bit >> 3] |= m;
    else    b[bit >> 3] &= (uint8_t)~m;
}

static inline uint32_t settings_field_get(const uint8_t *b, const settings_field_t *f,
                                          uint8_t idx)
{
    if (!f || idx >= f->count) return 0u;
    return settings_bits_get(b, (uint16_t)(f->bit + (uint16_t)idx * f->stride), f->bits);
}

static inline void settings_field_set(uint8_t *b, const settings_field_t *f,
                                      uint8_t idx, uint32_t v)
{
    if (!f || idx >= f->count) return;
    settings_bits_set(b, (uint16_t)(f->bit + (uint16_t)idx * f->stride), f->bits, v);
}

static inline int32_t settings_field_get_signed(const uint8_t *b,
                                                const settings_field_t *f, uint8_t idx)
{
    uint32_t v = settings_field_get(b, f, idx);
    uint8_t n = f ? f->bits : 0u;
    if (n == 0u || n >= 32u) return (int32_t)v;
    if (v & (1u << (n - 1u))) v |= ~((1u << n) - 1u);
    return (int32_t)v;
}

#endif
