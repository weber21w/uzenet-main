#ifndef SWOS_COPROC_H
#define SWOS_COPROC_H

#include <stdint.h>
#include "swos_config.h"
#include "uzenet_coproc.h"

typedef struct {
    uint8_t  ready;
    uint8_t  assets_loaded;
    uint8_t  fast_baud;     /* 0=9600, 1=894886, 2=1789772 */
    uint8_t  online_mux;    /* 1 when sharing UART0 with UzeNet v4 PA7 session */
    uint8_t  vm_started;    /* 0 -> reset_pc=1 on next VM_STEP */
    uint8_t  vm_last_err;
    uint16_t err_count;
    uint16_t vm_zoom_q8;    /* Live Q8.8 zoom reported back by swos_vm */
    uint32_t capabilities;
    uint32_t arena_cap;
    uint16_t max_fb_pixels;
} SwosCoprocInfo;

extern SwosCoprocInfo g_coproc_info;

/* Shared 768-byte scratch buffer (SD sector reads, HUD scanline, RLE row / UI ops) */
extern uint8_t g_shared_scratch[1024];

/* UART ISR catch ring (accessed by video_4bpp.S and swos_net.c) */
extern volatile uint8_t g_uart_isr_catch_en;
extern volatile uint8_t g_uart_isr_q[64];
extern volatile uint8_t g_uart_isr_qh;
extern volatile uint8_t g_uart_isr_qt;

void    swos_coproc_uart_pump(void);
void    swos_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx);
uint8_t swos_uart_rx_count(void);
int16_t swos_uart_rx_read(void);
uint8_t swos_vblank_safe(void);

uint8_t swos_coproc_init(void);
void    swos_coproc_exit_standalone(void);
uint8_t swos_coproc_init_online_mux(uint16_t active_ubrr);
uint8_t swos_coproc_upload_assets(void);
uint8_t swos_coproc_vm_step(const SwosVmFrame *frame, SwosVmOut *out);

/* Send a pre-built COPROC_CMD_FB_DRAW buffer (NO_ACK pipelined) */
uint8_t swos_coproc_fb_draw(const void *buf, uint16_t len);

/* Stateless 16-color 4bpp RLE streaming directly into SPI RAM back buffer. */
uint8_t swos_coproc_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                    uint16_t src_y0, uint8_t line_count,
                                    uint8_t dense_ui);

#endif /* SWOS_COPROC_H */
