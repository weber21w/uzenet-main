/*
 * pool_ccc_hud.h - Crisp 48-column 4x8 CCC HUD (top scoreboard + bottom
 *                  power gauge, English/spin indicator, status & keyboard chat)
 *                  plus shared 4x8 PROGMEM font uploaded to ESP UCP_SLOT_FONT.
 */
#ifndef POOL_CCC_HUD_H
#define POOL_CCC_HUD_H

#include <stdint.h>
#include "pool_ccc_config.h"

extern const uint8_t POOL_FONT4X8[64][8];

typedef struct {
    char     p1_name[10];
    char     p2_name[10];
    uint8_t  p1_group;      /* 0=open, 1=solids, 2=stripes */
    uint8_t  p2_group;
    uint8_t  p1_rem;        /* remaining balls in group (0..7) */
    uint8_t  p2_rem;
    uint8_t  turn;          /* 0=P1, 1=P2 */
    uint8_t  is_net;        /* 1=online match */
    uint8_t  is_menu;       /* 1=title/modal banner mode */
    uint8_t  power;         /* 0..100 */
    int8_t   spin_x;        /* -3..+3 left/right English */
    int8_t   spin_y;        /* -3..+3 draw/follow */
    uint8_t  cam_mode;      /* 0=3D, 1=LOW, 2=TOP */
    uint8_t  call_pocket;   /* 0..5 or 0xFF if none */
    char     status_line[49];
    char     chat_line[49];
    uint8_t  chat_active;   /* 1=composing chat */
} PoolHudModel;

void pool_ccc_hud_upload_font(void);
void pool_ccc_hud_set_single_fb(uint8_t single);
void pool_ccc_hud_draw_top(const PoolHudModel *m);
void pool_ccc_hud_draw_bottom(const PoolHudModel *m);
void pool_ccc_hud_draw_boot_banner(const char *line1, const char *line2);

#endif /* POOL_CCC_HUD_H */
