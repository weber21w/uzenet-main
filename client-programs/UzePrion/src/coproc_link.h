/*
 * coproc_link.h - ATmega644 <-> ESP8266 UzeNet Coprocessor link for UzePrion.
 *
 * Handles AT+COPROC=1 (28 KiB / 24 KiB arena), 3.58/1.79 Mbaud negotiation,
 * VM_CODE/VM_DATA PROGMEM upload, VM_STEP execution, scanline-safe CCC delta
 * streaming into SPI RAM, and live UMX1 networking via COPROC_CMD_UMX_IO.
 */
#ifndef UZEPRION_COPROC_LINK_H
#define UZEPRION_COPROC_LINK_H

#include <stdint.h>
#include "../../../custom-firmware/include/uzenet_coproc.h"
#include "uzeprion_config.h"

/* Must match vm/prion_vm.c vm_in_t (12 bytes) */
typedef struct __attribute__((packed)) {
    uint16_t p1_in;
    uint16_t p2_in;
    uint8_t  mode;       /* 0=1P, 1=2P_COOP, 2=2P_VS */
    uint8_t  local_seat; /* 0=P1 cam, 1=P2 cam */
    uint8_t  cmd;        /* 0=tick+render, 1=reset+render, 2=attract */
    uint8_t  flags;
    uint32_t seed;
} PrionVmIn;

/* Must match vm/prion_vm.c vm_out_t (24 bytes) */
typedef struct __attribute__((packed)) {
    uint16_t score;
    uint16_t p2_score;
    uint8_t  wave;
    uint8_t  lives;
    uint8_t  missiles;
    uint8_t  fuel;
    uint8_t  altitude;
    uint8_t  infected_pct;
    uint8_t  enemies_left;
    uint8_t  sfx_mask;
    uint8_t  p2_lives;
    uint8_t  p2_fuel;
    uint8_t  game_state;
    uint8_t  gravity_lvl;
    uint16_t tick_cnt;
    uint16_t bonus_score;
    int16_t  cam_tx;
    int16_t  cam_tz;
} PrionVmOut;

typedef struct {
    uint8_t  ready;
    uint8_t  turbo_358;
    uint8_t  baud_mode;    /* 0=boot, 1=447K, 2=895K, 3=1.79M, 4=3.58M */
    uint8_t  pa7_mux;
    uint8_t  has_vm;
    uint8_t  has_ccc_delta;
    uint8_t  has_umx;
    uint8_t  zero_latency;
    uint8_t  esp_fast;
    uint8_t  vm_kick_line;
    uint8_t  fb_band_h;    /* 84 (1-band, 16K), 44 (2-band, 8.4K), or 28 (3-band, 5.4K) */
    uint8_t  init_err;     /* diagnostic stage code on init/load failure */
    uint32_t capabilities;
    uint32_t arena_cap;
    uint16_t max_fb_pixels;
    uint16_t err_count;
} CoprocLinkInfo;

extern CoprocLinkInfo g_coproc_info;
extern uint8_t g_shared_scratch[528u];

uint8_t coproc_link_init(void);
uint8_t coproc_link_load_vm(void);
uint8_t coproc_link_vm_step(const PrionVmIn *in, PrionVmOut *out, uint8_t reset_pc);
/* Pipelined VM_STEP: kick ESP8266 VM during active video, then collect at VBLANK! */
void    coproc_link_vm_step_begin(const PrionVmIn *in, uint8_t reset_pc);
uint8_t coproc_link_vm_step_wait(PrionVmOut *out);
uint8_t coproc_link_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                    uint16_t src_y0, uint8_t line_count);
uint8_t coproc_link_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                           const void *tx_data, uint16_t tx_len,
                           coproc_rsp_umx_io_t *rsp_out,
                           uint8_t *rx_buf, uint16_t rx_cap, uint16_t *rx_len);
void    coproc_link_uart_pump(void);

#endif /* UZEPRION_COPROC_LINK_H */
