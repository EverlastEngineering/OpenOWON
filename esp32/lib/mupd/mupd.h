/* The ESP32's meter installer: OWON's bootloader protocol, ported from
 * scripts/serial-update.py with the same checks (docs/bootloader.md).
 *
 *   `start`, repeated            -> 7     (late 7s to starts in flight drained)
 *   area 0x05 (application)      -> 7     (after the ~2.5 s erase)
 *   pack count, one byte         -> 7
 *   each 10,240-byte pack        -> 7     (the last padded with 0xFF)
 *   0x14                                  the new firmware starts
 *
 * There is no way to send another area: no function takes one, and the
 * only area byte in this file is MUPD_AREA_APP. Area 2 is the factory
 * record (calibration).
 *
 * Getting into the bootloader:
 *   MUPD_ENTRY_DIAG_RESET  OpenOWON running: *IDN? must say OpenOWON, then
 *                          DIAG:RESET; nothing else is ever sent to stock
 *   MUPD_ENTRY_WIRE        the reset wire (CO5 RST): works from anything,
 *                          including an erased app area after a failed install
 *   MUPD_ENTRY_WAIT        keep calling for 120 s while the owner power-cycles
 * Non-blocking: feed received bytes to mupd_rx, call mupd_tick often.
 */
#ifndef MUPD_H
#define MUPD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MUPD_PACK        10240u
#define MUPD_AREA_APP    0x05u
#define MUPD_APP_BASE    0x08002800u
#define MUPD_OUR_LIMIT   0x08030000u      /* our data log starts here */
#define MUPD_STOCK_LIMIT 0x0803D800u      /* stock's log, prefs and the factory record */

typedef enum { MUPD_ENTRY_DIAG_RESET, MUPD_ENTRY_WIRE, MUPD_ENTRY_WAIT } mupd_entry_t;
typedef enum { MUPD_IDLE, MUPD_IDN, MUPD_RESET, MUPD_WIRE, MUPD_ENTER, MUPD_DRAIN,
               MUPD_AREA, MUPD_COUNT, MUPD_PACKS, MUPD_DONE, MUPD_FAILED } mupd_state_t;

typedef struct {
    void *ctx;
    void (*write)(void *ctx, const uint8_t *b, size_t n);
    uint32_t (*now_ms)(void *ctx);
    /* The reset wire: low=true pulls the GD32's NRST low, false releases it
     * (high impedance; never driven high). NULL: no wire fitted. */
    void (*reset_line)(void *ctx, bool low);
    void (*log)(void *ctx, const char *msg);           /* may be NULL */
} mupd_io_t;

typedef struct {
    const mupd_io_t *io;
    const uint8_t *img;
    size_t   len;
    int      npacks, pack;            /* packs acknowledged */
    mupd_state_t st;
    mupd_entry_t entry;
    uint32_t t, deadline, last_start, area_at;
    uint32_t erase_ms;                /* area byte to its ack: the erase */
    uint8_t  rx[256];
    size_t   rxn;
    bool     warned;
    char     err[160];
} mupd_t;

/* Packs, or -1 with the reason in why. restore: a stock image (may reach
 * MUPD_STOCK_LIMIT); else ours (must end before MUPD_OUR_LIMIT). */
int  mupd_check(const uint8_t *img, size_t len, bool restore, char *why, size_t cap);
/* The way back: stock V4.9.1, by SHA-256 (firmware/README.md). */
bool mupd_is_stock_way_back(const uint8_t *img, size_t len);
void mupd_sha256(const uint8_t *d, size_t n, uint8_t out[32]);
/* Does this install need the way back kept first (issue #75)? OpenOWON
 * over OpenOWON goes ahead without it: the meter is known to run ours, so
 * nothing about getting back to stock changes. From stock, from a meter
 * whose state is unknown, and for any stock restore: only with the way
 * back kept. false with the reason in why ("" when true). */
typedef enum { MUPD_METER_UNKNOWN, MUPD_METER_OURS, MUPD_METER_STOCK } mupd_meter_t;
#define MUPD_WAY_BACK_NEEDED "first keep the way back (stock V4.9.1) on the Link: Firmware, Choose a firmware file"
bool mupd_way_back_gate(mupd_meter_t meter, bool restore, bool way_back, char *why, size_t cap);
/* The same, a piece at a time (a file streamed from the network). */
typedef struct { uint32_t h[8]; uint64_t n; uint8_t buf[64]; } mupd_sha_t;
void mupd_sha_init(mupd_sha_t *s);
void mupd_sha_update(mupd_sha_t *s, const void *d, size_t n);
void mupd_sha_final(mupd_sha_t *s, uint8_t out[32]);

/* 0 started, -1 refused (state MUPD_FAILED, reason in mupd_error). */
int  mupd_start(mupd_t *u, const mupd_io_t *io, const uint8_t *img, size_t len, bool restore,
                mupd_entry_t entry);
void mupd_rx(mupd_t *u, const uint8_t *b, size_t n);
void mupd_tick(mupd_t *u);
mupd_state_t mupd_state(const mupd_t *u);
const char  *mupd_error(const mupd_t *u);

#endif
