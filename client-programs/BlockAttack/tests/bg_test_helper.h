#ifndef BA_TEST_BG_HELPER_H
#define BA_TEST_BG_HELPER_H

#include <avr/pgmspace.h>
#include "../ba_video.h"
#include "../ba_render.h"
#include "../data/blockattack_bg_maps.inc"

static u8 ba_test_bg(u8 theme, u8 x, u8 y)
{
    u8 idx;
    u8 col;
    u8 base;
    u8 local;
    theme &= 7u;
    if (y < 2u) {
        idx = (u8)(y * BA_SCREEN_TILES_W + x);
    } else {
        switch (x) {
        case 0u: col = 0u; break;
        case 13u: col = 1u; break;
        case 14u: col = 2u; break;
        case 15u: col = 3u; break;
        case 16u: col = 4u; break;
        case 29u: col = 5u; break;
        default: return BA_BG_TILE(theme, (u8)((x ^ y) & 3u));
        }
        idx = (u8)(60u + ((y - 2u) * 6u) + col);
    }
    if (pgm_read_byte(&ba_amoebax_bg_black[theme][idx >> 3u]) & (u8)(1u << (idx & 7u))) {
        return BA_TILE_EMPTY;
    }
    base = pgm_read_byte(&ba_amoebax_bg_theme_base[theme]);
    local = pgm_read_byte(&ba_amoebax_bg_map[theme][idx >> 2u]);
    local = (u8)((local >> ((idx & 3u) << 1u)) & 3u);
    return (u8)(base + local);
}

#endif
