#ifndef SWOS_RENDER_H
#define SWOS_RENDER_H

#include <stdint.h>
#include "swos_vm_iface.h"

/* Pack current swosMatch state into a 128-byte SwosVmFrame (used for both live
 * VM rendering and the SPI-RAM Goal Replay ring buffer!). */
void swos_pack_match_frame(SwosVmFrame *out, uint8_t show_radar, uint8_t zoom_mode,
                           uint8_t is_online_2p, uint8_t local_seat, uint8_t snap_cam);

/* Render a 128-byte match or replay frame via the ESP8266 Bytecode VM and stream
 * 4bpp RLE scanlines straight into dst_fb_base + VIEW_Y_START*ROW_BYTES. */
uint8_t swos_render_vm_frame(uint32_t dst_fb_base, const SwosVmFrame *frame);

/* Render Title screen (VM breathing-zoom stadium + 2x players + crisp menu panel) */
uint8_t swos_render_title(uint32_t dst_fb_base, uint8_t menu_row, uint8_t pitch_type,
                          uint8_t zoom_mode, uint8_t muted, uint8_t anim_tick);

/* Render Team Selector screen (VM stadium + animated kits + team picker panel) */
uint8_t swos_render_team_select(uint32_t dst_fb_base, uint8_t stage, const char *pick_name,
                                const char *home_name, uint8_t anim_tick);

/* Render UzeNet 2P Online Lobby screen */
uint8_t swos_render_online_lobby(uint32_t dst_fb_base, const char *line0, const char *line1,
                                 uint8_t anim_tick);

#endif /* SWOS_RENDER_H */
