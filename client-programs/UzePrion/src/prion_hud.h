/*
 * prion_hud.h - Direct-to-CCC-SPI-RAM 256-color HUD, gauges, title & net lobby.
 */
#ifndef UZEPRION_HUD_H
#define UZEPRION_HUD_H

#include <stdint.h>
#include "uzeprion_config.h"
#include "coproc_link.h"

void prion_hud_set_single_fb(uint8_t single);

/* Full-screen title & mode selector (1P Solo, 2P Net Co-op, 2P Net VS) */
void prion_hud_draw_title(uint8_t coproc_ok, uint8_t turbo, uint8_t has_umx,
                          uint32_t arena_cap, uint8_t sel_mode,
                          const char *status_line);

/* Compact 8px top status bar (rows 0..1) */
void prion_hud_draw_top(const PrionVmOut *vm, uint8_t mode, uint8_t fps,
                        uint8_t net_online, uint8_t seat);

/* Compact 20px bottom instrument panel (rows 23..27): Fuel, Alt, Virus%, P2/Enemies */
void prion_hud_draw_bottom(const PrionVmOut *vm, uint8_t mode, uint8_t seat, uint8_t full_redraw);

#endif /* UZEPRION_HUD_H */
