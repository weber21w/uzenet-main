#ifndef AG_COPROC_H
#define AG_COPROC_H

#include <stdint.h>
#include "ag_config.h"
#include "uzenet_coproc.h"

typedef struct {
    uint8_t  ready;
    uint8_t  online_mux;   /* 1 when running muxed inside a PA7 UzeNet v4 session */
    uint8_t  fast_baud;    /* 0=boot/slow, 1=895k, 2=1.79M, 3=3.58M */
    uint8_t  has_ccc_delta;
    uint32_t capabilities;
    uint16_t arena_cap;
    uint16_t max_fb_pixels;
    uint16_t err_count;
} AgCoprocInfo;

extern AgCoprocInfo g_coproc_info;
extern uint8_t      g_shared_scratch[3u * ROW_BYTES + 16u];

/* Shared with video_ccc.S blank-line UART RX catcher */
extern volatile uint8_t g_uart_isr_catch_en;
extern volatile uint8_t g_uart_isr_q[16];
extern volatile uint8_t g_uart_isr_qh;
extern volatile uint8_t g_uart_isr_qt;

void    ag_coproc_uart_pump(void);
uint8_t ag_coproc_init_standalone(void);
void    ag_coproc_exit_standalone(void);
uint8_t ag_coproc_init_online_mux(uint16_t active_ubrr);
uint8_t ag_coproc_setup_3d_scene(void);

/* Streaming FB_DRAW batch builder (flushes automatically before 2048 B limit) */
void    ag_coproc_draw_begin(void);
void    ag_coproc_draw_append(const void *op_bytes, uint8_t len);
uint8_t ag_coproc_draw_flush(void);

/* Stream 192x84 256-color CCC rows (delta or full) into SPI RAM dst_fb_base */
uint8_t ag_coproc_stream_ccc(uint32_t dst_fb_base, uint8_t dst_row0,
                             uint16_t src_y0, uint8_t row_count, uint8_t force_full);

/* Low-level UART helpers shared with online PA7 UzeNet v4 transport */
void    ag_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx);
void    ag_uart_rx_flush(void);
void    ag_uart_tx_u8(uint8_t b);
int16_t ag_uart_rx_pop(void);
uint8_t ag_uart_rx_count(void);

#endif
