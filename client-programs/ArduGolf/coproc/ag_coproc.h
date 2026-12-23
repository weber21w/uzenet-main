/*
 * ag_coproc.h - ESP8266 Coprocessor transport (standalone + online PA7 mux)
 *               and 160x88 16-color 4bpp RLE framebuffer streamer for ArduGolf.
 */
#ifndef AG_COPROC_H
#define AG_COPROC_H

#include <stdint.h>
#include "ag_config.h"
#include "uzenet_coproc.h"

typedef struct {
    uint8_t  ready;
    uint8_t  online_mux;
    uint8_t  fast_baud;     /* 0=9600/boot, 1=894.9k, 2=1.79M, 3=3.58M */
    uint16_t err_count;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint32_t max_fb_pixels;
} AgCoprocInfo;

extern AgCoprocInfo g_coproc_info;
extern volatile uint8_t g_uart_isr_catch_en;

/* Shared 768 B scratch buffer (reused across RLE RX, HUD, SD pack, and 3D sort) */
extern uint8_t g_shared_scratch[768];

uint8_t ag_coproc_init_standalone(void);
void    ag_coproc_exit_standalone(void);
uint8_t ag_coproc_init_online_mux(uint16_t active_ubrr);

uint8_t ag_coproc_setup_3d_scene(void);

void    ag_coproc_draw_begin(void);
void    ag_coproc_draw_append(const void *op_bytes, uint8_t len);
uint8_t ag_coproc_draw_flush(void);

/* Stream 16-color 4bpp RLE scanlines from ESP8266 FB into SPI RAM framebuffer. */
uint8_t ag_coproc_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                  uint16_t src_y0, uint8_t line_count);

/* Low-level UART helpers shared with ArduGolfNet.c */
void    ag_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx);
void    ag_uart_rx_flush(void);
void    ag_uart_tx_u8(uint8_t b);
int16_t ag_uart_rx_pop(void);
uint8_t ag_uart_rx_count(void);
void    ag_coproc_uart_pump(void);

#endif /* AG_COPROC_H */
