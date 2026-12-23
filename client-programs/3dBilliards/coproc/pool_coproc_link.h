/*
 * pool_coproc_link.h - Unified ESP8266 Coprocessor (0xA5) + UzeNet PA7 (0x7E)
 *                      high-speed UART transport & CCC delta framebuffer streamer.
 */
#ifndef POOL_COPROC_LINK_H
#define POOL_COPROC_LINK_H

#include <stdint.h>
#include "pool_ccc_config.h"
#include "../network/vendor/uzenet_coproc.h"

typedef struct {
    uint8_t  ready;       /* 1 if coprocessor responded to PING */
    uint8_t  pa7_mux;     /* 1 if running inside PA7 0x7E/0xA5 muxed session */
    uint8_t  turbo_358;   /* 1 if 3.58 Mbaud standalone turbo active */
    uint8_t  delta_cap;   /* 1 if COPROC_EXT_CAP_CCC_DELTA supported */
    uint8_t  init_err;    /* 0=OK, 1=PA7_FAIL, 2=PING_FAIL, 3=BAUD_FAIL, 4=FB_FAIL */
    uint8_t  fb_band_h;   /* Active ESP FB band height: 84, 44, 28, 16, or 12 */
    uint8_t  setup_stage; /* 1=RESET 2=WOOD 3=FELT 4=FBCFG 5=READ */
    uint8_t  last_op;     /* Last coproc response opcode (0=timeout) */
    uint8_t  last_err;    /* Last COPROC_RSP_ERROR err_code (0xFF=none) */
    uint16_t ubrr;        /* active UBRR0 value */
    uint16_t err_count;
} PoolCoprocInfo;

extern PoolCoprocInfo g_coproc;

/* Shared 384-byte scratch buffer (used by 3D op builder, CCC delta streamer & HUD rows) */
extern uint8_t g_shared_scratch[384];

/* Initialize ESP8266 link:
 *  1) Tries PA7 binary entry (9600/115200 -> 1.79 Mbaud UM_SET_BAUD -> 0xA5 PING)
 *     so both online UzeNet (0x7E) and Coprocessor (0xA5) share one link.
 *  2) Falls back to standalone AT+COPROC=1,0 (3.58 / 1.79 Mbaud) for offline play. */
uint8_t pool_coproc_init(void);

/* Configure 192x84 8bpp RGB332 framebuffer and upload wood/felt/font textures */
uint8_t pool_coproc_setup_scene(uint8_t clear_col);

/* Send a batched COPROC_CMD_FB_DRAW op stream and wait for ACK */
uint8_t pool_coproc_fb_draw(const uint8_t *ops, uint16_t ops_len);

/* Stream 21 CCC rows (192x84) into SPI RAM using delta-CCC or full CCC */
uint8_t pool_coproc_stream_ccc(uint32_t dst_fb_base, uint8_t dst_row0,
                               uint8_t row_count, uint8_t use_delta);

/* Dedicated VBlank PA7 UzeNet 0x7E pump window (safe alongside 0xA5 coproc) */
void pool_coproc_net_pump_window(void);

/* Bridge hooks for pool_net.c (replaces Uzebox kernel UART=3 ring) */
uint8_t  pool_coproc_net_tx(uint8_t byte);
int16_t  pool_coproc_net_rx(void);
uint8_t  pool_coproc_net_rx_free(void);
void     pool_coproc_net_pa7(uint8_t low);
uint8_t  pool_coproc_pa7_already_open(void);
uint16_t pool_coproc_active_ubrr(void);

#endif /* POOL_COPROC_LINK_H */
