/*
 * main.c - UzeSonic16 ("Green Hill & Beyond")
 *
 * 16-color bordered-sides (128x96 scanline-doubled NTSC) Sonic-inspired high-speed
 * multi-layer parallax platformer powered by the UzeNet ESP8266 coprocessor,
 * 128 KiB SPI RAM true double buffering, and ESP8266-mixed UZMOD ProTracker chiptune +
 * simultaneous Sonic SFX streamed via ADPCM4_FAST16 at a locked 30.00 FPS.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "coproc_client.h"
#include "assets_data.h"

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32) */
static const uint8_t k_uzesonic_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','Z','S','O','N','I','C','1',
    0x02u, 0x00u, 0x00u, 0x00u
};

/* ---- Hardware registers ---- */
#define SYNC_PORT        PORTB
#define SYNC_DDR         DDRB
#define SYNC_PIN_BIT     0
#define AUDIO_DDR        DDRD
#define AUDIO_PIN_BIT    7
#define AUDIO_PWM_REG    OCR2A
#define NTSC_CYCLES_LINE 1820u
#define TOTAL_LINES      262u

/* SNES Joypad pins on PORTA (strictly preserve PA4 SPI RAM CS!) */
#define PAD_PORT         PORTA
#define PAD_DDR          DDRA
#define PAD_PIN          PINA
#define PAD_DATA1_BIT    0
#define PAD_LATCH_BIT    2
#define PAD_CLK_BIT      3

#define BTN_B            (1u << 0)
#define BTN_Y            (1u << 1)
#define BTN_SELECT       (1u << 2)
#define BTN_START        (1u << 3)
#define BTN_UP           (1u << 4)
#define BTN_DOWN         (1u << 5)
#define BTN_LEFT         (1u << 6)
#define BTN_RIGHT        (1u << 7)
#define BTN_A            (1u << 8)

/* ---- Coprocessor FB_DRAW ops ---- */
#define FB_OP_RECT         0x02u
#define FB_OP_SPRITE       0x05u
#define FB_OP_TEXT_GRID    0x20u
#define FB_OP_TILEMAP_4BPP 0x21u

#define TM4_TRANSPARENT    (1u << 0)
#define TM4_WRAP_X         (1u << 1)
#define TM4_TILE0_SKIP     (1u << 3)
#define SPR_TRANSP_4BPP    (0x01u | 0x04u)
#define SPR_FLIP_X         0x02u

/* ---- Exact NTSC VSYNC & blank-line handler called by video_4bpp.S ---- */
static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__ ("1: dec %0\n\t brne 1b\n\t" : "+r" (loops));
}

static inline void vsync_wait_tcnt1_uart(uint16_t target) {
    uint16_t poll_until = (target > 90u) ? (uint16_t)(target - 90u) : 0u;
    while (TCNT1 < poll_until) {
        if (UCSR0A & (1 << RXC0)) {
            uint8_t h = g_uart_rx_head;
            g_uart_rx_buf[h] = UDR0;
            g_uart_rx_head = (uint8_t)(h + 1u);
        }
    }
    while (TCNT1 < target) { }
}

void isr_blank_line_c(void) {
    uint16_t line = g_scanline;
    if (line < 9u) {
        if (line < 3u || (line >= 6u && line < 9u)) {
            vsync_wait_tcnt1_uart(125u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(967u);
            SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(1035u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
        } else {
            vsync_wait_tcnt1_uart(840u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(976u);
            SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(1740u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
        }
        if (g_audio_enable) {
            uint16_t rp = g_audio_rpos;
            AUDIO_PWM_REG = g_audio_ring[rp & AUDIO_RING_MASK];
            g_audio_rpos = (rp + 1u) & AUDIO_RING_MASK;
        } else {
            AUDIO_PWM_REG = 128u;
        }
    }

    if (line == 232u) {
        g_vb_start_cnt++;
    }

    line++;
    if (line >= TOTAL_LINES) {
        line = 0;
        g_vblank_flag = 1;
        g_frame_counter++;
    }
    g_scanline = line;
}

/* ---- SNES Joypad Polling (PA0..PA3 only) ---- */
static uint16_t g_pad_held = 0, g_pad_prev = 0, g_pad_pressed = 0;

static void pad_init(void) {
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= ~(1 << PAD_DATA1_BIT);
    PAD_PORT |=  (1 << PAD_DATA1_BIT);
    PAD_PORT &= ~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
}

static void pad_poll(void) {
    uint16_t buttons = 0;
    PAD_PORT |= (1 << PAD_LATCH_BIT);
    delay_loops8(12);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
    delay_loops8(6);
    for (uint8_t i = 0; i < 12u; i++) {
        if (!(PAD_PIN & (1 << PAD_DATA1_BIT))) {
            buttons |= (uint16_t)(1u << i);
        }
        PAD_PORT |= (1 << PAD_CLK_BIT);
        delay_loops8(6);
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        delay_loops8(6);
    }
    g_pad_pressed = (uint16_t)(buttons & ~g_pad_prev);
    g_pad_prev = buttons;
    g_pad_held = buttons;
}

/* ---- Game Entities & State (Q8.4 fixed-point: 16 subpixels = 1 px) ---- */
#define MAX_ENEMIES    LEVEL_ENEMIES
#define MAX_SRINGS     8u
#define MAX_ORBS       4u
#define MAX_PARTICLES  8u
#define MAX_TILE_MODS  64u

#define BADNIK_NONE       0u
#define BADNIK_MOTOBUG    1u
#define BADNIK_BUZZBOMBER 2u
#define BADNIK_CRABMEAT   3u
#define BADNIK_CHOPPER    4u
#define BADNIK_POP        5u
#define BADNIK_FLICKY     6u

typedef struct {
    int16_t x, y;      /* Q4 subpixels */
    int16_t vx, vy;
    uint8_t active;    /* BADNIK_* */
    uint8_t base_y;    /* anchor Y (px) */
    uint8_t timer;
} Badnik;

typedef struct {
    int16_t x, y;
    int16_t vx, vy;
    uint8_t life;
} ScatteredRing;

typedef struct {
    int16_t x, y;
    int8_t  vx, vy;
    uint8_t life;
} Orb;

typedef struct {
    int16_t x, y;
    int8_t  vx, vy;
    uint8_t life;
    uint8_t col;
} Particle;

typedef struct {
    int16_t x, y;          /* Q4 subpixels (top-left of 14x16 sprite) */
    int16_t vx, vy;
    uint8_t on_ground;
    uint8_t coyote;
    uint8_t facing_left;
    uint8_t spinning;      /* 1 = jump ball or rolling ball */
    uint8_t rolling;       /* 1 = ground roll */
    uint8_t spindash_rev;  /* 0 = off, 1..6 = charging spin dash! */
    uint8_t shield;        /* 1 = blue shield active */
    uint8_t speed_timer;   /* >0 = Speed Shoes active! */
    uint8_t invinc_timer;  /* >0 = Star Invincibility active! */
    uint8_t invuln;        /* post-hit blink frames */
    uint8_t hurt_timer;    /* recoil control lock */
    uint8_t anim_tick;
    uint8_t won;
    uint8_t lives;
    uint16_t rings;
    uint16_t score;
} Sonic;

typedef struct {
    uint8_t tx, ty, tid;
} TileMod;

static Sonic         g_pl;
static Badnik        g_enemies[MAX_ENEMIES];
static ScatteredRing g_srings[MAX_SRINGS];
static Orb           g_orbs[MAX_ORBS];
static Particle      g_parts[MAX_PARTICLES];
static TileMod       g_mods[MAX_TILE_MODS];
static uint8_t       g_mod_cnt = 0;

static int16_t  g_cam_x = 0;
static uint16_t g_game_tick = 0;
static uint8_t  g_level = 0;       /* 0..3: Green Hill, Marble, Star Light, Scrap Brain */
static uint8_t  g_win_phase = 0;   /* 0=play, 1=signpost spin, 2=victory pose & tally */
static uint8_t  g_won_timer = 0;
static uint16_t g_win_bonus = 0;
static uint16_t g_ckpt_x = 20u;
static uint8_t  g_ckpt_y = 80u;
static uint8_t  g_fps_disp = 30;
static uint16_t g_fps_start_ntsc = 0;
static uint8_t  g_fps_frames = 0;
static uint8_t  g_demo_auto = 1;
static uint8_t  g_hud_dirty = 1;

static const uint8_t *level_fg_ptr(uint8_t lv) {
    return &g_levels_fg[(uint16_t)lv * FG_MAP_BYTES];
}

static const uint8_t *level_over_ptr(uint8_t lv) {
    return &g_levels_over[(uint16_t)lv * OVER_MAP_BYTES];
}

static uint8_t fg_get_tile(int16_t tx, int16_t ty) {
    if (tx < 0 || tx >= (int16_t)FG_MAP_W || ty < 0 || ty >= (int16_t)FG_MAP_H) return 0u;
    for (uint8_t i = 0; i < g_mod_cnt; i++) {
        if (g_mods[i].tx == (uint8_t)tx && g_mods[i].ty == (uint8_t)ty) return g_mods[i].tid;
    }
    return pgm_read_byte(level_fg_ptr(g_level) + (uint16_t)ty * FG_MAP_W + (uint16_t)tx);
}

static void fg_set_tile(uint8_t tx, uint8_t ty, uint8_t tid) {
    for (uint8_t i = 0; i < g_mod_cnt; i++) {
        if (g_mods[i].tx == tx && g_mods[i].ty == ty) {
            g_mods[i].tid = tid;
            cp_patch_fg_tile(tx, ty, tid);
            return;
        }
    }
    if (g_mod_cnt < MAX_TILE_MODS) {
        g_mods[g_mod_cnt].tx = tx;
        g_mods[g_mod_cnt].ty = ty;
        g_mods[g_mod_cnt].tid = tid;
        g_mod_cnt++;
    }
    cp_patch_fg_tile(tx, ty, tid);
}

static uint8_t tile_is_full_solid(uint8_t tid) {
    return (tid == 29u || tid == 30u || tid == 34u || tid == 38u) ? 1u : 0u;
}

static uint8_t tile_is_slope(uint8_t tid) {
    return (tid == 31u || tid == 32u) ? 1u : 0u;
}

static uint8_t tile_is_monitor(uint8_t tid) {
    return (tid >= 39u && tid <= 42u) ? 1u : 0u;
}

static void spawn_particles(int16_t wx, int16_t wy, uint8_t col) {
    static const int8_t vx_tab[4] = { -18, 18, -11, 11 };
    static const int8_t vy_tab[4] = { -38, -38, -22, -22 };
    for (uint8_t k = 0; k < 4u; k++) {
        for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
            if (!g_parts[i].life) {
                g_parts[i].x = (int16_t)(wx << 4);
                g_parts[i].y = (int16_t)(wy << 4);
                g_parts[i].vx = vx_tab[k];
                g_parts[i].vy = vy_tab[k];
                g_parts[i].life = 18u;
                g_parts[i].col = col;
                break;
            }
        }
    }
}

static void spawn_orb(int16_t wx, int16_t wy, int8_t vx, int8_t vy) {
    for (uint8_t i = 0; i < MAX_ORBS; i++) {
        if (!g_orbs[i].life) {
            g_orbs[i].x = (int16_t)(wx << 4);
            g_orbs[i].y = (int16_t)(wy << 4);
            g_orbs[i].vx = vx;
            g_orbs[i].vy = vy;
            g_orbs[i].life = 55u;
            break;
        }
    }
}

static void load_level(uint8_t lv, uint8_t full_reset, uint8_t use_ckpt) {
    if (lv >= NUM_LEVELS) lv = 0u;
    g_level = lv;
    g_mod_cnt = 0;

    cp_set_palette_P(&g_palettes_rgb332[(uint16_t)g_level * 16u]);
    cp_load_level(level_fg_ptr(g_level), level_over_ptr(g_level));
    cp_music_select(pgm_read_byte(&g_level_song[g_level]), 1u);

    if (!use_ckpt) {
        g_ckpt_x = 18u;
        g_ckpt_y = 80u;
    }

    g_pl.x = (int16_t)(g_ckpt_x << 4);
    g_pl.y = (int16_t)(g_ckpt_y << 4);
    g_pl.vx = 0;
    g_pl.vy = 0;
    g_pl.on_ground = 0;
    g_pl.coyote = 0;
    g_pl.facing_left = 0;
    g_pl.spinning = 0;
    g_pl.rolling = 0;
    g_pl.spindash_rev = 0;
    g_pl.speed_timer = 0;
    g_pl.invinc_timer = 0;
    g_pl.invuln = 0;
    g_pl.hurt_timer = 0;
    g_pl.anim_tick = 0;
    g_pl.won = 0;
    g_win_phase = 0;
    g_won_timer = 0;
    g_win_bonus = 0;
    g_pl.rings = 0;
    if (full_reset) {
        g_pl.shield = 0;
        g_pl.lives = 3;
        g_pl.score = 0;
    }

    int16_t cx = (int16_t)g_ckpt_x - 36;
    if (cx < 0) cx = 0;
    int16_t max_cam = (int16_t)(FG_MAP_W * 8u - FB_W);
    if (cx > max_cam) cx = max_cam;
    g_cam_x = cx;

    g_hud_dirty = 1u;
    memset(g_srings, 0, sizeof(g_srings));
    memset(g_orbs, 0, sizeof(g_orbs));
    memset(g_parts, 0, sizeof(g_parts));

    /* Spawn Zone Badnik squad! */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        uint16_t ex = pgm_read_word(&g_level_enemy_x[g_level][i]);
        uint8_t  ey = pgm_read_byte(&g_level_enemy_y[g_level][i]);
        uint8_t  et = pgm_read_byte(&g_level_enemy_type[g_level][i]);
        g_enemies[i].x = (int16_t)(ex << 4);
        g_enemies[i].y = (int16_t)(ey << 4);
        g_enemies[i].base_y = ey;
        g_enemies[i].active = et;
        g_enemies[i].timer = (uint8_t)(i * 17u);
        if (et == BADNIK_MOTOBUG) {
            g_enemies[i].vx = -14;
            g_enemies[i].vy = 0;
        } else if (et == BADNIK_BUZZBOMBER) {
            g_enemies[i].vx = -16;
            g_enemies[i].vy = 0;
        } else if (et == BADNIK_CRABMEAT) {
            g_enemies[i].vx = -9;
            g_enemies[i].vy = 0;
        } else {
            /* BADNIK_CHOPPER: leaps up out of water/lava! */
            g_enemies[i].vx = 0;
            g_enemies[i].vy = 0;
        }
    }
}

static void damage_sonic(void) {
    if (g_pl.invuln || g_pl.invinc_timer || g_pl.won) return;

    if (g_pl.shield) {
        g_pl.shield = 0;
        g_pl.invuln = 55u;
        g_pl.hurt_timer = 14u;
        g_pl.vy = -44;
        g_pl.vx = g_pl.facing_left ? 28 : -28;
        g_pl.on_ground = 0;
        g_pl.spinning = 0;
        g_pl.rolling = 0;
        cp_sfx_hurt();
        spawn_particles((int16_t)((g_pl.x >> 4) + 7), (int16_t)((g_pl.y >> 4) + 8), 15u);
        return;
    }

    if (g_pl.rings > 0u) {
        /* Iconic Sonic Ring Scatter! */
        uint8_t n = (g_pl.rings > MAX_SRINGS) ? MAX_SRINGS : (uint8_t)g_pl.rings;
        g_pl.rings = 0;
        static const int16_t rvx[8] = { -36, 36, -24, 24, -46, 46, -14, 14 };
        static const int16_t rvy[8] = { -58, -58, -68, -68, -44, -44, -74, -74 };
        int16_t sx = (g_pl.x >> 4) + 3;
        int16_t sy = (g_pl.y >> 4) + 2;
        for (uint8_t i = 0; i < n; i++) {
            g_srings[i].x = (int16_t)(sx << 4);
            g_srings[i].y = (int16_t)(sy << 4);
            g_srings[i].vx = rvx[i];
            g_srings[i].vy = rvy[i];
            g_srings[i].life = 115u;
        }
        g_pl.invuln = 65u;
        g_pl.hurt_timer = 16u;
        g_pl.vy = -50;
        g_pl.vx = g_pl.facing_left ? 30 : -30;
        g_pl.on_ground = 0;
        g_pl.spinning = 0;
        g_pl.rolling = 0;
        cp_sfx_scatter();
        return;
    }

    /* 0 rings -> lose a life! */
    cp_sfx_hurt();
    if (g_pl.lives > 1u) {
        g_pl.lives--;
        load_level(g_level, 0u, 1u);
    } else {
        load_level(0u, 1u, 0u);
    }
}

static void smash_monitor(uint8_t tx, uint8_t ty, uint8_t tid) {
    fg_set_tile(tx, ty, 43u); /* Smashed CRT pedestal */
    spawn_particles((int16_t)(tx * 8u + 4u), (int16_t)(ty * 8u + 4u), 14u);
    g_pl.score += 100u;
    cp_sfx_powerup();
    if (tid == 39u) {
        g_pl.rings += 10u;
        cp_sfx_ring();
    } else if (tid == 40u) {
        g_pl.shield = 1u;
    } else if (tid == 41u) {
        g_pl.speed_timer = 240u; /* 8 seconds of Speed Shoes! */
    } else if (tid == 42u) {
        g_pl.invinc_timer = 240u; /* 8 seconds of Star Invincibility! */
    }
}

static void check_world_pickups(int16_t px, int16_t py) {
    int16_t tx0 = (px + 2) >> 3, tx1 = (px + 11) >> 3;
    int16_t ty0 = (py + 2) >> 3, ty1 = (py + 15) >> 3;
    for (int16_t ty = ty0; ty <= ty1; ty++) {
        for (int16_t tx = tx0; tx <= tx1; tx++) {
            uint8_t tid = fg_get_tile(tx, ty);
            if (tid == 35u) {
                /* Golden Ring pickup! */
                fg_set_tile((uint8_t)tx, (uint8_t)ty, 0u);
                g_pl.rings++;
                g_pl.score += 10u;
                cp_sfx_ring();
            } else if (tid == 36u || tid == 37u) {
                /* Red Spring (36) or Yellow Super Spring (37)! */
                g_pl.vy = (tid == 37u) ? -122 : -100;
                g_pl.y = (int16_t)(((ty << 3) - 16) << 4);
                g_pl.on_ground = 0;
                g_pl.spinning = 0;
                g_pl.rolling = 0;
                g_pl.spindash_rev = 0;
                cp_sfx_spring();
                spawn_particles((int16_t)(tx * 8 + 4), (int16_t)(ty * 8 + 2), (tid == 37u) ? 14u : 12u);
            } else if (tile_is_monitor(tid)) {
                /* Smash Item Monitor if spinning, rolling, invincible, or stomping from above! */
                if (g_pl.spinning || g_pl.rolling || g_pl.invinc_timer || g_pl.vy > 0) {
                    smash_monitor((uint8_t)tx, (uint8_t)ty, tid);
                    if (!g_pl.on_ground && g_pl.vy > 0) g_pl.vy = -52;
                }
            } else if (tid == 58u) {
                /* Starpost Checkpoint! */
                uint16_t cx = (uint16_t)(tx * 8);
                if (cx > g_ckpt_x) {
                    g_ckpt_x = cx;
                    g_ckpt_y = (uint8_t)((ty - 1) * 8);
                    cp_sfx_ring();
                    spawn_particles((int16_t)(tx * 8 + 4), (int16_t)(ty * 8 + 2), 14u);
                }
            } else if (tid == 44u || tid == 54u || tid == 55u) {
                /* Spikes or Molten Lava! */
                if (tid == 54u || tid == 55u) {
                    /* Lava burns through invuln if fell deep, else normal Sonic damage */
                    damage_sonic();
                } else {
                    damage_sonic();
                }
            }
        }
    }
}

/* Compute walkable ground Y for Sonic's center X across flat solid tiles, 45° slopes & bridges */
static int16_t probe_ground_y(int16_t cx, int16_t feet_y, int16_t prev_feet_y) {
    int16_t tx = cx >> 3;
    int16_t ty_start = (feet_y - 4) >> 3;
    int16_t ty_end   = (feet_y + 6) >> 3;
    if (ty_start < 0) ty_start = 0;
    if (ty_end >= (int16_t)FG_MAP_H) ty_end = (int16_t)FG_MAP_H - 1;

    int16_t best_y = 9999;
    for (int16_t ty = ty_start; ty <= ty_end; ty++) {
        uint8_t tid = fg_get_tile(tx, ty);
        int16_t surf = 9999;
        if (tid == 31u) {
            /* 45-deg UP slope (/): left edge = ty*8+7, right edge = ty*8 */
            surf = (int16_t)((ty << 3) + (7 - (cx & 7)));
        } else if (tid == 32u) {
            /* 45-deg DOWN slope (\): left edge = ty*8, right edge = ty*8+7 */
            surf = (int16_t)((ty << 3) + (cx & 7));
        } else if (tile_is_full_solid(tid)) {
            surf = (int16_t)(ty << 3);
        } else if (tid == 33u) {
            /* One-way suspension bridge: land only when descending from above */
            int16_t by = (int16_t)(ty << 3);
            if (prev_feet_y <= by + 4 && feet_y >= by - 1) {
                surf = by;
            }
        }
        if (surf < best_y && feet_y >= surf - 4 && prev_feet_y <= surf + 7) {
            best_y = surf;
        }
    }
    return best_y;
}

static void update_game(void) {
    g_game_tick++;

    if (g_pad_held != 0u) g_demo_auto = 0u;

    uint16_t held = g_pad_held;
    uint16_t pressed = g_pad_pressed;

    /* SELECT quick-warps between the 4 Sonic Zones! */
    if (!g_demo_auto && (pressed & BTN_SELECT)) {
        load_level((uint8_t)((g_level + 1u) % NUM_LEVELS), 0u, 0u);
        return;
    }

    /* Smart Attract/Demo AI so booting immediately showcases Sonic speed, slopes, rings & Badniks! */
    if (g_demo_auto && !g_pl.won) {
        held = BTN_RIGHT;
        int16_t px = g_pl.x >> 4;
        int16_t py = g_pl.y >> 4;
        uint8_t ahead_wall = fg_get_tile((px + 16) >> 3, (py + 10) >> 3);
        uint8_t ahead_gap  = fg_get_tile((px + 18) >> 3, (py + 18) >> 3);
        uint8_t ahead_haz  = fg_get_tile((px + 14) >> 3, (py + 14) >> 3);
        if (g_pl.on_ground && (tile_is_full_solid(ahead_wall) || ahead_haz == 44u || ahead_haz == 54u ||
            (!tile_is_full_solid(ahead_gap) && !tile_is_slope(ahead_gap) && ahead_gap != 33u && ahead_gap != 36u && ahead_gap != 37u))) {
            pressed |= BTN_B;
            held |= BTN_B;
        }
        if (g_pl.vy < 0) held |= BTN_B;
        for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
            uint8_t et = g_enemies[i].active;
            if (et >= 1u && et <= 4u) {
                int16_t dx = (g_enemies[i].x >> 4) - px;
                if (dx > 8 && dx < 30 && g_pl.on_ground) {
                    pressed |= BTN_B;
                    held |= BTN_B;
                }
            }
        }
    }

    /* ---- Goal Signpost Victory Sequence ---- */
    if (g_pl.won) {
        int16_t max_cam = (int16_t)(FG_MAP_W * 8u - FB_W);
        g_cam_x += (max_cam - g_cam_x) >> 3;
        if (g_cam_x > max_cam) g_cam_x = max_cam;

        /* Decelerate Sonic smoothly to a triumphant stop */
        if (g_pl.vx > 3) g_pl.vx -= 3;
        else if (g_pl.vx < -3) g_pl.vx += 3;
        else g_pl.vx = 0;
        g_pl.x += g_pl.vx;
        if (!g_pl.on_ground) {
            g_pl.vy += 6;
            if (g_pl.vy > 72) g_pl.vy = 72;
            int16_t prev_f = (g_pl.y >> 4) + 16;
            g_pl.y += g_pl.vy;
            int16_t gy = probe_ground_y((g_pl.x >> 4) + 7, (g_pl.y >> 4) + 16, prev_f);
            if (gy < 9999) {
                g_pl.y = (int16_t)((gy - 16) << 4);
                g_pl.vy = 0;
                g_pl.on_ground = 1;
                g_pl.spinning = 0;
                g_pl.rolling = 0;
            }
        } else {
            g_pl.spinning = 0;
            g_pl.rolling = 0;
        }

        uint16_t sign_tx = pgm_read_word(&g_level_sign_x[g_level]) >> 3;
        g_won_timer++;
        if (g_win_phase == 1u) {
            /* Rapidly flip signpost between Eggman (52) and Sonic (53)! */
            if ((g_won_timer & 3u) == 0u) {
                fg_set_tile((uint8_t)sign_tx, 10u, (g_won_timer & 4u) ? 53u : 52u);
            }
            if (g_won_timer >= 42u) {
                g_win_phase = 2u;
                g_won_timer = 0u;
                fg_set_tile((uint8_t)sign_tx, 10u, 53u); /* Lock on SONIC face! */
                g_win_bonus = (uint16_t)(500u + g_pl.rings * 100u);
                g_pl.score += g_win_bonus;
                g_hud_dirty = 1u;
                spawn_particles((int16_t)(sign_tx * 8u + 4u), 80, 14u);
            }
        } else {
            if ((g_won_timer == 14u || g_won_timer == 34u || g_won_timer == 54u)) {
                spawn_particles((int16_t)(sign_tx * 8u + ((g_won_timer & 16u) ? -14 : 18)), 56, 14u);
                cp_sfx_ring();
            }
            if (g_won_timer > 95u || (pressed & (BTN_START | BTN_A | BTN_B))) {
                if (g_level + 1u < NUM_LEVELS) {
                    load_level((uint8_t)(g_level + 1u), 0u, 0u);
                } else {
                    load_level(0u, 1u, 0u);
                }
            }
        }
        /* Keep celebration particles moving */
        for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
            if (!g_parts[i].life) continue;
            g_parts[i].x += g_parts[i].vx;
            g_parts[i].y += g_parts[i].vy;
            g_parts[i].vy += 5;
            g_parts[i].life--;
        }
        return;
    }

    /* Timers */
    if (g_pl.invuln) g_pl.invuln--;
    if (g_pl.hurt_timer) g_pl.hurt_timer--;
    if (g_pl.speed_timer) g_pl.speed_timer--;
    if (g_pl.invinc_timer) {
        g_pl.invinc_timer--;
        if ((g_game_tick & 3u) == 0u) {
            spawn_particles((int16_t)((g_pl.x >> 4) + 7), (int16_t)((g_pl.y >> 4) + 8), 14u);
        }
    }

    /* ---- Sonic Momentum, Spin Dash & Rolling Controls ---- */
    int16_t max_vx = g_pl.speed_timer ? 88 : 68;
    int16_t accel  = g_pl.speed_timer ? 6 : 4;
    uint8_t jump_btn = (uint8_t)((pressed & (BTN_B | BTN_A)) != 0u);
    uint8_t jump_held = (uint8_t)((held & (BTN_B | BTN_A)) != 0u);

    if (!g_pl.hurt_timer) {
        if (g_pl.on_ground && g_pl.spindash_rev > 0u) {
            /* Charging Spin Dash on the spot! */
            g_pl.vx = 0;
            g_pl.spinning = 1u;
            if (held & BTN_LEFT) g_pl.facing_left = 1u;
            else if (held & BTN_RIGHT) g_pl.facing_left = 0u;
            if (jump_btn) {
                if (g_pl.spindash_rev < 6u) g_pl.spindash_rev++;
                cp_sfx_spindash(g_pl.spindash_rev);
                spawn_particles((int16_t)((g_pl.x >> 4) + (g_pl.facing_left ? 13 : 1)),
                                (int16_t)((g_pl.y >> 4) + 14), 2u);
            }
            if (!(held & BTN_DOWN)) {
                /* LAUNCH SPIN DASH!! */
                int16_t spd = (int16_t)(58 + g_pl.spindash_rev * 6);
                g_pl.vx = g_pl.facing_left ? -spd : spd;
                g_pl.rolling = 1u;
                g_pl.spinning = 1u;
                g_pl.spindash_rev = 0u;
                cp_sfx_dash_release();
            }
        } else if (g_pl.on_ground && (held & BTN_DOWN) && !g_pl.rolling) {
            if (g_pl.vx >= 14 || g_pl.vx <= -14) {
                /* Curl into fast Sonic Roll! */
                g_pl.rolling = 1u;
                g_pl.spinning = 1u;
                cp_sfx_jump();
            } else if (jump_btn) {
                /* Initiate Spin Dash! */
                g_pl.spindash_rev = 1u;
                g_pl.spinning = 1u;
                g_pl.vx = 0;
                cp_sfx_spindash(1u);
                spawn_particles((int16_t)((g_pl.x >> 4) + (g_pl.facing_left ? 13 : 1)),
                                (int16_t)((g_pl.y >> 4) + 14), 2u);
            } else {
                /* Decelerate while crouching */
                if (g_pl.vx > 3) g_pl.vx -= 3;
                else if (g_pl.vx < -3) g_pl.vx += 3;
                else g_pl.vx = 0;
            }
        } else if (g_pl.rolling && g_pl.on_ground) {
            /* Rolling physics: very low friction, can brake slightly by pulling opposite */
            if (g_pl.vx > 0) {
                g_pl.vx -= (held & BTN_LEFT) ? 4 : 1;
                if (g_pl.vx < 8) { g_pl.rolling = 0; g_pl.spinning = 0; }
            } else if (g_pl.vx < 0) {
                g_pl.vx += (held & BTN_RIGHT) ? 4 : 1;
                if (g_pl.vx > -8) { g_pl.rolling = 0; g_pl.spinning = 0; }
            } else {
                g_pl.rolling = 0;
                g_pl.spinning = 0;
            }
        } else {
            /* Standard Sonic run / air control */
            if (held & BTN_RIGHT) {
                g_pl.facing_left = 0;
                if (g_pl.vx < 0) g_pl.vx += 9; /* snappy Sonic skid turn! */
                else g_pl.vx += accel;
                if (g_pl.vx > max_vx) g_pl.vx = max_vx;
            } else if (held & BTN_LEFT) {
                g_pl.facing_left = 1;
                if (g_pl.vx > 0) g_pl.vx -= 9;
                else g_pl.vx -= accel;
                if (g_pl.vx < -max_vx) g_pl.vx = -max_vx;
            } else {
                if (g_pl.vx > 2) g_pl.vx -= 2;
                else if (g_pl.vx < -2) g_pl.vx += 2;
                else g_pl.vx = 0;
            }
        }

        /* Spin Jump (B or A only — NEVER BTN_UP!) */
        if (jump_btn && !g_pl.spindash_rev && (g_pl.on_ground || g_pl.coyote > 0u)) {
            g_pl.vy = -78;
            g_pl.on_ground = 0;
            g_pl.coyote = 0;
            g_pl.rolling = 0;
            g_pl.spinning = 1u;
            cp_sfx_jump();
        }
        /* Variable jump height on early release */
        if (!jump_held && g_pl.vy < -32 && g_pl.spinning) {
            g_pl.vy = -32;
        }
    }

    /* Gravity */
    if (!g_pl.on_ground) {
        g_pl.vy += 6;
        if (g_pl.vy > 86) g_pl.vy = 86;
    }

    /* Speed Dash Panel & Slope Momentum Boost when grounded! */
    if (g_pl.on_ground) {
        int16_t cx = (g_pl.x >> 4) + 7;
        int16_t fy = (g_pl.y >> 4) + 16;
        uint8_t under = fg_get_tile(cx >> 3, fy >> 3);
        uint8_t in_ft = fg_get_tile(cx >> 3, (fy - 2) >> 3);
        if (under == 38u) {
            int16_t boost = (g_pl.vx < -16) ? -86 : 86;
            if ((boost > 0 && g_pl.vx < 78) || (boost < 0 && g_pl.vx > -78)) {
                cp_sfx_boost();
                spawn_particles(cx, fy - 4, 14u);
            }
            g_pl.vx = boost;
            g_pl.facing_left = (boost < 0) ? 1u : 0u;
        }
        /* Slope rolling speed boost! */
        if (in_ft == 32u || under == 32u) {
            if (g_pl.rolling && g_pl.vx >= 0 && g_pl.vx < 92) g_pl.vx += 4;
            else if (g_pl.vx > 0 && g_pl.vx < max_vx + 10) g_pl.vx += 2;
        } else if (in_ft == 31u || under == 31u) {
            if (g_pl.rolling && g_pl.vx <= 0 && g_pl.vx > -92) g_pl.vx -= 4;
            else if (g_pl.vx < 0 && g_pl.vx > -(max_vx + 10)) g_pl.vx -= 2;
        }
    }

    /* ---- Horizontal Movement & Wall Collision (slope-friendly!) ---- */
    int16_t prev_feet_y = (g_pl.y >> 4) + 16;
    g_pl.x += g_pl.vx;
    if (g_pl.x < 0) { g_pl.x = 0; g_pl.vx = 0; }
    int16_t max_px = (int16_t)((FG_MAP_W * 8u - 16u) << 4);
    if (g_pl.x > max_px) { g_pl.x = max_px; g_pl.vx = 0; }

    {
        int16_t px = g_pl.x >> 4;
        int16_t py = g_pl.y >> 4;
        int16_t ty_top = (py + 2) >> 3;
        int16_t ty_mid = (py + 8) >> 3; /* Only upper/mid body blocks walls so slopes step smoothly! */
        if (g_pl.vx > 0) {
            int16_t tx = (px + 12) >> 3;
            if (tile_is_full_solid(fg_get_tile(tx, ty_top)) || tile_is_full_solid(fg_get_tile(tx, ty_mid))) {
                g_pl.x = (int16_t)(((tx << 3) - 12) << 4);
                g_pl.vx = 0;
                g_pl.rolling = 0;
            }
        } else if (g_pl.vx < 0) {
            int16_t tx = (px + 2) >> 3;
            if (tile_is_full_solid(fg_get_tile(tx, ty_top)) || tile_is_full_solid(fg_get_tile(tx, ty_mid))) {
                g_pl.x = (int16_t)((((tx + 1) << 3) - 2) << 4);
                g_pl.vx = 0;
                g_pl.rolling = 0;
            }
        }
    }

    /* ---- Vertical Movement, Slopes & Ground Tracking ---- */
    g_pl.y += g_pl.vy;
    {
        int16_t px = g_pl.x >> 4;
        int16_t py = g_pl.y >> 4;
        int16_t cx = px + 7;
        int16_t feet_y = py + 16;

        if (g_pl.vy >= 0) {
            int16_t gy = probe_ground_y(cx, feet_y, prev_feet_y);
            if (gy == 9999) {
                /* Also check slight left/right foot edges for crisp ledge support */
                int16_t gl = probe_ground_y(px + 4, feet_y, prev_feet_y);
                int16_t gr = probe_ground_y(px + 10, feet_y, prev_feet_y);
                gy = (gl < gr) ? gl : gr;
            }
            if (gy < 9999) {
                g_pl.y = (int16_t)((gy - 16) << 4);
                g_pl.vy = 0;
                if (!g_pl.on_ground && !g_pl.rolling) g_pl.spinning = 0;
                g_pl.on_ground = 1;
                g_pl.coyote = 4u;
            } else {
                if (g_pl.on_ground) {
                    /* Check downward slope snap so running downhill stays glued! */
                    int16_t snap = probe_ground_y(cx, (int16_t)(feet_y + 5), prev_feet_y);
                    if (snap < 9999 && snap <= feet_y + 6) {
                        g_pl.y = (int16_t)((snap - 16) << 4);
                        g_pl.vy = 0;
                        g_pl.on_ground = 1;
                        g_pl.coyote = 4u;
                    } else {
                        g_pl.on_ground = 0;
                    }
                } else {
                    if (g_pl.coyote) g_pl.coyote--;
                }
            }
        } else {
            g_pl.on_ground = 0;
            if (g_pl.coyote) g_pl.coyote--;
            int16_t ty = (py + 1) >> 3;
            uint8_t tl = fg_get_tile((px + 3) >> 3, ty);
            uint8_t tr = fg_get_tile((px + 10) >> 3, ty);
            if (tile_is_full_solid(tl) || tile_is_full_solid(tr)) {
                g_pl.y = (int16_t)((((ty + 1) << 3) - 1) << 4);
                g_pl.vy = 0;
            }
        }
    }

    /* Fall into bottomless pit */
    if ((g_pl.y >> 4) > 118) {
        cp_sfx_hurt();
        if (g_pl.lives > 1u) {
            g_pl.lives--;
            load_level(g_level, 0u, 1u);
        } else {
            load_level(0u, 1u, 0u);
        }
        return;
    }

    /* Advance Sonic's animation faster as speed climbs! */
    {
        int16_t avx = (g_pl.vx < 0) ? -g_pl.vx : g_pl.vx;
        g_pl.anim_tick += (uint8_t)(1u + (avx >> 4));
    }

    int16_t px = g_pl.x >> 4;
    int16_t py = g_pl.y >> 4;

    /* Pickups: Rings, Springs, Item Monitors, Starposts, Spikes/Lava */
    check_world_pickups(px, py);

    /* Goal Signpost trigger! */
    uint16_t sign_x = pgm_read_word(&g_level_sign_x[g_level]);
    if (px >= (int16_t)sign_x - 4) {
        g_pl.won = 1u;
        g_win_phase = 1u;
        g_won_timer = 0u;
        g_hud_dirty = 1u;
        cp_sfx_signpost();
        cp_music_select(1u, 0u); /* Act Clear Fanfare! */
        return;
    }

    /* Responsive Sonic look-ahead camera */
    int16_t look = g_pl.facing_left ? 72 : 44;
    int16_t target_cam = px - look;
    if (target_cam < 0) target_cam = 0;
    int16_t max_cam = (int16_t)(FG_MAP_W * 8u - FB_W);
    if (target_cam > max_cam) target_cam = max_cam;
    int16_t diff = target_cam - g_cam_x;
    if (diff > 10) diff = 10;
    else if (diff < -10) diff = -10;
    g_cam_x += diff;

    /* ---- Update Badniks (Motobug, Buzz Bomber, Crabmeat, Chopper, Pop/Flicky) ---- */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Badnik *e = &g_enemies[i];
        uint8_t et = e->active;
        if (et == BADNIK_NONE) continue;

        if (et == BADNIK_POP) {
            if (e->timer) e->timer--;
            else {
                /* Morph explosion into rescued Flicky bird fluttering away! */
                e->active = BADNIK_FLICKY;
                e->vx = 18;
                e->vy = -34;
                e->timer = 36u;
            }
            continue;
        }
        if (et == BADNIK_FLICKY) {
            e->x += e->vx;
            e->y += e->vy;
            e->vy += 2;
            if (e->vy > -8) e->vy = -22; /* happy little wing flaps! */
            if (e->timer) e->timer--;
            else e->active = BADNIK_NONE;
            continue;
        }

        int16_t ex = e->x >> 4;
        if (ex < g_cam_x - 44 || ex > g_cam_x + (int16_t)FB_W + 44) continue;

        e->timer++;
        if (et == BADNIK_MOTOBUG) {
            e->x += e->vx;
            ex = e->x >> 4;
            int16_t ey = e->y >> 4;
            int16_t probe_x = (e->vx < 0) ? (ex + 1) : (ex + 12);
            uint8_t wall  = fg_get_tile(probe_x >> 3, (ey + 6) >> 3);
            uint8_t floor = fg_get_tile(probe_x >> 3, (ey + 13) >> 3);
            if (tile_is_full_solid(wall) || (!tile_is_full_solid(floor) && !tile_is_slope(floor) && floor != 33u)) {
                e->vx = -e->vx;
            }
        } else if (et == BADNIK_BUZZBOMBER) {
            e->x += e->vx;
            if ((e->timer & 63u) == 0u) e->vx = -e->vx;
            /* Fire angled plasma stinger when overhead! */
            if ((e->timer & 63u) == 32u) {
                int16_t dx = px - ex;
                if (dx > -48 && dx < 48) {
                    spawn_orb((int16_t)(ex + 6), (int16_t)((e->y >> 4) + 8), (dx < 0) ? -14 : 14, 20);
                }
            }
        } else if (et == BADNIK_CRABMEAT) {
            if ((e->timer & 63u) < 44u) {
                e->x += e->vx;
                ex = e->x >> 4;
                int16_t ey = e->y >> 4;
                int16_t probe_x = (e->vx < 0) ? (ex + 1) : (ex + 12);
                uint8_t wall  = fg_get_tile(probe_x >> 3, (ey + 6) >> 3);
                uint8_t floor = fg_get_tile(probe_x >> 3, (ey + 13) >> 3);
                if (tile_is_full_solid(wall) || (!tile_is_full_solid(floor) && floor != 33u)) {
                    e->vx = -e->vx;
                }
            } else if ((e->timer & 63u) == 52u) {
                /* Classic Crabmeat twin arcing plasma orbs! */
                int16_t ey = e->y >> 4;
                spawn_orb((int16_t)(ex + 2), ey, -14, -30);
                spawn_orb((int16_t)(ex + 11), ey, 14, -30);
            }
        } else if (et == BADNIK_CHOPPER) {
            /* Rhythmic vertical leap out of water/lava! */
            uint8_t ph = e->timer & 63u;
            if (ph == 0u) {
                e->y = (int16_t)((uint16_t)(e->base_y + 18u) << 4);
                e->vy = -68;
            } else {
                e->y += e->vy;
                e->vy += 4;
                if ((e->y >> 4) > (int16_t)(e->base_y + 18u)) {
                    e->y = (int16_t)((uint16_t)(e->base_y + 18u) << 4);
                    e->vy = 0;
                }
            }
        }

        /* Sonic <-> Badnik collision! */
        ex = e->x >> 4;
        int16_t ey = e->y >> 4;
        int16_t dx = (px + 7) - (ex + 7);
        int16_t dy = (py + 8) - (ey + 6);
        if (dx > -11 && dx < 11 && dy > -12 && dy < 12) {
            /* Sonic destroys Badniks whenever spinning, rolling, invincible, OR landing from above! */
            if (g_pl.spinning || g_pl.rolling || g_pl.invinc_timer || (g_pl.vy > 0 && dy < 0)) {
                e->active = BADNIK_POP;
                e->timer = 10u;
                g_pl.score += 100u;
                cp_sfx_badnik();
                spawn_particles((int16_t)(ex + 6), (int16_t)(ey + 6), 2u);
                if (!g_pl.on_ground && g_pl.vy > 0) {
                    g_pl.vy = -60; /* Satisfying Sonic bounce! */
                }
            } else {
                damage_sonic();
            }
        }
    }

    /* ---- Update Physical Scattered Rings (bouncing & re-collectible!) ---- */
    for (uint8_t i = 0; i < MAX_SRINGS; i++) {
        ScatteredRing *r = &g_srings[i];
        if (!r->life) continue;
        r->life--;
        r->vy += 4;
        if (r->vy > 64) r->vy = 64;
        r->x += r->vx;
        r->y += r->vy;
        int16_t rx = r->x >> 4, ry = r->y >> 4;
        if (r->vy > 0) {
            uint8_t below = fg_get_tile((rx + 4) >> 3, (ry + 8) >> 3);
            if (tile_is_full_solid(below) || tile_is_slope(below) || below == 33u) {
                r->y = (int16_t)((((ry + 8) & ~7) - 8) << 4);
                r->vy = (int16_t)(-(r->vy * 3) >> 2); /* crisp ring bounce! */
                if (r->vy > -14) r->vy = -14;
            }
        }
        /* Re-collect after 18 frames */
        if (r->life < 97u) {
            int16_t dx = (px + 7) - (rx + 4);
            int16_t dy = (py + 8) - (ry + 4);
            if (dx > -10 && dx < 10 && dy > -12 && dy < 12) {
                r->life = 0u;
                g_pl.rings++;
                cp_sfx_ring();
            }
        }
    }

    /* ---- Update Badnik Plasma Orbs ---- */
    for (uint8_t i = 0; i < MAX_ORBS; i++) {
        Orb *o = &g_orbs[i];
        if (!o->life) continue;
        o->life--;
        o->x += o->vx;
        o->y += o->vy;
        if (o->vy < 36) o->vy += 2;
        int16_t ox = o->x >> 4, oy = o->y >> 4;
        if (oy > 112 || ox < g_cam_x - 16 || ox > g_cam_x + (int16_t)FB_W + 16) {
            o->life = 0u;
            continue;
        }
        int16_t dx = (px + 7) - (ox + 3);
        int16_t dy = (py + 8) - (oy + 3);
        if (dx > -8 && dx < 8 && dy > -10 && dy < 10) {
            o->life = 0u;
            damage_sonic();
        }
    }

    /* ---- Update Particles ---- */
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].life) continue;
        g_parts[i].x += g_parts[i].vx;
        g_parts[i].y += g_parts[i].vy;
        g_parts[i].vy += 5;
        g_parts[i].life--;
    }
}

/* ---- Build HUD & Multi-Layer COPROC_CMD_FB_DRAW Packet ---- */
static void put_u16_dec(char *dst, uint16_t v, uint8_t digits) {
    for (int8_t i = (int8_t)(digits - 1u); i >= 0; i--) {
        dst[i] = (char)('0' + (v % 10u));
        v /= 10u;
    }
}

#define DRAW_BUF_CAP 680u

static uint16_t build_draw_list(uint8_t *buf) {
    uint16_t p = 0;

    /* 0. Sky backdrop (y=8..51, color 0) + horizon shimmer band (y=52..95, color 3) */
    buf[p++] = FB_OP_RECT; buf[p++] = 0u;
    buf[p++] = 0u; buf[p++] = 0u;
    buf[p++] = 8u; buf[p++] = 0u;
    buf[p++] = FB_W; buf[p++] = 0u;
    buf[p++] = 44u; buf[p++] = 0u;

    buf[p++] = FB_OP_RECT; buf[p++] = 3u;
    buf[p++] = 0u; buf[p++] = 0u;
    buf[p++] = 52u; buf[p++] = 0u;
    buf[p++] = FB_W; buf[p++] = 0u;
    buf[p++] = (uint8_t)(FB_H - 52u); buf[p++] = 0u;

    #define EMIT_TM4(moff, mw, mh, sx, sy, dy, vh, flg) do { \
        buf[p++] = FB_OP_TILEMAP_4BPP; \
        buf[p++] = SLOT_MAPS; \
        buf[p++] = SLOT_TILES; \
        buf[p++] = (flg); \
        buf[p++] = (uint8_t)((moff) & 0xFFu); buf[p++] = (uint8_t)((moff) >> 8); \
        buf[p++] = 0u; buf[p++] = 0u; \
        buf[p++] = (uint8_t)((mw) & 0xFFu); buf[p++] = (uint8_t)((mw) >> 8); \
        buf[p++] = (uint8_t)((mh) & 0xFFu); buf[p++] = (uint8_t)((mh) >> 8); \
        int16_t _sx = (sx), _sy = (sy); \
        buf[p++] = (uint8_t)(_sx & 0xFFu); buf[p++] = (uint8_t)((uint16_t)_sx >> 8); \
        buf[p++] = (uint8_t)(_sy & 0xFFu); buf[p++] = (uint8_t)((uint16_t)_sy >> 8); \
        buf[p++] = (dy); \
        buf[p++] = (vh); \
    } while (0)

    #define EMIT_SPR(dx, dy, sw, sh, soff, sstride, flg) do { \
        if (p + 16u < DRAW_BUF_CAP - 96u) { \
            buf[p++] = FB_OP_SPRITE; \
            buf[p++] = SLOT_SPRITES; \
            buf[p++] = (uint8_t)(SPR_TRANSP_4BPP | (flg)); \
            buf[p++] = 0u; \
            int16_t _dx = (dx), _dy = (dy); \
            buf[p++] = (uint8_t)(_dx & 0xFFu); buf[p++] = (uint8_t)((uint16_t)_dx >> 8); \
            buf[p++] = (uint8_t)(_dy & 0xFFu); buf[p++] = (uint8_t)((uint16_t)_dy >> 8); \
            buf[p++] = (uint8_t)((sw) & 0xFFu); buf[p++] = 0u; \
            buf[p++] = (uint8_t)((sh) & 0xFFu); buf[p++] = 0u; \
            uint16_t _so = (soff); \
            buf[p++] = (uint8_t)(_so & 0xFFu); buf[p++] = (uint8_t)(_so >> 8); \
            buf[p++] = (uint8_t)((sstride) & 0xFFu); buf[p++] = 0u; \
        } \
    } while (0)

    /* LAYER 0: Drifting Clouds & Sun/Moon (1/8x + smooth continuous drift, modulo-256!) */
    {
        int16_t cloud_sx = (int16_t)(((g_cam_x >> 3) + (int16_t)(g_game_tick >> 3)) & 255);
        EMIT_TM4(MAP_OFF_CLOUDS, BG_MAP_W, CLOUDS_MAP_H, cloud_sx, 0, 8u, 36u,
                 TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);
    }

    /* LAYER 1: Distant Jagged Mountains & Waterfalls / City Skyline (1/4x) */
    EMIT_TM4(MAP_OFF_MTN, BG_MAP_W, MTN_MAP_H, (int16_t)((g_cam_x >> 2) & 255), 0, 22u, 56u,
             TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);

    /* LAYER 2: Sparkling Ocean Horizon & Distant Islands (1/2x) */
    EMIT_TM4(MAP_OFF_HILLS, BG_MAP_W, HILLS_MAP_H, (int16_t)((g_cam_x >> 1) & 255), 0, 38u, 58u,
             TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);

    /* Draw leaping Choppers BEFORE Layer 3 so water/lava naturally masks their launch! */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        if (g_enemies[i].active != BADNIK_CHOPPER) continue;
        int16_t sx = (g_enemies[i].x >> 4) - g_cam_x;
        if (sx <= -12 || sx >= (int16_t)FB_W) continue;
        uint16_t coff = ((g_game_tick >> 2) & 1u) ? SPR_OFF_CHOPPER1 : SPR_OFF_CHOPPER2;
        EMIT_SPR(sx, (g_enemies[i].y >> 4) - 8, 12u, 12u, coff, 6u, 0u);
    }

    /* LAYER 3: Interactive Playfield Tilemap (1.0x) */
    EMIT_TM4(MAP_OFF_FG, FG_MAP_W, FG_MAP_H, g_cam_x, 16, 8u, (uint8_t)(FB_H - 8u),
             TM4_TRANSPARENT | TM4_TILE0_SKIP);

    /* Spinning Signpost Edge Overlay during win phase 1! */
    if (g_pl.won && g_win_phase == 1u && (g_won_timer & 2u)) {
        int16_t sx = (int16_t)pgm_read_word(&g_level_sign_x[g_level]) - g_cam_x;
        if (sx > -8 && sx < (int16_t)FB_W) {
            EMIT_SPR(sx, 71, 8u, 10u, SPR_OFF_SIGN_EDGE, 4u, 0u);
        }
    }

    /* Draw Badniks (Motobug, Buzz Bomber, Crabmeat, Explosion Pop & Flicky!) */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        uint8_t et = g_enemies[i].active;
        if (et == BADNIK_NONE || et == BADNIK_CHOPPER) continue;
        int16_t sx = (g_enemies[i].x >> 4) - g_cam_x;
        if (sx <= -14 || sx >= (int16_t)FB_W) continue;
        int16_t sy = (g_enemies[i].y >> 4) - 8;
        uint8_t fl = (g_enemies[i].vx > 0) ? SPR_FLIP_X : 0u;
        if (et == BADNIK_MOTOBUG) {
            uint16_t moff = ((g_game_tick >> 2) & 1u) ? SPR_OFF_MOTOBUG2 : SPR_OFF_MOTOBUG1;
            EMIT_SPR(sx, sy, 14u, 12u, moff, 7u, fl);
        } else if (et == BADNIK_BUZZBOMBER) {
            uint16_t boff = (g_game_tick & 1u) ? SPR_OFF_BUZZ2 : SPR_OFF_BUZZ1;
            EMIT_SPR(sx, sy, 14u, 10u, boff, 7u, fl);
        } else if (et == BADNIK_CRABMEAT) {
            uint16_t croff = ((g_game_tick >> 3) & 1u) ? SPR_OFF_CRAB2 : SPR_OFF_CRAB1;
            EMIT_SPR(sx, sy, 14u, 12u, croff, 7u, 0u);
        } else if (et == BADNIK_POP) {
            EMIT_SPR(sx, sy, 12u, 12u, SPR_OFF_POP1, 6u, 0u);
        } else if (et == BADNIK_FLICKY) {
            EMIT_SPR(sx, sy, 12u, 12u, SPR_OFF_FLICKY, 6u, 0u);
        }
    }

    /* Draw Scattered Physical Bouncing Golden Rings! */
    for (uint8_t i = 0; i < MAX_SRINGS; i++) {
        if (!g_srings[i].life) continue;
        if (g_srings[i].life < 32u && (g_srings[i].life & 2u)) continue;
        int16_t sx = (g_srings[i].x >> 4) - g_cam_x;
        int16_t sy = (g_srings[i].y >> 4) - 8;
        if (sx <= -8 || sx >= (int16_t)FB_W || sy < 8 || sy >= (int16_t)FB_H) continue;
        uint16_t roff = ((g_game_tick >> 2) & 1u) ? SPR_OFF_RING2 : SPR_OFF_RING1;
        EMIT_SPR(sx, sy, 8u, 8u, roff, 4u, 0u);
    }

    /* Draw Badnik Plasma Orbs */
    for (uint8_t i = 0; i < MAX_ORBS; i++) {
        if (!g_orbs[i].life) continue;
        int16_t sx = (g_orbs[i].x >> 4) - g_cam_x;
        int16_t sy = (g_orbs[i].y >> 4) - 8;
        if (sx <= -6 || sx >= (int16_t)FB_W || sy < 8 || sy >= (int16_t)FB_H) continue;
        EMIT_SPR(sx, sy, 6u, 6u, SPR_OFF_ORB, 3u, 0u);
    }

    /* Draw Sonic! */
    if (!(g_pl.invuln & 2u)) {
        int16_t sx = (g_pl.x >> 4) - g_cam_x;
        int16_t sy = (g_pl.y >> 4) - 8;
        if (sy < 8) sy = 8;
        uint8_t fl = g_pl.facing_left ? SPR_FLIP_X : 0u;
        if (g_pl.spinning || g_pl.rolling || g_pl.spindash_rev > 0u) {
            uint16_t sp = ((g_game_tick >> 1) & 1u) ? SPR_OFF_SONIC_SPIN2 : SPR_OFF_SONIC_SPIN1;
            EMIT_SPR(sx + 1, sy + 4, 12u, 12u, sp, 6u, fl);
        } else {
            uint16_t poff = SPR_OFF_SONIC_IDLE;
            int16_t avx = (g_pl.vx < 0) ? -g_pl.vx : g_pl.vx;
            if (g_pl.hurt_timer) {
                poff = SPR_OFF_SONIC_HURT;
            } else if (g_pl.won && g_win_phase == 2u) {
                poff = SPR_OFF_SONIC_WIN;
            } else if (avx >= 44) {
                /* Iconic Sonic Figure-8 Super-Speed Sneaker Blur! */
                poff = ((g_pl.anim_tick >> 2) & 1u) ? SPR_OFF_SONIC_RUN2 : SPR_OFF_SONIC_RUN1;
            } else if (avx > 2) {
                uint8_t st = (g_pl.anim_tick >> 2) & 3u;
                if (st == 0u) poff = SPR_OFF_SONIC_WALK1;
                else if (st == 2u) poff = SPR_OFF_SONIC_WALK2;
                else poff = SPR_OFF_SONIC_IDLE;
            }
            EMIT_SPR(sx, sy, 14u, 16u, poff, 7u, fl);
        }
        /* Shimmering Blue Shield Aura! */
        if (g_pl.shield && ((g_game_tick & 1u) == 0u)) {
            EMIT_SPR(sx - 1, sy, 16u, 16u, SPR_OFF_SHIELD, 8u, 0u);
        }
    }

    /* Draw Sparkle / Dust / Fireworks Particles */
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].life) continue;
        if (p + 10u >= DRAW_BUF_CAP - 80u) break;
        int16_t sx = (g_parts[i].x >> 4) - g_cam_x;
        int16_t sy = (g_parts[i].y >> 4) - 8;
        if (sx < 0 || sx >= (int16_t)FB_W || sy < 8 || sy >= (int16_t)FB_H) continue;
        buf[p++] = FB_OP_RECT;
        buf[p++] = g_parts[i].col;
        buf[p++] = (uint8_t)(sx & 0xFFu); buf[p++] = 0u;
        buf[p++] = (uint8_t)(sy & 0xFFu); buf[p++] = 0u;
        buf[p++] = 3u; buf[p++] = 0u;
        buf[p++] = 3u; buf[p++] = 0u;
    }

    /* LAYER 4: 1.5x Foreground Parallax Overlay (whips past IN FRONT OF Sonic!) */
    {
        int16_t over_sx = (int16_t)((g_cam_x + (g_cam_x >> 1)) & 255);
        EMIT_TM4(MAP_OFF_OVER_TOP, BG_MAP_W, OVER_MAP_H, over_sx, 0, 8u, 8u,
                 TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);
        EMIT_TM4(MAP_OFF_OVER_BOT, BG_MAP_W, OVER_MAP_H, over_sx, 0, 88u, 8u,
                 TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);
    }

    /* Top HUD strip (only re-emitted when HUD text changes!) */
    if (g_hud_dirty) {
        g_hud_dirty = 0u;
        buf[p++] = FB_OP_RECT; buf[p++] = 1u;
        buf[p++] = 0u; buf[p++] = 0u;
        buf[p++] = 0u; buf[p++] = 0u;
        buf[p++] = FB_W; buf[p++] = 0u;
        buf[p++] = 8u; buf[p++] = 0u;

        buf[p++] = FB_OP_TEXT_GRID;
        buf[p++] = SLOT_HUD_TEXT;
        buf[p++] = 0u; buf[p++] = 0u;
        buf[p++] = SLOT_FONT;
        buf[p++] = 25u;
        buf[p++] = 1u;
        buf[p++] = 5u;
        buf[p++] = 6u;
        buf[p++] = 4u;
        buf[p++] = 6u;
        buf[p++] = 32u;
        buf[p++] = 6u;
        buf[p++] = 14u; /* Classic Sonic Golden-Yellow HUD text! */
        buf[p++] = 1u;
        buf[p++] = 0u;
        buf[p++] = 2u; buf[p++] = 0u;
        buf[p++] = 1u; buf[p++] = 0u;
    }

    return p;
}

static void refresh_hud_string(void) {
    static char prev_hud[36];
    static uint8_t hud_inited = 0;
    static const char k_znames[4][4] PROGMEM = { "GHZ", "MRZ", "SLZ", "SBZ" };
    char hud[36];
    memset(hud, ' ', sizeof(hud));

    if (g_pl.won) {
        if (g_level + 1u < NUM_LEVELS) {
            memcpy(hud + 0, "ACT 1 CLEAR! BONUS +0000 ", 25);
            hud[4] = (char)('1' + g_level);
            put_u16_dec(hud + 20, g_win_bonus, 4);
        } else {
            memcpy(hud + 0, "ALL ZONES CLEAR! SONIC!  ", 25);
        }
    } else {
        /* "GHZ R:000 S:0000 L3 F30  " -> 25 crisp chars */
        hud[0] = (char)pgm_read_byte(&k_znames[g_level][0]);
        hud[1] = (char)pgm_read_byte(&k_znames[g_level][1]);
        hud[2] = (char)pgm_read_byte(&k_znames[g_level][2]);
        memcpy(hud + 4, "R:", 2);
        put_u16_dec(hud + 6, (g_pl.rings > 999u) ? 999u : g_pl.rings, 3);
        memcpy(hud + 10, "S:", 2);
        put_u16_dec(hud + 12, g_pl.score, 4);
        hud[17] = 'L';
        hud[18] = (char)('0' + g_pl.lives);
        hud[20] = 'F';
        put_u16_dec(hud + 21, g_fps_disp, 2);
        if (g_pl.invinc_timer) hud[24] = '*';
        else if (g_pl.speed_timer) hud[24] = '>';
        else if (g_pl.shield) hud[24] = 'O';
    }

    if (!hud_inited || memcmp(hud, prev_hud, 36) != 0) {
        memcpy(prev_hud, hud, 36);
        hud_inited = 1;
        g_hud_dirty = 1u;
        cp_update_hud_text(hud);
    }
}

static void hardware_init(void) {
    DDRC  = 0xFF;
    PORTC = 0x00;

    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128;

    cp_set_palette_P(&g_palettes_rgb332[0]);
    spiram_hw_init();
    pad_init();

    g_video_enable = 1u;
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_LINE - 1u;
    TCNT1  = 0;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

int main(void) {
    hardware_init();
    if (pgm_read_byte(&k_uzesonic_rom_id[0]) != 'U') {
        for (;;) { }
    }

    if (!cp_init_and_upload()) {
        uint8_t err_pal[16];
        memcpy_P(err_pal, &g_palettes_rgb332[0], 16);
        err_pal[0] = 0x07u;
        cp_set_palette(err_pal);
        for (;;) { }
    }

    load_level(0u, 1u, 0u);
    g_fps_start_ntsc = g_frame_counter;

    uint8_t draw_buf[DRAW_BUF_CAP];
    uint8_t hud_div = 0;

    uint8_t next_vb = (uint8_t)(g_vb_start_cnt + 1u);
    while ((int8_t)(g_vb_start_cnt - next_vb) < 0) {
        if (cp_in_safe_vblank()) cp_service_audio();
    }
    next_vb = (uint8_t)(g_vb_start_cnt + 2u);

    for (;;) {
        pad_poll();
        update_game();

        if ((hud_div++ & 3u) == 0u) {
            refresh_hud_string();
        }

        uint16_t dlen = build_draw_list(draw_buf);
        (void)cp_draw_and_stream_frame(draw_buf, dlen);

        while ((int8_t)(g_vb_start_cnt - next_vb) < 0 || !cp_in_safe_vblank()) {
            if (cp_in_safe_vblank()) {
                cp_service_audio();
            }
        }
        g_fb_front_idx ^= 1u;
        if (cp_in_safe_vblank()) cp_service_audio();

        if ((int8_t)(g_vb_start_cnt - next_vb) >= 2) {
            next_vb = (uint8_t)(g_vb_start_cnt + 2u);
        } else {
            next_vb = (uint8_t)(next_vb + 2u);
        }

        g_fps_frames++;
        uint16_t elapsed_ntsc = (uint16_t)(g_frame_counter - g_fps_start_ntsc);
        if (elapsed_ntsc >= 60u) {
            g_fps_disp = (uint8_t)(((uint32_t)g_fps_frames * 60UL + (elapsed_ntsc >> 1)) / elapsed_ntsc);
            g_fps_frames = 0;
            g_fps_start_ntsc = g_frame_counter;
        }
    }
}
