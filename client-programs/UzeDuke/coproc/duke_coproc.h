/*
 * duke_coproc.h - Dual-mode ATmega644 <-> ESP8266 Coprocessor transport for UzeDuke
 *                 (160x84 2bpp Bayer-Dithered Grayscale + Stateless RLE Streaming).
 *
 * Supports BOTH:
 *   1. Standalone AT+COPROC=1,0 (3.58 Mbaud turbo / 1.79 Mbaud / 895k fallback,
 *      with Hayes +++ escape for saved-translink ESP modules)
 *   2. Online PA7 idle-boundary 0x7E/0xA5 muxing inside an active 4-player
 *      UzeNet v4 session (894,886 bps / 149,148 / 115,200 fallback)
 */
#ifndef UZEDUKE_COPROC_H
#define UZEDUKE_COPROC_H

#include <stdint.h>
#include "uzenet_coproc.h"
#include "uzeduke_config.h"

typedef struct {
    uint8_t  ready;
    uint8_t  online_mux;
    uint8_t  baud_tier;      /* 3=3.58M, 2=1.79M, 1=895k, 0=149k/115k/9600 */
    uint8_t  has_portal_3d;
    uint8_t  has_ccc_delta;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint16_t max_fb_pixels;
    uint16_t err_count;
} DukeCoprocInfo;

extern DukeCoprocInfo   g_coproc_info;
extern uint8_t          g_shared_scratch[768];

/* Shared with video_ccc.S (64-byte blank-line UART RX catch ring) */
extern volatile uint8_t g_uart_isr_catch_en;
extern volatile uint8_t g_uart_isr_q[64];
extern volatile uint8_t g_uart_isr_qh;
extern volatile uint8_t g_uart_isr_qt;

/* Low-level UART helpers shared with network/DukeNet.c */
void    duke_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx);
void    duke_uart_rx_flush(void);
void    duke_uart_tx_u8(uint8_t b);
int16_t duke_uart_rx_pop(void);
uint8_t duke_uart_rx_count(void);
void    duke_coproc_uart_pump(void);

/* Standalone vs Online PA7 Mux lifecycle */
uint8_t duke_coproc_init_standalone(void);
void    duke_coproc_exit_standalone(void);
uint8_t duke_coproc_init_online_mux(uint16_t active_ubrr);

/* Arena & Packed 2bpp Framebuffer setup */
uint8_t duke_coproc_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col);
uint8_t duke_coproc_upload_pgm(uint8_t slot_id, uint8_t buf_type,
                               const void *pgm_src, uint16_t total_bytes);
uint8_t duke_coproc_upload_spiram(uint8_t slot_id, uint8_t buf_type,
                                  uint32_t spiram_addr, uint16_t total_bytes);
uint8_t duke_coproc_upload_weapon_4bpp(uint8_t slot_id, const uint8_t *pgm_4bpp,
                                       const uint8_t *pgm_pal16, uint16_t out_bytes);
uint8_t duke_coproc_patch_ram(uint8_t slot_id, uint8_t buf_type,
                              uint16_t byte_offset, uint16_t total_bytes,
                              const void *ram_src, uint16_t patch_len);

/* Pipelined 3D Portal Render + 2D FB_DRAW Overlays */
void    duke_coproc_portal_render(const coproc_cmd_portal_render_t *cmd,
                                  const coproc_portal_sprite_t *sprites,
                                  uint8_t sprite_count);
void    duke_coproc_fb_draw_begin(const uint8_t *ops, uint16_t ops_len);
uint8_t duke_coproc_fb_draw_wait(void);
uint8_t duke_coproc_fb_draw_sync(const uint8_t *ops, uint16_t ops_len);

/* High-speed Stateless 2bpp RLE Streaming directly into SPI RAM (18 cyc/byte ASM!) */
uint8_t duke_coproc_stream_2bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                    uint16_t src_y0, uint8_t line_count);

/* Hardware TRNG seed from ESP8266 coprocessor (COPROC_CMD_STATE_HASH) */
uint16_t duke_coproc_trng16(void);

#endif /* UZEDUKE_COPROC_H */
