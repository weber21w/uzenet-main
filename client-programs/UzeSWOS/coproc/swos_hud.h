#ifndef SWOS_HUD_H
#define SWOS_HUD_H

#include <stdint.h>

void swos_hud_invalidate(void);
void swos_hud_draw_banner(uint32_t dst_fb_base, const char *line0_pgm, const char *line1_pgm,
                          uint8_t fg0, uint8_t bg0, uint8_t fg1, uint8_t bg1);
void swos_hud_draw_match(uint32_t dst_fb_base, uint8_t fps, uint8_t zoom_mode,
                         uint8_t is_replay, uint8_t is_online_2p);

#endif /* SWOS_HUD_H */
