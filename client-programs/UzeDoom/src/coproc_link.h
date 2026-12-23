/*
 * coproc_link.h - ATmega644 <-> ESP8266 UzeNet Coprocessor link for UzeDoom 16-Color 4bpp.
 *
 * Uses pure non-AT PA7 binary entry + AT+COPROC arena/FB co-negotiation,
 * 4bpp packed framebuffer (COPROC_FB_FLAG_PACKED_4BPP, 160x100 = 8,000 B!),
 * COPROC_CMD_PORTAL_RENDER, COPROC_CMD_FB_DRAW overlays, and VBLANK-safe
 * 4bpp RLE (0 B fb_prev on ESP8266) / DIRTY_XOR (high-RAM ESP32) streaming.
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
    uint8_t  fb_ready;     /* 1=4bpp FB_CONFIG(VIEW_W,fb_h) + tx_scratch verified in ESP DRAM */
    uint8_t  fb_h;         /* active 4bpp FB height in px (84/76/72/64) */
    uint8_t  fb_y_start;   /* vertically centered scanline start inside VIEW_Y_START..91 */
    uint8_t  last_err_code;/* last COPROC_RSP_ERROR code (0xFE=timeout) */
    uint8_t  has_portal_3d;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint16_t max_fb_pixels;
    uint16_t err_count;
} CoprocLinkInfo;

extern CoprocLinkInfo g_coproc_info;

/* Boot PA7/AT+COPROC, co-negotiate arena + 4bpp FB, step up baud, verify CAP_PORTAL_3D. */
uint8_t coproc_link_init(void);

/* Reset arena & ensure 4bpp packed framebuffer (160x100) is ready. */
uint8_t coproc_link_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col);

/* Upload a SPI RAM buffer (e.g., SD-loaded map geometry) into an arena slot in ACKed chunks. */
uint8_t coproc_link_upload_spiram(uint8_t slot_id, uint8_t buf_type,
                                  uint32_t spiram_addr, uint16_t total_bytes);

/* Upload a single RAM chunk into an arena slot (used when streaming assets directly from SD). */
uint8_t coproc_link_upload_chunk(uint8_t slot_id, uint8_t buf_type,
                                 uint16_t byte_offset, uint16_t total_bytes,
                                 const void *ram_src, uint16_t chunk_len, uint8_t is_last);

/* Expand a 4bpp nibble-packed weapon sheet from SPI RAM into 4bpp index-per-byte for Slot 9. */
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

/* Pipelined FB_DRAW: send ops immediately, then collect 6-byte ACK at VBLANK. */
void coproc_link_fb_draw_begin(const uint8_t *ops, uint16_t ops_len);
uint8_t coproc_link_fb_draw_wait(void);
uint8_t coproc_link_fb_draw_sync(const uint8_t *ops, uint16_t ops_len);

/* Stream full progressive 128x80 4bpp frame via zero-drop live overlapped UART->SPI (3.58M). */
uint8_t coproc_link_stream_4bpp_progressive(uint32_t dst_fb_base, uint8_t dst_y0,
                                            uint8_t line_count);

/* Stream one 4bpp field (even or odd lines, 64 B/line, 0 B fb_prev) via zero-drop buffered RAW.
 * When dup_pair != 0 (fast motion/turning), writes each received line to both y and y+1 for
 * zero-combing 25+ FPS motion on real ESP8266; when still, alternates even/odd for full 80p! */
uint8_t coproc_link_stream_4bpp_field(uint32_t dst_fb_base, uint8_t dst_y0,
                                      uint8_t line_count, uint8_t odd, uint8_t dup_pair);

/* Drain any pending UART0 RX byte into the 16-byte software ring. */
void coproc_link_uart_pump(void);

#endif /* UZEDOOM_COPROC_LINK_H */
