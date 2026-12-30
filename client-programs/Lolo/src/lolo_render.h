#pragma once
#include <string.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "lolo_types.h"

#define M74_VRAM     ((uint8_t *)M74_VRAM_OFF)
#define M74_PAL      ((uint8_t *)M74_PAL_OFF)
#define M74_RTD      ((uint8_t *)M74_RAMTD_OFF)
#define M74_RAMTILES ((uint8_t *)M74_RAMTILES_OFF)

// Fast sprite restore list located inside M74_RTLIST_OFF (0x0720..0x07C7 = 168 B, 0 .bss!)
#define RT_VOFF      ((uint16_t *)M74_RTLIST_OFF)
#define RT_ORIG      ((uint8_t *)(M74_RTLIST_OFF + (M74_MAX_RAMTILES * 2u)))

// RAM Tile Descriptor indices (bit 7 = RAM descriptor table at M74_RAMTD_OFF, 16 B = 3 x 5 B):
//   DESC_BG     (0x80): Bank A (0x00..0x3F), Bank B (0x40..0x7F), Bank C (0x80..0xBF), RAM (0xC0..0xFF)
//   DESC_UI     (0x85): Bank D (0x00..0x3F), Bank B (0x40..0x7F), Bank C (0x80..0xBF), RAM (0xC0..0xFF)
//   DESC_BORDER (0x8A): Bank E (0x00..0x12), Bank B (0x40..0x7F), Bank C (0x80..0xBF), RAM (0xC0..0xFF)
#define DESC_BG     0x80u
#define DESC_UI     0x85u
#define DESC_BORDER 0x8Au

static uint8_t g_tdesc[26];
static uint8_t g_rowsel[3] = { 0u, 0u, 255u };
static uint8_t g_rt_cnt = 0u;
static int8_t  g_door_walk_dy = 0;
uint8_t g_blit_remap = 0u;

static const uint16_t m74_tidx_tbl[32] PROGMEM = {
    M74_VRAM_OFF +  0u * M74_VRAM_W, M74_VRAM_OFF +  1u * M74_VRAM_W,
    M74_VRAM_OFF +  2u * M74_VRAM_W, M74_VRAM_OFF +  3u * M74_VRAM_W,
    M74_VRAM_OFF +  4u * M74_VRAM_W, M74_VRAM_OFF +  5u * M74_VRAM_W,
    M74_VRAM_OFF +  6u * M74_VRAM_W, M74_VRAM_OFF +  7u * M74_VRAM_W,
    M74_VRAM_OFF +  8u * M74_VRAM_W, M74_VRAM_OFF +  9u * M74_VRAM_W,
    M74_VRAM_OFF + 10u * M74_VRAM_W, M74_VRAM_OFF + 11u * M74_VRAM_W,
    M74_VRAM_OFF + 12u * M74_VRAM_W, M74_VRAM_OFF + 13u * M74_VRAM_W,
    M74_VRAM_OFF + 14u * M74_VRAM_W, M74_VRAM_OFF + 15u * M74_VRAM_W,
    M74_VRAM_OFF + 16u * M74_VRAM_W, M74_VRAM_OFF + 17u * M74_VRAM_W,
    M74_VRAM_OFF + 18u * M74_VRAM_W, M74_VRAM_OFF + 19u * M74_VRAM_W,
    M74_VRAM_OFF + 20u * M74_VRAM_W, M74_VRAM_OFF + 21u * M74_VRAM_W,
    M74_VRAM_OFF + 22u * M74_VRAM_W, M74_VRAM_OFF + 23u * M74_VRAM_W,
    M74_VRAM_OFF + 24u * M74_VRAM_W, M74_VRAM_OFF + 25u * M74_VRAM_W,
    M74_VRAM_OFF + 25u * M74_VRAM_W, M74_VRAM_OFF + 25u * M74_VRAM_W,
    M74_VRAM_OFF + 25u * M74_VRAM_W, M74_VRAM_OFF + 25u * M74_VRAM_W,
    M74_VRAM_OFF + 25u * M74_VRAM_W, M74_VRAM_OFF + 25u * M74_VRAM_W,
};

// ---------------------------------------------------------------------------
// Fast Sprite Restore & Mode 74 Video Initialization
// ---------------------------------------------------------------------------
extern void Lolo_VramRestoreAsm(uint8_t count);

static void Lolo_VramRestore(void) {
    uint8_t n = g_rt_cnt;
    if (n == 0u) return;
    Lolo_VramRestoreAsm(n);
    g_rt_cnt = 0u;
}

/* SPI-RAM-optimized frame start: refill BGM/SFX straight from 14.3 MHz SPI RAM (~0.35 scanlines,
 * 0 RAM-tile overlap!) then restore VRAM cleanly with 53+ scanlines left in VBlank. */
static void __attribute__((noinline)) Lolo_BeginPlayFrame(void) {
    Audio_RefillIfNeeded();
    Lolo_VramRestore();
}

static inline void Lolo_ResReset(void) {
    g_rt_cnt = 0u;
}

static void M74_SetBrightness(uint8_t lvl) {
    if (lvl > 8u) lvl = 8u;
    for (uint8_t i = 0; i < 16u; i++) {
        uint8_t c = pgm_read_byte(&M74Palette[i]);
        if (lvl == 8u) {
            M74_PAL[i] = c;
        } else if (lvl == 0u) {
            M74_PAL[i] = 0x00u;
        } else {
            uint8_t r = (uint8_t)(((uint8_t)(c & 0x07u) * lvl) >> 3);
            uint8_t g = (uint8_t)(((uint8_t)((c >> 3) & 0x07u) * lvl) >> 3);
            uint8_t b = (uint8_t)(((uint8_t)((c >> 6) & 0x03u) * lvl) >> 3);
            M74_PAL[i] = (uint8_t)(r | (g << 3) | (b << 6));
        }
    }
}

static void __attribute__((noinline)) M74_FadeOut(void) {
    for (int8_t l = 7; l >= 0; l--) {
        Audio_RefillIfNeeded();
        M74_SetBrightness((uint8_t)l);
        Lolo_WaitVsyncPlay();
    }
}

static void __attribute__((noinline)) M74_FadeIn(void) {
    for (uint8_t l = 1u; l <= 8u; l++) {
        Audio_RefillIfNeeded();
        M74_SetBrightness(l);
        Lolo_WaitVsyncPlay();
    }
}

static void __attribute__((noinline)) SetRowsRange(uint8_t y0, uint8_t y1, uint8_t desc) {
    for (uint8_t r = y0; r <= y1 && r < 26u; r++) {
        g_tdesc[r] = desc;
    }
}

static void SetAllRowsUI(void) {
    SetRowsRange(0u, 25u, DESC_UI);
}

static void SetPlayfieldRows(void) {
    g_tdesc[0] = DESC_UI;
    g_tdesc[1] = DESC_BORDER;
    g_tdesc[2] = DESC_BORDER;
    SetRowsRange(3u, 24u, DESC_BG);
    g_tdesc[25] = DESC_BORDER;
}

static void M74_InitVideo(void) {
    uint16_t base = (uint16_t)M74BgTiles;
    uint8_t bank_a = (uint8_t)(base >> 8);
    uint8_t bank_b = (uint8_t)(((base + 0x0800u) >> 8) + 0xF8u);
    uint8_t bank_c = (uint8_t)(((base + 0x1000u) >> 8) + 0x10u);
    uint8_t bank_d = (uint8_t)((base + 0x1800u) >> 8);
    uint8_t bank_e = (uint8_t)((base + 0x2000u) >> 8);
    uint8_t bank_r = (uint8_t)((M74_RAMTILES_OFF >> 8) + 0x08u);

    // Descriptor 0x80: Playfield rows (Banks A, B, C, RAM)
    M74_RTD[0] = 0x00u;
    M74_RTD[1] = bank_a;
    M74_RTD[2] = bank_b;
    M74_RTD[3] = bank_c;
    M74_RTD[4] = bank_r;

    // Descriptor 0x85: HUD & Menu rows (Banks D, B, C, RAM)
    M74_RTD[5] = 0x00u;
    M74_RTD[6] = bank_d;
    M74_RTD[7] = bank_b;
    M74_RTD[8] = bank_c;
    M74_RTD[9] = bank_r;

    // Descriptor 0x8A: Top/Bottom Castle Border & Exit Door rows (Banks E, B, C, RAM)
    M74_RTD[10] = 0x00u;
    M74_RTD[11] = bank_e;
    M74_RTD[12] = bank_b;
    M74_RTD[13] = bank_c;
    M74_RTD[14] = bank_r;

    SetAllRowsUI();
    M74_SetBrightness(0u);
    memset(M74_VRAM, 0, M74_VRAM_W * M74_VRAM_H);
    Lolo_ResReset();

    m74_rows  = (uint16_t)g_rowsel;
    m74_tdesc = (uint16_t)g_tdesc;
    m74_tidx  = (uint16_t)m74_tidx_tbl;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);

    m74_config = M74_CFG_RAM_TDESC | M74_CFG_RAM_PALETTE | M74_CFG_ENABLE;
}

// ---------------------------------------------------------------------------
// Direct VRAM Tile Helpers (Mode 74: 0x00..0xBF = ROM banks, 0xC0..0xFF = RAM)
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) SetBgTile(uint8_t vx, uint8_t vy, uint8_t tile) {
    if (vx < M74_VRAM_W && vy < M74_VRAM_H) {
        M74_VRAM[(uint16_t)vy * M74_VRAM_W + vx] = tile;
    }
}

static inline void SetRawVram(uint8_t vx, uint8_t vy, uint8_t raw) {
    SetBgTile(vx, vy, raw);
}

static void __attribute__((noinline)) ClearScreenBlack(void) {
    memset(M74_VRAM, 0, M74_VRAM_W * M74_VRAM_H);
}

static uint8_t __attribute__((noinline)) CharToUiTile(char c) {
    if (c >= '0' && c <= '9') return (uint8_t)(UI_FONT + (c - '0'));
    if (c >= 'A' && c <= 'Z') return (uint8_t)(UI_FONT + 10u + (c - 'A'));
    if (c >= 'a' && c <= 'z') return (uint8_t)(UI_FONT + 10u + (c - 'a'));
    static const char syms[7] PROGMEM = "-:!/.>+";
    for (uint8_t i = 0; i < 7u; i++) {
        if (c == (char)pgm_read_byte(&syms[i])) return (uint8_t)(UI_FONT + 36u + i);
    }
    return UI_BLACK;
}

static void __attribute__((noinline)) PrintP(uint8_t x, uint8_t y, const char *str_p) {
    char c;
    while ((c = (char)pgm_read_byte(str_p++)) != 0) {
        SetBgTile(x++, y, CharToUiTile(c));
    }
}

static void LoloPrintRam(uint8_t x, uint8_t y, const char *str) {
    while (*str) {
        SetBgTile(x++, y, CharToUiTile(*str++));
    }
}

static void __attribute__((noinline)) PrintNum(uint8_t x, uint8_t y, uint16_t val, uint8_t digits) {
    for (int8_t i = (int8_t)digits - 1; i >= 0; i--) {
        SetBgTile((uint8_t)(x + i), y, (uint8_t)(UI_FONT + (val % 10u)));
        val /= 10u;
    }
}

static void __attribute__((noinline)) DrawMenuBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    for (uint8_t r = 0; r < h; r++) {
        for (uint8_t c = 0; c < w; c++) {
            uint8_t t = UI_BLACK;
            if (r == 0)            t = (c == 0) ? (UI_MENU_BOX + 0) : ((c + 1 == w) ? (UI_MENU_BOX + 2) : (UI_MENU_BOX + 1));
            else if (r + 1 == h)   t = (c == 0) ? (UI_MENU_BOX + 5) : ((c + 1 == w) ? (UI_MENU_BOX + 7) : (UI_MENU_BOX + 6));
            else if (c == 0)       t = UI_MENU_BOX + 3;
            else if (c + 1 == w)   t = UI_MENU_BOX + 4;
            SetBgTile((uint8_t)(x + c), (uint8_t)(y + r), t);
        }
    }
}

static void __attribute__((noinline)) Draw2x2(uint8_t vx, uint8_t vy, uint8_t tl, uint8_t tr, uint8_t bl, uint8_t br) {
    SetBgTile(vx,     vy,     tl);
    SetBgTile(vx + 1, vy,     tr);
    SetBgTile(vx,     vy + 1, bl);
    SetBgTile(vx + 1, vy + 1, br);
}

static void __attribute__((noinline)) Draw2x2Seq(uint8_t vx, uint8_t vy, uint8_t base) {
    Draw2x2(vx, vy, base, (uint8_t)(base + 1u), (uint8_t)(base + 2u), (uint8_t)(base + 3u));
}

// ---------------------------------------------------------------------------
// Playfield Terrain & Stationary BG Enemy Rendering
// ---------------------------------------------------------------------------
static bool IsWarpCell(uint8_t cx, uint8_t cy) {
    uint8_t key = (uint8_t)((cy << 4) | cx);
    for (uint8_t i = 0; i < room.num_warps; i++) {
        if (room.warps[i] == key) return true;
    }
    return false;
}

static const uint8_t FlowBaseTbl[4] PROGMEM = { BG_FLOW_U, BG_FLOW_D, BG_FLOW_L, BG_FLOW_R };
static const uint8_t ArrowTileTbl[16] PROGMEM = {
    0, 1, 6, 7,
    4, 5, 2, 3,
    0, 5, 2, 7,
    4, 1, 6, 3
};

static uint8_t TerrainSubTile(uint8_t hx, uint8_t hy) {
    uint8_t cx = hx >> 1;
    uint8_t cy = hy >> 1;
    uint8_t qx = hx & 1u;
    uint8_t qy = hy & 1u;
    uint8_t q  = (uint8_t)((qy << 1) | qx);
    uint8_t shad = (hx == 0u) ? 1u : 0u;
    uint8_t t = room.grid[(uint8_t)(cy * 11u + cx)];

    if (t >= T_WATER_UP && t <= T_WATER_RIGHT) {
        return (uint8_t)(pgm_read_byte(&FlowBaseTbl[t - T_WATER_UP]) + room.flow_frame);
    }
    if (t >= T_ARROW_UP && t <= T_ARROW_RIGHT) {
        return (uint8_t)(BG_ARROWS + pgm_read_byte(&ArrowTileTbl[((t - T_ARROW_UP) << 2) | q]));
    }
    switch (t) {
        case T_FLOOR:
            if (g_app_state == APP_LEVELSEL && room.num_warps && q == 0u && IsWarpCell(cx, cy)) {
                return BG_WARP_FLOOR;
            }
            return (uint8_t)(BG_BRICK + shad);
        case T_ICE:    return (uint8_t)(BG_ICE + shad);
        case T_PLATE:  return (uint8_t)(BG_PLATE + q);
        case T_GATE:   return room.plates_active ? BG_GATE_OPEN : BG_GATE_CLOSED;
        case T_SWITCH: return (uint8_t)(BG_SWITCH + (q ^ (room.switch_state ? 2u : 0u)));
        case T_TREE:
            if (qy == 0) return (uint8_t)(BG_TREE + qx);
            return (uint8_t)(BG_TREE + (qx ? 3u : (shad ? 4u : 2u)));
        case T_ROCK:
            if (qy == 0) return (uint8_t)((qx == 0 && shad) ? (BG_ROCK + 4) : (BG_ROCK + qx));
            return (uint8_t)(BG_ROCK + (qx ? 3u : (shad ? 5u : 2u)));
        case T_WATER:
            return (uint8_t)((shad ? BG_WATER_SHAD : BG_WATER) + room.water_frame);
        case T_LAVA:
            return (uint8_t)((shad ? BG_LAVA_SHAD : BG_LAVA) + room.lava_frame);
        case T_GRASS:
        case T_SAND: {
            uint8_t base = (t == T_GRASS) ? BG_GRASS : BG_SAND;
            uint8_t cell = (uint8_t)(cy * 11u + cx);
            bool sh = qx ? (cx < 10u && room.grid[cell + 1u] == t)
                         : (cx > 0u  && room.grid[cell - 1u] == t);
            bool sv = qy ? (cy < 10u && room.grid[cell + 11u] == t)
                         : (cy > 0u  && room.grid[cell - 11u] == t);
            if (sh && sv) return base;
            if (!sh && !sv) return (uint8_t)(base + (qy ? (qx ? 7u : 5u) : (qx ? 3u : 1u)));
            if (!sh) return (uint8_t)(base + (qx ? 4u : 2u));
            return (uint8_t)(base + (qy ? 8u : 6u));
        }
        case T_BRIDGE_X:      return (uint8_t)(BG_BRIDGE_X + qy);
        case T_BRIDGE_Y:      return (uint8_t)(BG_BRIDGE_Y + qx);
        case T_CRUMBLE_X:
        case T_CRUMBLE_Y:     return BG_BRIDGE_WEAK;
        case T_CRUMBLED_X:
        case T_CRUMBLED_Y:    return (uint8_t)(BG_BRIDGE_CRACK + ((qx ^ qy) & 1u));
        case T_BURN_BRIDGE_X: return (uint8_t)(BG_BURN_X + qy);
        case T_BURN_BRIDGE_Y: return (uint8_t)(BG_BURN_Y + qx);
        case T_CHEST:         return (uint8_t)(BG_CHEST + q);
        case T_CHEST_OPEN:    return (uint8_t)(BG_CHEST_OPEN + q);
        case T_HEART:
        case T_HEARTSHOT:     return (uint8_t)(BG_HEART + q);
        case T_STAIRS:
            if (room.door_open) return (uint8_t)(BG_STAIRS + q);
            return (uint8_t)(BG_BRICK + shad);
        default:
            return (uint8_t)(BG_BRICK + shad);
    }
}

static void DrawPlayfieldSubTile(uint8_t hx, uint8_t hy) {
    for (uint8_t dy = 0; dy <= 1; dy++) {
        if (hy < dy) continue;
        uint8_t ey = hy - dy;
        if (ey > 20) continue;
        for (uint8_t dx = 0; dx <= 1; dx++) {
            if (hx < dx) continue;
            uint8_t ex = hx - dx;
            if (ex > 20) continue;
            if (EfGet(ex, ey)) {
                SetBgTile(FIRSTMAPX + hx, FIRSTMAPY + hy, (uint8_t)(BG_EMERALD + (dy << 1) + dx));
                return;
            }
        }
    }
    SetBgTile(FIRSTMAPX + hx, FIRSTMAPY + hy, TerrainSubTile(hx, hy));
}

static void __attribute__((noinline)) RestoreArea2x2(uint8_t hx, uint8_t hy) {
    DrawPlayfieldSubTile(hx,     hy);
    DrawPlayfieldSubTile(hx + 1, hy);
    DrawPlayfieldSubTile(hx,     hy + 1);
    DrawPlayfieldSubTile(hx + 1, hy + 1);
}

static inline void DrawCell11(uint8_t cx, uint8_t cy) {
    RestoreArea2x2((uint8_t)(cx << 1), (uint8_t)(cy << 1));
}

static void DrawEF2x2(uint8_t hx, uint8_t hy) {
    Draw2x2Seq(FIRSTMAPX + hx, FIRSTMAPY + hy, BG_EMERALD);
}

// Authentic HAL 8-step Snakey pose cycle ($C996: 0=Full-L, 1=Front-L, 2=Front-R, 3=Full-R)
static inline uint8_t SnakeyPose(uint8_t anim) {
    static const uint8_t tbl[8] PROGMEM = { 0, 0, 1, 2, 3, 3, 2, 1 };
    return pgm_read_byte(&tbl[anim & 7u]);
}

// Stationary BG enemies (0 RAM tiles used! Includes Sleeping Skulls while hearts > 0)
static void __attribute__((noinline)) DrawBgEnemy(const Enemy *e) {
    uint8_t vx = FIRSTMAPX + (e->x >> 3);
    uint8_t vy = FIRSTMAPY + (e->y >> 3);
    uint8_t base = 0xFFu;

    if (e->state == EST_EGG) {
        base = BG_EGG;
    } else if (e->state == EST_EGG_CRACK) {
        base = BG_EGG_CRACK;
    } else if (e->state == EST_SLEEP && e->type == EN_LEEPER) {
        base = (e->anim & 1u) ? BG_LEEPER_SLEEP2 : BG_LEEPER_SLEEP;
    } else if (e->state == EST_NORMAL) {
        switch (e->type) {
            case EN_SNAKEY: {
                uint8_t pose = SnakeyPose(e->anim);
                if (pose == 0u || pose == 3u) base = (pose == 3u) ? BG_SNAKEY_R : BG_SNAKEY_L;
                break;
            }
            case EN_MEDUSA:
                base = e->anim ? BG_MEDUSA_ANG : BG_MEDUSA_CALM;
                break;
            case EN_GOL: {
                static const uint8_t gol_sl[4] PROGMEM = { BG_GOL_UP, BG_GOL_RIGHT_SL, BG_GOL_DOWN_SL, BG_GOL_LEFT_SL };
                static const uint8_t gol_aw[4] PROGMEM = { BG_GOL_UP, BG_GOL_RIGHT_AW, BG_GOL_DOWN_AW, BG_GOL_LEFT_AW };
                uint8_t d = (uint8_t)(e->dir & 3u);
                base = pgm_read_byte((room.hearts_left == 0) ? &gol_aw[d] : &gol_sl[d]);
                break;
            }
            case EN_SKULL:
                if (room.hearts_left > 0) base = BG_SKULL_SLEEP;
                break;
            case EN_MOBY: {
                static const uint8_t moby_bg[4] PROGMEM = { BG_MOBY_UP, BG_MOBY_RIGHT, BG_MOBY_DOWN, BG_MOBY_LEFT };
                base = pgm_read_byte(&moby_bg[e->dir & 3u]);
                break;
            }
            default:
                break;
        }
    }
    if (base != 0xFFu) Draw2x2Seq(vx, vy, base);
}

static bool EnemyUsesBgTile(const Enemy *e) {
    if (e->type == EN_NONE || e->type == EN_EXPLODE) return false;
    if (e->state == EST_RESPAWN || e->state == EST_SPAWN_BOX || e->state == EST_EGG_FLY ||
        e->state == EST_EGG_WATER || e->state == EST_EGG_SINK) return false;
    if (e->state == EST_EGG || e->state == EST_EGG_CRACK) {
        return (e->step_rem == 0);
    }
    if (e->state == EST_SLEEP && e->type == EN_LEEPER) return true;
    if (e->state == EST_NORMAL && e->type == EN_SKULL && room.hearts_left > 0) return true;
    if (e->state == EST_NORMAL && e->type == EN_SNAKEY) {
        uint8_t pose = SnakeyPose(e->anim);
        return (pose == 0u || pose == 3u);
    }
    if (e->state == EST_NORMAL &&
        (e->type == EN_MEDUSA || e->type == EN_GOL || e->type == EN_MOBY)) {
        return true;
    }
    return false;
}

static void DrawDoorBorder(void) {
    if (room.door_pos > 10) return;
    Draw2x2Seq(FIRSTMAPX + (room.door_pos << 1), 1, room.door_open ? BG_DOOR_OPEN : BG_DOOR_CLOSED);
}

static void DrawPlayfieldBorder(void) {
    // Rows 1..2: Top 2-tile wall + Exit Door (DESC_BORDER); Rows 3..24: side walls (DESC_BG); Row 25: Bottom wall (DESC_BORDER)
    for (uint8_t i = 0; i < 22; i += 2) {
        SetBgTile(0,  FIRSTMAPY + i,     BG_SIDE_WALL + 0);
        SetBgTile(0,  FIRSTMAPY + i + 1, BG_SIDE_WALL + 1);
        SetBgTile(23, FIRSTMAPY + i,     BG_SIDE_WALL + 1);
        SetBgTile(23, FIRSTMAPY + i + 1, BG_SIDE_WALL + 0);

        if (i == 0) {
            Draw2x2(FIRSTMAPX, 1, BG_BORDER + 5, BG_BORDER + 7, BG_BORDER + 8, BG_BORDER + 10);
        } else {
            Draw2x2(FIRSTMAPX + i, 1, BG_BORDER + 6, BG_BORDER + 7, BG_BORDER + 9, BG_BORDER + 10);
        }

        SetBgTile(FIRSTMAPX + i,     25, BG_BORDER + 1);
        SetBgTile(FIRSTMAPX + i + 1, 25, BG_BORDER + 2);
    }
    // Corners
    SetBgTile(0,  1,  BG_BORDER + 0);
    SetBgTile(0,  2,  BG_BORDER + 4);
    SetBgTile(23, 1,  BG_BORDER + 3);
    SetBgTile(23, 2,  BG_BORDER + 0);
    SetBgTile(0,  25, BG_BORDER + 3);
    SetBgTile(23, 25, BG_BORDER + 4);
    DrawDoorBorder();
}

// Compact 1-Row Top HUD Power Panel: 3 crisp 8x8 cards at row 0, cols 18, 20, 22!
static void DrawPowerPanel(void) {
    for (uint8_t i = 0; i < 3; i++) {
        uint8_t vx = (uint8_t)(18u + (i << 1));
        uint8_t pt = room.power_type[i];
        bool ready = (pt != PWR_NONE && !room.power_used[i] && room.hearts_collected >= room.power_hearts[i]);
        uint8_t tile;
        if (pt == PWR_NONE || room.power_used[i] || (ready && (g_frame & 8u))) {
            tile = UI_PWR_BLANK;
        } else if (pt == PWR_ARROW) {
            tile = UI_PWR_ARROW;
        } else if (pt == PWR_BRIDGE) {
            tile = UI_PWR_BRIDGE;
        } else {
            tile = UI_PWR_HAMMER;
        }
        SetBgTile(vx, 0, tile);
    }
}

static void DrawHUD(void) {
    for (uint8_t x = 0; x < M74_VRAM_W; x++) {
        SetBgTile(x, 0, UI_BLACK);
    }

    // Cols 0..4: Clean room coordinate (1-1..20-5, PRO1..4, T01..10, R001..115, C1-1..C20-5)
    if (room.campaign == 3) {
        uint16_t rno = (uint16_t)(g_current_room - camp_info[3].start_room + 1u);
        SetBgTile(1, 0, CharToUiTile('R'));
        PrintNum(2, 0, rno, 3);
    } else if (room.campaign == 4) {
        uint8_t d = (room.floor_num >= 10u) ? 2u : 1u;
        uint8_t x = (d == 2u) ? 0u : 1u;
        SetBgTile(x, 0, CharToUiTile('C'));
        PrintNum((uint8_t)(x + 1u), 0, room.floor_num, d);
        SetBgTile((uint8_t)(x + 1u + d), 0, CharToUiTile('-'));
        SetBgTile((uint8_t)(x + 2u + d), 0, (uint8_t)(UI_FONT + room.room_in_floor));
    } else if (room.campaign < 2 && (room.flags & FLAG_SPECIAL)) {
        PrintP(1, 0, PSTR("PRO"));
        SetBgTile(4, 0, (uint8_t)(UI_FONT + room.room_in_floor));
    } else if (room.campaign == 2 && room.floor_num == 0) {
        SetBgTile(1, 0, CharToUiTile('T'));
        PrintNum(2, 0, room.room_in_floor, 2);
    } else {
        uint8_t d = (room.floor_num >= 10) ? 2u : 1u;
        PrintNum(1, 0, room.floor_num, d);
        SetBgTile((uint8_t)(1u + d), 0, CharToUiTile('-'));
        SetBgTile((uint8_t)(2u + d), 0, (uint8_t)(UI_FONT + room.room_in_floor));
    }

    // Cols 6..9: NES Shot Icon + 2-digit shared shot count
    SetBgTile(6, 0, UI_HUD_SHOT);
    SetBgTile(7, 0, UI_HUD_SHOT + 1);
    PrintNum(8, 0, room.shots, 2);

    // Cols 11..13: Heart Icon + 2-digit hearts remaining
    SetBgTile(11, 0, UI_ICON_HEART);
    PrintNum(12, 0, room.hearts_left, 2);

    // Cols 15..16: "2P" badge in local Co-op, "P1"/"P2" in Online Co-op (col 17 = voice activity)
    if (IsCoopRoom()) {
        if (g_net_active) {
            SetBgTile(15, 0, CharToUiTile('P'));
            SetBgTile(16, 0, (uint8_t)(UI_FONT + 1u + g_net_seat));
        } else {
            PrintP(15, 0, PSTR("2P"));
        }
    }

    // Cols 18, 20, 22: 3 compact 8x8 Powerup Panels
    DrawPowerPanel();
}

static void DrawHUDDynamic(void) {
    PrintNum(8, 0, room.shots, 2);
    PrintNum(12, 0, room.hearts_left, 2);
    DrawPowerPanel();
}

static void DrawFullRoom(void) {
    SetPlayfieldRows();
    DrawPlayfieldBorder();
    for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
        for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++) {
            DrawCell11(cx, cy);
        }
    }
    for (uint8_t i = 0; i < room.num_enemies; i++) {
        if (EnemyUsesBgTile(&enemies[i])) {
            DrawBgEnemy(&enemies[i]);
        }
    }
    DrawHUD();
}

static void AnimateWaterAndLava(void) {
    static const uint8_t wtimes[4] PROGMEM = {40, 14, 14, 14};
    bool update_w = false, update_f = false, update_l = false;

    if (room.water_timer == 0) {
        if (++room.water_frame >= 4) room.water_frame = 0;
        room.water_timer = pgm_read_byte(&wtimes[room.water_frame]);
        update_w = true;
    } else {
        room.water_timer--;
    }

    if (room.flow_timer == 0) {
        if (++room.flow_frame >= 3) room.flow_frame = 0;
        room.flow_timer = 10;
        update_f = true;
    } else {
        room.flow_timer--;
    }

    if (room.lava_timer == 0) {
        if (++room.lava_frame >= 3) room.lava_frame = 0;
        room.lava_timer = 18;
        update_l = true;
    } else {
        room.lava_timer--;
    }

    if (!update_w && !update_f && !update_l) return;

    /* Ultra-fast direct VRAM pointer update (~1.0 scanline on 1-3 vs ~40 scanlines via DrawCell11!):
     * Water and lava tiles never have Emerald Framers or static BG enemies on top of them,
     * eliminating the periodic 41-frame VBlank overrun / sprite flicker on water-heavy rooms! */
    const uint8_t *g = room.grid;
    uint8_t *vrow = M74_VRAM + ((uint16_t)FIRSTMAPY * M74_VRAM_W + FIRSTMAPX);
    uint8_t wf  = (uint8_t)(BG_WATER + room.water_frame);
    uint8_t wfs = (uint8_t)(BG_WATER_SHAD + room.water_frame);
    uint8_t lf  = (uint8_t)(BG_LAVA + room.lava_frame);
    uint8_t lfs = (uint8_t)(BG_LAVA_SHAD + room.lava_frame);
    uint8_t ff  = room.flow_frame;

    for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
        uint8_t *vp = vrow;
        for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, g++, vp += 2) {
            uint8_t t = *g;
            uint8_t tl, tr;
            if (update_w && t == T_WATER) {
                tl = (cx == 0u) ? wfs : wf;
                tr = wf;
            } else if (update_f && t >= T_WATER_UP && t <= T_WATER_RIGHT) {
                tl = (uint8_t)(pgm_read_byte(&FlowBaseTbl[t - T_WATER_UP]) + ff);
                tr = tl;
            } else if (update_l && t == T_LAVA) {
                tl = (cx == 0u) ? lfs : lf;
                tr = lf;
            } else {
                continue;
            }
            vp[0] = tl;
            vp[1] = tr;
            vp[M74_VRAM_W] = tl;
            vp[M74_VRAM_W + 1u] = tr;
        }
        vrow += (M74_VRAM_W * 2u);
    }
}

// ---------------------------------------------------------------------------
// Ultra-Fast Dedicated Mode 74 4bpp Sprite Compositor (48 RAM tiles, AVR ASM!)
//   - DigDug-style single-pass fused fresh-tile blitter (Lolo_BlitFreshAligned)
//   - Fast AVR ASM paths for aligned, vertical, even-X, AND odd-X horizontal!
//   - Tight reverse AVR ASM VRAM restore (Lolo_VramRestoreAsm)
// ---------------------------------------------------------------------------
extern void Lolo_CopyBg32(uint8_t *dst, const uint8_t *bg_progmem);
extern void Lolo_BlitFreshAligned(uint8_t *dst, const uint8_t *bg_progmem, const uint8_t *sp_progmem);
extern void Lolo_BlitFreshAlignedFlipX(uint8_t *dst, const uint8_t *bg_progmem, const uint8_t *sp_progmem);
extern void Lolo_Overlay32(uint8_t *dst, const uint8_t *sp_progmem, uint8_t count);
extern void Lolo_Overlay32FlipX(uint8_t *dst, const uint8_t *sp_progmem, uint8_t rows);
extern void Lolo_OverlaySpan(uint8_t *dst, const uint8_t *sp_progmem, uint8_t nbytes, uint8_t flipx);
extern void Lolo_OverlayOddX(uint8_t *dst_l, uint8_t *dst_r, const uint8_t *sp_progmem, uint8_t bo_flags);

static const uint8_t * __attribute__((noinline)) BgTilePtr(uint8_t vy, uint8_t cur) {
    uint16_t idx = cur;
    if (cur < 0x40u) {
        uint8_t d = g_tdesc[vy];
        if (d == DESC_BORDER) idx = (uint16_t)(256u + cur);
        else if (d == DESC_UI) idx = (uint16_t)(192u + cur);
    }
    return M74BgTiles + (idx << 5);
}

static uint8_t *AllocRamTileCopy(uint8_t vx, uint8_t vy) {
    uint16_t voff = (uint16_t)vy * M74_VRAM_W + vx;
    uint8_t cur = M74_VRAM[voff];
    if (cur >= 0xC0u) {
        return M74_RAMTILES + ((uint16_t)(cur - 0xC0u) << 5);
    }
    uint8_t rt = g_rt_cnt;
    if (rt >= M74_MAX_RAMTILES) return NULL;
    g_rt_cnt = (uint8_t)(rt + 1u);
    RT_VOFF[rt] = voff;
    RT_ORIG[rt] = cur;
    uint8_t *dst = M74_RAMTILES + ((uint16_t)rt << 5);
    Lolo_CopyBg32(dst, BgTilePtr(vy, cur));
    M74_VRAM[voff] = (uint8_t)(0xC0u + rt);
    return dst;
}

static void __attribute__((noinline)) Blit8SlowFallback(const uint8_t *sp, uint8_t sx, uint8_t sy, bool flipx) {
    uint8_t vx = sx >> 3;
    uint8_t vy = sy >> 3;
    uint8_t ox = sx & 7u;
    uint8_t oy = sy & 7u;
    uint8_t rm = g_blit_remap;
    uint8_t rm_from = rm >> 4;
    uint8_t rm_to = (uint8_t)(rm & 0x0Fu);

    uint8_t *tiles[4];
    tiles[0] = AllocRamTileCopy(vx, vy);
    tiles[1] = ox ? AllocRamTileCopy((uint8_t)(vx + 1u), vy) : NULL;
    tiles[2] = oy ? AllocRamTileCopy(vx, (uint8_t)(vy + 1u)) : NULL;
    tiles[3] = (ox && oy) ? AllocRamTileCopy((uint8_t)(vx + 1u), (uint8_t)(vy + 1u)) : NULL;

    for (uint8_t r = 0; r < 8u; r++) {
        uint8_t dy = (uint8_t)(oy + r);
        uint8_t row_off = (uint8_t)((dy & 7u) << 2);
        uint8_t ybi = (dy >= 8u) ? 2u : 0u;
        for (uint8_t px = 0; px < 8u; px++) {
            uint8_t sx_in = flipx ? (uint8_t)(7u - px) : px;
            uint8_t b = pgm_read_byte(sp + (uint8_t)((r << 2) + (sx_in >> 1)));
            uint8_t col = (sx_in & 1u) ? (uint8_t)(b & 0x0Fu) : (uint8_t)(b >> 4);
            if (col == 0u) continue;
            if (rm != 0u && col == rm_from) col = rm_to;
            uint8_t dx = (uint8_t)(ox + px);
            uint8_t *dst = tiles[ybi | ((dx >= 8u) ? 1u : 0u)];
            if (!dst) continue;
            uint8_t tx = dx & 7u;
            uint8_t *cell = dst + row_off + (tx >> 1);
            if (tx & 1u) *cell = (uint8_t)((*cell & 0xF0u) | col);
            else         *cell = (uint8_t)((*cell & 0x0Fu) | (uint8_t)(col << 4));
        }
    }
}

static void BlitOverlayRows(uint8_t *dst, const uint8_t *sp, uint8_t rows, bool flipx) {
    if (!flipx) Lolo_Overlay32(dst, sp, (uint8_t)(rows << 2));
    else        Lolo_Overlay32FlipX(dst, sp, rows);
}

static void Blit8(const uint8_t *sp, uint8_t sx, uint8_t sy, bool flipx) {
    uint8_t vx = sx >> 3;
    uint8_t vy = sy >> 3;
    uint8_t ox = sx & 7u;
    uint8_t oy = sy & 7u;

    // Path 1: Grid-aligned — DigDug-style single-pass fused fresh blit (~380 cyc!)
    if ((ox | oy) == 0u) {
        uint16_t voff = (uint16_t)vy * M74_VRAM_W + vx;
        uint8_t cur = M74_VRAM[voff];
        if (cur < 0xC0u) {
            uint8_t rt = g_rt_cnt;
            if (rt >= M74_MAX_RAMTILES) return;
            g_rt_cnt = (uint8_t)(rt + 1u);
            RT_VOFF[rt] = voff;
            RT_ORIG[rt] = cur;
            uint8_t *dst = M74_RAMTILES + ((uint16_t)rt << 5);
            const uint8_t *bg = BgTilePtr(vy, cur);
            if (!flipx) Lolo_BlitFreshAligned(dst, bg, sp);
            else        Lolo_BlitFreshAlignedFlipX(dst, bg, sp);
            M74_VRAM[voff] = (uint8_t)(0xC0u + rt);
        } else {
            BlitOverlayRows(M74_RAMTILES + ((uint16_t)(cur - 0xC0u) << 5), sp, 8u, flipx);
        }
        return;
    }

    // Path 2: Vertical-only shift (zero nibble shifting via ASM!)
    if (ox == 0u) {
        uint8_t rows_top = (uint8_t)(8u - oy);
        uint8_t *dt = AllocRamTileCopy(vx, vy);
        if (dt) BlitOverlayRows(dt + (uint8_t)(oy << 2), sp, rows_top, flipx);
        uint8_t *db = AllocRamTileCopy(vx, (uint8_t)(vy + 1u));
        if (db) BlitOverlayRows(db, sp + (uint8_t)(rows_top << 2), oy, flipx);
        return;
    }

    // Path 3: Horizontal-only shift (BOTH even AND odd X in fast AVR ASM!)
    if (oy == 0u) {
        uint8_t bo = ox >> 1;
        if ((ox & 1u) == 0u) {
            uint8_t nleft = (uint8_t)(4u - bo);
            uint8_t *dl = AllocRamTileCopy(vx, vy);
            if (dl) {
                Lolo_OverlaySpan(dl + bo, flipx ? (sp + 3u) : sp, nleft, flipx ? 1u : 0u);
            }
            uint8_t *dr = AllocRamTileCopy((uint8_t)(vx + 1u), vy);
            if (dr) {
                Lolo_OverlaySpan(dr, flipx ? (sp + bo - 1u) : (sp + nleft), bo, flipx ? 1u : 0u);
            }
            return;
        } else {
            uint8_t *dl = AllocRamTileCopy(vx, vy);
            uint8_t *dr = AllocRamTileCopy((uint8_t)(vx + 1u), vy);
            if (dl && dr) {
                Lolo_OverlayOddX(dl, dr, sp, (uint8_t)(bo | (flipx ? 0x80u : 0u)));
                return;
            }
        }
    }

    // Path 4: Rare 2D sub-tile fallback (e.g. diagonal / partial RAM exhaustion)
    Blit8SlowFallback(sp, sx, sy, flipx);
}

static inline const uint8_t *SpPtr(uint8_t tile) {
    return LoloSprites + ((uint16_t)tile << 5);
}

static inline const uint8_t *BgSpPtr(uint8_t bg_tile) {
    return M74BgTiles + ((uint16_t)bg_tile << 5);
}

static void __attribute__((noinline)) Blit16Q(
    uint8_t t0, uint8_t t1, uint8_t t2, uint8_t t3,
    uint8_t sx, uint8_t sy, uint8_t fl_mask)
{
    uint8_t t[4] = { t0, t1, t2, t3 };
    for (uint8_t i = 0; i < 4u; i++) {
        Blit8(SpPtr(t[i]),
              (uint8_t)(sx + ((i & 1u) ? 8u : 0u)),
              (uint8_t)(sy + ((i & 2u) ? 8u : 0u)),
              (fl_mask & (uint8_t)(1u << i)) != 0u);
    }
}

static void Blit16Sym(uint8_t base_tile, uint8_t sx, uint8_t sy) {
    uint8_t b1 = (uint8_t)(base_tile + 1u);
    Blit16Q(base_tile, base_tile, b1, b1, sx, sy, 0x0Au);
}

static void Blit16SymWalk(uint8_t base_l, uint8_t base_r, uint8_t sx, uint8_t sy) {
    Blit16Q(base_l, base_r, (uint8_t)(base_l + 1u), (uint8_t)(base_r + 1u), sx, sy, 0x0Au);
}

static void Blit16Asym(uint8_t base_tile, uint8_t sx, uint8_t sy, bool flip_left) {
    uint8_t b0 = base_tile, b1 = (uint8_t)(base_tile + 1u);
    uint8_t b2 = (uint8_t)(base_tile + 2u), b3 = (uint8_t)(base_tile + 3u);
    if (!flip_left) Blit16Q(b0, b1, b2, b3, sx, sy, 0x00u);
    else            Blit16Q(b1, b0, b3, b2, sx, sy, 0x0Fu);
}

static void Blit16WalkUD(uint8_t b0, uint8_t b1, uint8_t ph, uint8_t sx, uint8_t sy) {
    if (ph == 1u)      Blit16SymWalk(b0, b1, sx, sy);
    else if (ph == 3u) Blit16SymWalk(b1, b0, sx, sy);
    else               Blit16Sym(b0, sx, sy);
}

static void RenderPlayerSprite(uint8_t pi) {
    const Player *pl = &players[pi];
    if (pl->exited) return;

    uint8_t sx = (uint8_t)(FIRSTMAPX * 8u + pl->x);
    int8_t  dy = (pi == g_anim_player) ? g_door_walk_dy : 0;
    uint8_t sy = (uint8_t)((int16_t)(FIRSTMAPY * 8u + pl->y) + dy);
    bool is_lala = (pi == 1u) || ((room.flags & FLAG_LALA) != 0u);

    if (pl->dead) {
        if (pl->dead == 7u) return; // popped / vanished ($B25D)
        if (pl->dead == 3u) {
            if (pl->dir == DIR_UP)        Blit16Asym(SP_LOLO_ZAP_U, sx, sy, false);
            else if (pl->dir == DIR_DOWN) Blit16Asym(SP_LOLO_ZAP_D, sx, sy, false);
            else                          Blit16Asym(SP_LOLO_ZAP_R, sx, sy, pl->dir == DIR_LEFT);
            return;
        }
        uint8_t sp;
        if (pl->dead == 5u)      sp = ((pl->anim >> 2) & 1u) ? SP_LOLO_DIE1 : SP_LOLO_DIE0;
        else if (pl->dead == 6u) sp = SP_LOLO_DIE2;
        else                     sp = SP_LOLO_SHOCK;
        if (is_lala) g_blit_remap = 0xC5u; /* Blue (12) -> Pink (5), saves 512 B Flash! */
        Blit16Asym(sp, sx, sy, false);
        g_blit_remap = 0u;
        return;
    }

    if (pl->egg_state != PEGG_NONE) {
        /* Partner-Egg (0 extra sprite tiles!): Lolo-Egg = Blue shell (5->12), Lala-Egg = Pink shell */
        if (!is_lala) g_blit_remap = 0x5Cu;
        if (pl->egg_state == PEGG_SINK && pl->egg_timer <= 60u) {
            Blit16Sym((pl->egg_timer > 30u) ? SP_EGG_SINK1_H : SP_EGG_SINK2_H, sx, sy);
        } else {
            uint8_t sp = (pl->egg_state == PEGG_LAND && pl->egg_timer <= 45u) ? SP_EGG_CRACK : SP_EGG;
            Blit16Asym(sp, sx, sy, false);
        }
        g_blit_remap = 0u;
        return;
    }

    if (room.room_cleared == 2u) {
        uint8_t sp = ((g_frame >> 3) & 1u) ? SP_LOLO_WIN1 : SP_LOLO_WIN0;
        if (is_lala) g_blit_remap = 0xC5u; /* Blue (12) -> Pink (5), saves 256 B Flash! */
        Blit16Asym(sp, sx, sy, false);
        g_blit_remap = 0u;
        return;
    }

    // Authentic 4-phase NES walk cycle (0=neutral, 1=left foot, 2=neutral, 3=right foot)
    uint8_t phase = (pl->step_rem > 0) ? ((pl->anim >> 2) & 3u) : 0u;
    uint8_t step  = (phase & 1u);
    if (is_lala) {
        /* Lala reuses Lolo's 3 non-bow tiles via runtime remap {12->5} + 1 unique ribbon-bow tile (-576 B Flash!) */
        uint8_t b, t0, t1, fl = 0u;
        if (pl->dir == DIR_DOWN) {
            b = step ? SP_LOLO_D1 : SP_LOLO_D0;
            t0 = b; t1 = (uint8_t)(SP_LALA_BOW + step);
        } else if (pl->dir == DIR_UP) {
            b = step ? SP_LOLO_U1 : SP_LOLO_U0;
            t0 = (uint8_t)(SP_LALA_BOW + 2u + step); t1 = (uint8_t)(b + 1u);
        } else {
            b = step ? SP_LOLO_R1 : SP_LOLO_R0;
            t0 = (uint8_t)(SP_LALA_BOW + 4u + step); t1 = (uint8_t)(b + 1u);
            if (pl->dir == DIR_LEFT) fl = 0x0Fu;
        }
        g_blit_remap = 0xC5u;
        if (!fl) Blit16Q(t0, t1, (uint8_t)(b + 2u), (uint8_t)(b + 3u), sx, sy, 0x00u);
        else     Blit16Q(t1, t0, (uint8_t)(b + 3u), (uint8_t)(b + 2u), sx, sy, 0x0Fu);
        g_blit_remap = 0u;
    } else {
        if (pl->dir == DIR_DOWN) {
            uint8_t sp = (phase == 1u) ? SP_LOLO_D1 : ((phase == 3u) ? SP_LOLO_D2 : SP_LOLO_D0);
            Blit16Asym(sp, sx, sy, false);
        } else if (pl->dir == DIR_UP) {
            uint8_t sp = (phase == 1u) ? SP_LOLO_U1 : ((phase == 3u) ? SP_LOLO_U2 : SP_LOLO_U0);
            Blit16Asym(sp, sx, sy, false);
        } else {
            Blit16Asym(step ? SP_LOLO_R1 : SP_LOLO_R0, sx, sy, pl->dir == DIR_LEFT);
        }
    }
}

static void RenderEnemySprite(const Enemy *e) {
    uint8_t sx = (uint8_t)(FIRSTMAPX * 8u + e->x);
    uint8_t sy = (uint8_t)(FIRSTMAPY * 8u + e->y);

    if (e->type == EN_EXPLODE) {
        uint8_t t = (e->timer & 4u) ? SP_POP0 : SP_POP1;
        Blit8(SpPtr(t), (uint8_t)(sx + 4u), (uint8_t)(sy + 4u), false);
        return;
    }
    if (e->state == EST_SPAWN_BOX) {
        Blit16Sym(SP_RESPAWN_H, sx, sy);
        return;
    }
    if (e->state == EST_EGG_WATER) {
        Blit16Asym(SP_EGG, sx, sy, false);
        return;
    }
    if (e->state == EST_EGG_SINK) {
        if (e->timer > 60u) {
            Blit16Asym(SP_EGG, sx, sy, false);
        } else if (e->timer > 30u) {
            Blit16Sym(SP_EGG_SINK1_H, sx, sy);
        } else {
            Blit16Sym(SP_EGG_SINK2_H, sx, sy);
        }
        return;
    }
    if (e->state == EST_EGG || e->state == EST_EGG_FLY) {
        Blit16Asym(SP_EGG, sx, sy, false);
        return;
    }
    if (e->state == EST_EGG_CRACK) {
        Blit16Asym(SP_EGG_CRACK, sx, sy, false);
        return;
    }
    if (e->state != EST_NORMAL && e->state != EST_ROLL) return;

    switch (e->type) {
        case EN_SNAKEY: {
            uint8_t pose = SnakeyPose(e->anim);
            if (pose == 1u || pose == 2u) {
                Blit16Asym(SP_SNAKEY_FL, sx, sy, pose == 2u);
            }
            break;
        }
        case EN_DON:
            /* Authentic NES ($C879: LDA $62; AND #$08): chomp every 8 frames, consistent purplish palette! */
            Blit16Sym(((g_frame >> 3) & 1u) ? SP_DON_1_H : SP_DON_0_H, sx, sy);
            break;
        case EN_ALMA: {
            /* Authentic NES ($C69C..$C6D5): Gray in Lolo 1/2/3, Red in Eggerland Mystery ({14->4} remap, -896 B Flash!) */
            if (room.campaign == 3u) g_blit_remap = 0xE4u;
            if (e->state == EST_ROLL) {
                uint8_t rf = (g_frame >> 2) & 1u;
                Blit16Asym(rf ? SP_ALMA_ROLL1 : SP_ALMA_ROLL0, sx, sy, e->dir == DIR_LEFT);
            } else {
                uint8_t ph = (g_frame >> 2) & 3u;
                if (e->dir == DIR_DOWN)    Blit16WalkUD(SP_ALMA_D0_H, SP_ALMA_D1_H, (uint8_t)((ph + 1u) & 3u), sx, sy);
                else if (e->dir == DIR_UP) Blit16WalkUD(SP_ALMA_U0_H, SP_ALMA_U1_H, (uint8_t)((ph + 1u) & 3u), sx, sy);
                else {
                    uint8_t sp = (ph == 0u) ? SP_ALMA_R0 : ((ph == 2u) ? SP_ALMA_R2 : SP_ALMA_R1);
                    Blit16Asym(sp, sx, sy, e->dir == DIR_LEFT);
                }
            }
            g_blit_remap = 0u;
            break;
        }
        case EN_LEEPER: {
            /* Authentic NES ($C4A3..$C4D2): 2-frame hopping Leeper + gentle 2px hop Y-bob! */
            uint8_t sub = (uint8_t)((e->x | e->y) & 7u);
            bool hop = (sub >= 1u && sub <= 6u);
            uint8_t hsy = sy;
            if (sub == 3u || sub == 4u)      hsy = (uint8_t)(sy - 2u);
            else if (sub == 2u || sub == 5u) hsy = (uint8_t)(sy - 1u);

            if (e->dir == DIR_DOWN)      Blit16Sym(hop ? SP_LEEPER_D1_H : SP_LEEPER_D0_H, sx, hsy);
            else if (e->dir == DIR_UP)   Blit16Sym(hop ? SP_LEEPER_U1_H : SP_LEEPER_U0_H, sx, hsy);
            else                         Blit16Asym(hop ? SP_LEEPER_R1 : SP_LEEPER_R0, sx, hsy, e->dir == DIR_LEFT);
            break;
        }
        case EN_SKULL:
            /* Authentic NES ($C927..$C929): Skull jaw chomps every 16 frames! */
            Blit16Sym((g_frame & 16u) ? SP_SKULL_1_HALF : SP_SKULL_0_HALF, sx, sy);
            break;
        case EN_ROCKY: {
            /* Authentic HAL ($C606..$C626) Rocky animation with feet:
             *   e->timer == 0 (stopped): neutral feet; == 1 (patrol): 0.5x cycle; == 2 (CHARGE): 2x cycle! */
            uint8_t rstate = (uint8_t)(e->timer & 3u);
            uint8_t rph = 0u;
            if (rstate == 2u)      rph = (g_frame >> 2) & 3u;
            else if (rstate == 1u) rph = (g_frame >> 3) & 3u;

            if (e->dir == DIR_DOWN || e->dir == DIR_UP) {
                uint8_t top = (e->dir == DIR_DOWN) ? SP_ROCKY_D0_H : SP_ROCKY_U0_H;
                uint8_t b0  = (uint8_t)(top + 1u);
                uint8_t b1  = (e->dir == DIR_DOWN) ? SP_ROCKY_D1_B : SP_ROCKY_U1_B;
                Blit16Q(top, top, (rph == 3u) ? b1 : b0, (rph == 1u) ? b1 : b0, sx, sy, 0x0Au);
            } else {
                uint8_t b = (rph & 1u) ? (uint8_t)(SP_ROCKY_R + 3u) : (uint8_t)(SP_ROCKY_R + 1u);
                if (e->dir != DIR_LEFT) Blit16Q(SP_ROCKY_U0_H, SP_ROCKY_R, b, (uint8_t)(b + 1u), sx, sy, 0x00u);
                else                    Blit16Q(SP_ROCKY_R, SP_ROCKY_U0_H, (uint8_t)(b + 1u), b, sx, sy, 0x0Fu);
            }
            break;
        }
        default:
            break;
    }
}

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Top-border VBlank deadline guard: ONLY triggers when in TOP BORDER (sync_phase==1 AND
 * sync_pulse > 64) within 4 scanlines of active video start (SYNC_HSYNC_PULSES - FIRST_RENDER_LINE)!
 * CRITICAL: WaitVsync(1) wakes in BOTTOM BORDER (sync_phase==1, sync_pulse=~17 counting down to 0)
 * with ~54 full VBlank scanlines ahead — checking sync_pulse > 64 ensures we NEVER falsely abort
 * enemy rendering in the bottom border! */
static inline bool RenderDeadlineReached(void) {
    if ((sync_phase & 1u) == 0u) return false; /* in VSync pre/post-EQ: plenty of time! */
    uint8_t sp = sync_pulse;
    return (sp > 64u && sp <= (uint8_t)(SYNC_HSYNC_PULSES - FIRST_RENDER_LINE + 2u));
}

static void RenderPlayfieldSprites(void) {
    uint8_t cnt = room.num_enemies;

    // 1. Floating Water Eggs FIRST so players render ON TOP when riding a raft!
    //    (Hidden once death flailing starts, matching NES $B21F: JSR $D03A!)
    bool hide_enemies = (players[0].dead >= 5u || players[1].dead >= 5u);
    if (!hide_enemies) {
        for (uint8_t i = 0; i < cnt; i++) {
            const Enemy *e = &enemies[i];
            if (e->type != EN_NONE && (e->state == EST_EGG_WATER || e->state == EST_EGG_SINK)) {
                RenderEnemySprite(e);
            }
        }
    }

    // 2. Players: Lolo (P1) and Lala (P2 in Co-op) (guaranteed RAM tiles, always on top of Water Eggs)
    if (hide_enemies) {
        RenderPlayerSprite(g_anim_player);
        return;
    }
    RenderPlayerSprite(0u);
    RenderPlayerSprite(1u);

    // 2b. Room-start warp hole telegraph: flash authentic respawn square framer 3x on all warp holes!
    if (g_app_state == APP_PLAYING && room.warp_flash_timer > 0u && ((room.warp_flash_timer & 16u) != 0u)) {
        for (uint8_t w = 0; w < room.num_warps; w++) {
            uint8_t wx = (uint8_t)(FIRSTMAPX * 8u + ((room.warps[w] & 0x0Fu) << 4));
            uint8_t wy = (uint8_t)(FIRSTMAPY * 8u + ((room.warps[w] >> 4) << 4));
            Blit16Sym(SP_RESPAWN_H, wx, wy);
        }
    }

    // 3. Active pushed Emerald Framers (P1 & P2, blit directly from M74BgTiles!)
    for (uint8_t pb = 0; pb < 2u; pb++) {
        if (!pblocks[pb].active) continue;
        uint8_t sx = (uint8_t)(FIRSTMAPX * 8u + pblocks[pb].x);
        uint8_t sy = (uint8_t)(FIRSTMAPY * 8u + pblocks[pb].y);
        Blit8(BgSpPtr(BG_EMERALD + 0u), sx,               sy,               false);
        Blit8(BgSpPtr(BG_EMERALD + 1u), (uint8_t)(sx+8u), sy,               false);
        Blit8(BgSpPtr(BG_EMERALD + 2u), sx,               (uint8_t)(sy+8u), false);
        Blit8(BgSpPtr(BG_EMERALD + 3u), (uint8_t)(sx+8u), (uint8_t)(sy+8u), false);
    }

    // 4. Projectiles (authentic NES CHR sprites: 16x16 Medusa laser spear, 16x16 Gol fireball comet, 8x8 Lolo orb)
    for (uint8_t i = 0; i < MAX_PROJ; i++) {
        if (projs[i].type == PROJ_NONE) continue;
        if (projs[i].type == PROJ_MEDUSA) {
            uint8_t sx = (uint8_t)(FIRSTMAPX * 8u + projs[i].x);
            uint8_t sy = (uint8_t)(FIRSTMAPY * 8u + projs[i].y);
            uint8_t base = (projs[i].dir == DIR_DOWN) ? SP_BEAM_D_H
                         : ((projs[i].dir == DIR_UP) ? SP_BEAM_U_H : SP_BEAM_H_H);
            Blit16Sym(base, sx, sy);
        } else if (projs[i].type == PROJ_GOL) {
            uint8_t sx = (uint8_t)(FIRSTMAPX * 8u + projs[i].x);
            uint8_t sy = (uint8_t)(FIRSTMAPY * 8u + projs[i].y);
            if (projs[i].dir == DIR_DOWN)      Blit16Sym(SP_FIRE_D_H, sx, sy);
            else if (projs[i].dir == DIR_UP)   Blit16Sym(SP_FIRE_U_H, sx, sy);
            else                               Blit16Asym(SP_FIRE_R, sx, sy, projs[i].dir == DIR_LEFT);
        } else {
            uint8_t sx = (uint8_t)(FIRSTMAPX * 8u + projs[i].x + 4u);
            uint8_t sy = (uint8_t)(FIRSTMAPY * 8u + projs[i].y + 4u);
            Blit8(SpPtr(SP_SHOT), sx, sy, false);
        }
    }

    // 5. Moving enemies (rotate start index + DigDug-style VBlank deadline guard!)
    if (cnt > 0u) {
        uint8_t start = (uint8_t)(g_frame % cnt);
        for (uint8_t n = 0; n < cnt; n++) {
            if (RenderDeadlineReached()) break;
            uint8_t idx = (uint8_t)(start + n);
            if (idx >= cnt) idx = (uint8_t)(idx - cnt);
            const Enemy *e = &enemies[idx];
            if (e->type == EN_NONE || e->state == EST_RESPAWN) continue;
            if (e->state == EST_EGG_WATER || e->state == EST_EGG_SINK) continue;
            if (EnemyUsesBgTile(e)) continue;
            RenderEnemySprite(e);
        }
    }
}

// Smoothly fade in a freshly loaded room with Lolo & sprites already visible
static void __attribute__((noinline)) M74_FadeInRoom(void) {
    Lolo_VramRestore();
    Audio_PrefillForTransition();
    RenderPlayfieldSprites();
    M74_FadeIn();
}
