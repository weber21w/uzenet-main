#pragma once
#include <stdint.h>
#include "coproc/uzenet_coproc.h"

/* GrubWars ESP8266 Coprocessor (0xA5) + UzeNet PA7 (0x7E) unified transport.
 *
 * Online PA7 DRAM budget (real ESP8266 ~28 KiB free heap):
 *   ctx+rx:      ~2.8 KiB
 *   arena:        8.5 KiB (VM_CODE + VM_DATA w/ 3,240B 216x120 2x2 AI mask + PROC_GEN)
 *   4bpp FB:      6.5 KiB (432 x 30 packed 4bpp band = 216 B/row x 30 rows)
 *   scratch:     <=2.0 KiB
 *   Total:      ~19.8 KiB <= 28 KiB real hardware safe!
 */

#define GW_COPROC_BAND_W       432u
#define GW_COPROC_BAND_H       30u
#define GW_COPROC_BAND_COUNT   8u   /* 8 x 30 = 240 world height */

#define GW_SLOT_VM_CODE        0u
#define GW_SLOT_VM_DATA        1u
#define GW_SLOT_PROC_MAP       2u

typedef struct {
    uint8_t  ready;
    uint8_t  pa7_mux;
    uint8_t  init_err;
    uint8_t  vm_ready;
    uint16_t ubrr;
    uint32_t caps;
    uint16_t err_count;
} GwCoprocInfo;

extern GwCoprocInfo g_gw_coproc;
extern uint8_t g_gw_coproc_scratch[336];
extern uint8_t g_gw_video_active;

uint8_t  gw_coproc_init(void);
uint8_t  gw_coproc_arena_reset(void);
uint8_t  gw_coproc_arena_load_ram(uint8_t slot, uint8_t type, uint16_t total_bytes,
                                  uint16_t off, const uint8_t *src, uint16_t len);
uint8_t  gw_coproc_arena_load_pgm(uint8_t slot, uint8_t type, uint16_t total_bytes,
                                  uint16_t off, const uint8_t *pgm_src, uint16_t len);

/* Procedural generation (COPROC_CMD_PROC_GEN = 0x19) */
uint8_t  gw_coproc_proc_gen(uint8_t dst_slot, uint8_t mode, uint8_t w, uint8_t h,
                            uint8_t p0, uint8_t p1, uint32_t seed,
                            uint8_t *out_buf, uint16_t out_cap);

/* Packed 4bpp framebuffer band rendering & RLE streaming to SPI RAM */
uint8_t  gw_coproc_fb_config_band(uint8_t clear_col);
uint8_t  gw_coproc_fb_draw(const uint8_t *ops, uint16_t len);
uint8_t  gw_coproc_fb_stream_band_to_spiram(uint16_t world_y0, uint8_t lines);

/* Bytecode VM (COPROC_CMD_VM_CONFIG / VM_STEP) */
uint8_t  gw_coproc_vm_config(uint16_t entry_pc, uint16_t stack_top);
uint8_t  gw_coproc_vm_step(uint16_t fuel, uint8_t reset_pc,
                           uint16_t in_off, const void *in_data, uint16_t in_len,
                           uint16_t out_off, void *out_data, uint16_t out_len,
                           uint8_t *out_status);
uint8_t  gw_coproc_vm_run_to_yield(uint8_t max_steps,
                                   uint16_t in_off, const void *in_data, uint16_t in_len,
                                   uint16_t out_off, void *out_data, uint16_t out_len);

/* Physics particle batch (COPROC_CMD_PHYS_BATCH = 0x18) */
uint8_t  gw_coproc_phys_batch(const coproc_cmd_phys_batch_t *cfg,
                              coproc_phys_body_t *bodies, uint8_t count);

/* Deterministic FNV-1a state hash (COPROC_CMD_STATE_HASH = 0x0D) */
uint8_t  gw_coproc_state_hash(uint32_t *out_hash, uint32_t *out_trng);

/* PA7 0x7E UzeNet bridge hooks for gw_net.c */
void     gw_coproc_net_pump_vblank(void);
uint8_t  gw_coproc_net_tx(uint8_t byte);
int16_t  gw_coproc_net_rx(void);
uint8_t  gw_coproc_net_rx_free(void);
void     gw_coproc_net_pa7(uint8_t low);
uint16_t gw_coproc_active_ubrr(void);
