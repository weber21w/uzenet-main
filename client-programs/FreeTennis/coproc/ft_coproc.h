#ifndef FT_COPROC_H
#define FT_COPROC_H

#include <stdint.h>
#include "ft_config.h"
#include "uzenet_coproc.h"

typedef struct {
    uint8_t  ready;
    uint8_t  online_mux;
    uint8_t  fast_baud;     /* 0 = 9600/115k/149k, 1 = 895k, 2 = 1.79M */
    uint8_t  sprites_loaded;
    uint16_t err_count;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint16_t max_fb_pixels;
} FtCoprocInfo;

extern FtCoprocInfo g_coproc_info;

extern volatile uint8_t g_uart_isr_catch_en;
extern volatile uint8_t g_uart_isr_q[256];
extern volatile uint8_t g_uart_isr_qh;
extern volatile uint8_t g_uart_isr_qt;

/* Shared 768 B scratch (SD sector buffer, HUD band builder, RLE RX buffer). */
extern uint8_t g_shared_scratch[768];

void    ft_coproc_uart_pump(void);
uint8_t ft_coproc_init_standalone(void);
void    ft_coproc_exit_standalone(void);
uint8_t ft_coproc_init_online_mux(uint16_t active_ubrr);

uint8_t ft_coproc_setup_3d_scene(void);
uint8_t ft_coproc_upload_sprites(void);

void    ft_coproc_draw_begin(void);
void    ft_coproc_draw_append(const void *op_bytes, uint8_t len);
uint8_t ft_coproc_draw_flush(void);

uint8_t ft_coproc_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                  uint16_t src_y0, uint8_t line_count);

/* Low-level UART helpers shared with FreeTennisNet.c */
void    ft_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx);
void    ft_uart_rx_flush(void);
void    ft_uart_tx_u8(uint8_t b);
int16_t ft_uart_rx_pop(void);
uint8_t ft_uart_rx_count(void);

#endif /* FT_COPROC_H */
