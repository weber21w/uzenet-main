/*
 * coproc_link.h - ATmega644 <-> ESP8266 UzeNet Coprocessor link for UzeDoom.
 *
 * Uses AT+COPROC=1 with auto-negotiated 3.58 Mbaud turbo / 1.79 Mbaud fallback,
 * NO_CRC binary framing, PROGMEM chunked arena uploads, COPROC_CMD_PORTAL_RENDER,
 * COPROC_CMD_FB_DRAW overlays, and scanline-safe COPROC_FB_PACK_CCC streaming
 * directly into double-buffered 128 KiB SPI RAM.
 */
#ifndef UZEDOOM_COPROC_LINK_H
#define UZEDOOM_COPROC_LINK_H

#include <stdint.h>
#include "../../../custom-firmware/include/uzenet_coproc.h"
#include "uzedoom_config.h"

typedef struct {
    uint8_t  ready;
    uint8_t  turbo_358;
    uint8_t  baud_mode;    /* 0=BOOT, 1=447K, 2=895K, 3=1.79M, 4=3.58M */
    uint8_t  pa7_mux;      /* 1=entered via pure non-AT PA7 binary 0x7E/0xA5 mux */
    uint8_t  init_err;     /* 0=OK, 1=PA7_FAIL, 2=PING_FAIL, 3=BAUD_FAIL */
    uint8_t  fb_ready;     /* 1=FB_CONFIG(VIEW_W,fb_h) + tx_scratch verified in ESP DRAM */
    uint8_t  fb_h;         /* active FB height in px (84/72/64/56/48/44/40) */
    uint8_t  fb_row_start; /* vertically centered CCC block row start inside VIEW_ROW_START..22 */
    uint8_t  last_err_code;/* last COPROC_RSP_ERROR code (0xFE=timeout) */
    uint8_t  has_portal_3d;
    uint8_t  has_ccc_delta;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint16_t max_fb_pixels;
    uint16_t err_count;
} CoprocLinkInfo;

extern CoprocLinkInfo g_coproc_info;

/* Boot AT+COPROC=1, negotiate 3.58M/1.79M baud, verify PING & CAP_PORTAL_3D. */
uint8_t coproc_link_init(void);

/* Reset arena & configure internal 8bpp RGB332 framebuffer (192x84). */
uint8_t coproc_link_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col);

/* Upload a SPI RAM buffer (e.g., SD-loaded map geometry) into an arena slot in safe chunks. */
uint8_t coproc_link_upload_spiram(uint8_t slot_id, uint8_t buf_type,
                                  uint32_t spiram_addr, uint16_t total_bytes);

/* Upload a single RAM chunk into an arena slot (used when streaming assets directly from SD). */
uint8_t coproc_link_upload_chunk(uint8_t slot_id, uint8_t buf_type,
                                 uint16_t byte_offset, uint16_t total_bytes,
                                 const void *ram_src, uint16_t chunk_len, uint8_t is_last);

/* Expand a 4bpp nibble-packed weapon sheet from SPI RAM into 8bpp RGB332 on the fly. */
uint8_t coproc_link_upload_weapon_spiram(uint8_t slot_id, uint32_t spiram_4bpp_addr,
                                         const uint8_t *pgm_pal16, uint16_t out_bytes);

/* Patch a small SRAM slice inside an existing arena slot (e.g., moving door/lift sector). */
uint8_t coproc_link_patch_ram(uint8_t slot_id, uint8_t buf_type,
                              uint16_t byte_offset, uint16_t total_bytes,
                              const void *ram_src, uint16_t patch_len);

/* Fire COPROC_CMD_PORTAL_RENDER + trailing billboards (NO_ACK so FB_DRAW follows immediately). */
void coproc_link_portal_render(const coproc_cmd_portal_render_t *cmd,
                               const coproc_portal_sprite_t *sprites,
                               uint8_t sprite_count);

/* Pipelined FB_DRAW: send ops immediately (ESP renders in parallel during active video),
 * then call coproc_link_fb_draw_wait() at start of VBLANK to collect the 6-byte ACK. */
void coproc_link_fb_draw_begin(const uint8_t *ops, uint16_t ops_len);
uint8_t coproc_link_fb_draw_wait(void);

/* Send batched COPROC_CMD_FB_DRAW ops and wait for the 6-byte ACK (ESP finished rendering!). */
uint8_t coproc_link_fb_draw_sync(const uint8_t *ops, uint16_t ops_len);

/* Stream `row_count` 4-line CCC block rows (from `src_y0` in ESP FB) directly into
 * SPI RAM framebuffer `dst_fb_base` starting at block row `dst_row0`. */
uint8_t coproc_link_stream_ccc_rows(uint32_t dst_fb_base, uint8_t dst_row0,
                                    uint16_t src_y0, uint8_t row_count);

/* Delta-compressed CCC stream (COPROC_FB_PACK_CCC | COPROC_FB_READ_DELTA):
 * updates only changed 4x4 CCC blocks in `dst_fb_base` strictly inside blanking! */
uint8_t coproc_link_stream_ccc_delta(uint32_t dst_fb_base, uint8_t dst_row0,
                                     uint16_t src_y0, uint8_t row_count);

/* Drain any pending UART0 RX byte into the 16-byte software ring (safe during VBLANK wait). */
void coproc_link_uart_pump(void);

#endif /* UZEDOOM_COPROC_LINK_H */
