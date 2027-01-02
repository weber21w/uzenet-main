/*
 * main.c - UzeMario16 ("Super Uze Bros")
 *
 * 16-color bordered-sides (144x112 scanline-doubled to 144x224 NTSC) Mario-style
 * multi-layer parallax platformer heavily powered by the UzeNet ESP8266 coprocessor,
 * 128 KiB SPI RAM double buffering, and ESP8266-mixed UZMOD ProTracker chiptune +
 * simultaneous SFX streamed via ADPCM4_FAST16.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "coproc_client.h"
#include "assets_data.h"

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32)
 * so the official UzeNet ROM catalog and Try UzeNet web emulator identify it. */
static const uint8_t k_uzemario_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','Z','M','A','R','I','O','1',
    0x06u, 0x00u, 0x00u, 0x00u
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

/* ---- Coprocessor FB_DRAW ops (matching uzenet_coproc.h) ---- */
#define FB_OP_CLEAR        0x01u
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

static inline void delay_loops16(uint16_t loops) {
    __asm__ __volatile__ ("1: sbiw %0, 1\n\t brne 1b\n\t" : "+w" (loops));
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
            /* Equalizing pulses (68 cyc low, 842 cyc high, 68 cyc low) + UART catch */
            vsync_wait_tcnt1_uart(125u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(967u);
            SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(1035u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
        } else {
            /* Vertical serration pulses (exact symmetric 743 cyc low, 136 cyc high, 743 cyc low;
             * finishes at TCNT1=1679 with 141 cycles margin before OCR1A=1819 -> zero wrap!) */
            vsync_wait_tcnt1_uart(840u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(976u);
            SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
            vsync_wait_tcnt1_uart(1740u);
            SYNC_PORT |= (1 << SYNC_PIN_BIT);
        }
        /* Keep 15.7 kHz audio flowing even on VSYNC lines! */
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

/* ---- Game State & Physics (Q8.4 fixed-point: 16 subpixels = 1 px) ---- */
#define MAX_ENEMIES   LEVEL_ENEMIES
#define MAX_PARTICLES 8u

#define ENEMY_NONE       0u
#define ENEMY_GOOMBA     1u
#define ENEMY_KOOPA      2u
#define ENEMY_SHELL_IDLE 3u
#define ENEMY_SHELL_SPIN 4u
#define ENEMY_PIRANHA    5u
#define ENEMY_PARATROOPA 6u
#define ENEMY_SQUISHED   7u

typedef struct {
    int16_t x, y;      /* Q4 subpixels */
    int16_t vx, vy;
    uint8_t active;    /* ENEMY_* state/type */
    uint8_t base_y;    /* Piranha anchor Y (px) or Koopa/Para state */
    uint8_t timer;
} Enemy;

typedef struct {
    int16_t x, y;
    int8_t  vx, vy;
    uint8_t life;
    uint8_t col;
} Particle;

typedef struct {
    int16_t x, y;      /* Q4 subpixels */
    int16_t vx, vy;
    uint8_t on_ground;
    uint8_t coyote;
    uint8_t facing_left;
    uint8_t anim_tick;
    uint8_t invuln;
    uint8_t powered;
    uint8_t won;
    uint8_t lives;
    uint8_t coins;
    uint16_t score;
} Player;

typedef struct {
    int16_t x, y;
    int16_t vx, vy;
    uint8_t active;    /* 0=off, 1=mushroom, 2=pop-coin */
    uint8_t timer;
} Item;

/* Compact mutable override table for modified FG tiles (coins collected, ?-blocks hit, bricks smashed!) */
#define MAX_TILE_MODS 48u
typedef struct {
    uint8_t tx, ty, tid;
} TileMod;

static Player   g_pl;
static Enemy    g_enemies[MAX_ENEMIES];
static Particle g_parts[MAX_PARTICLES];
static Item     g_item;
static TileMod  g_mods[MAX_TILE_MODS];
static uint8_t  g_mod_cnt = 0;
static int16_t  g_cam_x = 0;
static uint16_t g_game_tick = 0;
static uint8_t  g_level = 0;       /* 0..3 -> W1-1..W1-4 */
static uint8_t  g_win_phase = 0;   /* 0=play, 1=flag slide, 2=castle walk, 3=fireworks */
static uint8_t  g_flag_y = 32;     /* animated victory pennant Y (px) */
static uint16_t g_win_bonus = 0;
static uint8_t  g_won_timer = 0;
static uint8_t  g_fps_disp = 30;
static uint16_t g_fps_start_ntsc = 0;
static uint8_t  g_fps_frames = 0;
static uint8_t  g_demo_auto = 1; /* Auto-demo showcase until player presses any button! */
static uint8_t  g_hud_dirty = 1; /* Redraw top 8px HUD strip only when HUD text changes! */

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

static uint8_t tile_is_solid(uint8_t tid) {
    if (tid == 29u || tid == 30u || tid == 31u || tid == 32u || tid == 33u) return 1u;
    if (tid >= 34u && tid <= 38u) return 1u;
    if (tid == 43u || tid == 44u) return 1u; /* Fortress stone towers & ceiling battlements */
    if (tid >= 48u && tid <= 51u) return 1u;
    return 0u;
}

static void spawn_particles(int16_t wx, int16_t wy, uint8_t col) {
    static const int8_t vx_tab[4] = { -16, 16, -10, 10 };
    static const int8_t vy_tab[4] = { -42, -42, -28, -28 };
    for (uint8_t k = 0; k < 4u; k++) {
        for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
            if (!g_parts[i].life) {
                g_parts[i].x = (int16_t)(wx << 4);
                g_parts[i].y = (int16_t)(wy << 4);
                g_parts[i].vx = vx_tab[k];
                g_parts[i].vy = vy_tab[k];
                g_parts[i].life = 22u;
                g_parts[i].col = col;
                break;
            }
        }
    }
}

static void load_level(uint8_t lv, uint8_t full_reset) {
    if (lv >= NUM_LEVELS) lv = 0u;
    g_level = lv;
    g_mod_cnt = 0;

    /* Swap world palette + upload level FG & 1.5x foreground overlay + start world theme */
    cp_set_palette_P(&g_palettes_rgb332[(uint16_t)g_level * 16u]);
    cp_load_level(level_fg_ptr(g_level), level_over_ptr(g_level));
    cp_music_select(pgm_read_byte(&g_level_song[g_level]), 1u);

    g_pl.x = 20 << 4;
    g_pl.y = 76 << 4;
    g_pl.vx = 0;
    g_pl.vy = 0;
    g_pl.on_ground = 0;
    g_pl.coyote = 0;
    g_pl.facing_left = 0;
    g_pl.anim_tick = 0;
    g_pl.invuln = 0;
    g_pl.won = 0;
    g_win_phase = 0;
    g_flag_y = 32;
    g_win_bonus = 0;
    g_won_timer = 0;
    if (full_reset) {
        g_pl.powered = 0;
        g_pl.lives = 3;
        g_pl.coins = 0;
        g_pl.score = 0;
    }
    g_cam_x = 0;
    g_item.active = 0;
    g_hud_dirty = 1u;
    memset(g_parts, 0, sizeof(g_parts));

    /* Spawn multi-type enemy squad (Goomba, Koopa, Piranha Plant, Paratroopa!) */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        uint16_t ex = pgm_read_word(&g_level_enemy_x[g_level][i]);
        uint8_t  ey = pgm_read_byte(&g_level_enemy_y[g_level][i]);
        uint8_t  et = pgm_read_byte(&g_level_enemy_type[g_level][i]);
        g_enemies[i].x = (int16_t)(ex << 4);
        g_enemies[i].base_y = ey;
        g_enemies[i].active = et;
        if (et == ENEMY_PIRANHA) {
            /* Start hidden inside the warp pipe; timer holds phase (0..127) */
            g_enemies[i].y = (int16_t)((uint16_t)(ey + 16u) << 4);
            g_enemies[i].vx = 0;
            g_enemies[i].vy = 0;
            g_enemies[i].timer = (uint8_t)(i * 19u);
        } else if (et == ENEMY_PARATROOPA) {
            g_enemies[i].y = (int16_t)((uint16_t)ey << 4);
            g_enemies[i].vx = -10;
            g_enemies[i].vy = -24;
            g_enemies[i].timer = 0u;
        } else {
            g_enemies[i].y = (int16_t)((uint16_t)ey << 4);
            g_enemies[i].vx = (et == ENEMY_KOOPA) ? -10 : -9;
            g_enemies[i].vy = 0;
            g_enemies[i].timer = 0u;
        }
    }
}

static void reset_level(uint8_t full_reset) {
    load_level(full_reset ? 0u : g_level, full_reset);
}

static void headbutt_tile(uint8_t tx, uint8_t ty) {
    uint8_t tid = fg_get_tile(tx, ty);
    if (tid == 32u) {
        fg_set_tile(tx, ty, 33u); /* Turn ?-block into used block */
        uint8_t mtx = pgm_read_byte(&g_level_mush_tx[g_level]);
        uint8_t mty = pgm_read_byte(&g_level_mush_ty[g_level]);
        if (tx == mtx && ty == mty) {
            /* Spawn Super Mushroom! */
            g_item.active = 1u;
            g_item.x = (int16_t)((tx * 8u) << 4);
            g_item.y = (int16_t)(((ty - 1u) * 8u - 2u) << 4);
            g_item.vx = 11;
            g_item.vy = -12;
            g_item.timer = 0;
            cp_sfx_powerup();
        } else {
            /* Pop coin! */
            g_item.active = 2u;
            g_item.x = (int16_t)((tx * 8u) << 4);
            g_item.y = (int16_t)(((ty - 1u) * 8u) << 4);
            g_item.vx = 0;
            g_item.vy = -38;
            g_item.timer = 18u;
            g_pl.coins++;
            g_pl.score += 100u;
            cp_sfx_coin();
        }
    } else if (tid == 31u) {
        /* Break brick! */
        fg_set_tile(tx, ty, 0u);
        g_pl.score += 50u;
        spawn_particles((int16_t)(tx * 8u + 4u), (int16_t)(ty * 8u + 4u), 10u);
        cp_sfx_brick();
    }
}

static void check_coin_pickup(int16_t px, int16_t py) {
    int16_t tx0 = (px + 2) >> 3, tx1 = (px + 9) >> 3;
    int16_t ty0 = (py + 2) >> 3, ty1 = (py + 14) >> 3;
    for (int16_t ty = ty0; ty <= ty1; ty++) {
        for (int16_t tx = tx0; tx <= tx1; tx++) {
            if (fg_get_tile(tx, ty) == 39u) {
                fg_set_tile((uint8_t)tx, (uint8_t)ty, 0u);
                g_pl.coins++;
                g_pl.score += 50u;
                cp_sfx_coin();
            }
        }
    }
}

static void update_game(void) {
    g_game_tick++;

    /* Exit auto-demo the instant any button is pressed */
    if (g_pad_held != 0u) g_demo_auto = 0u;

    uint16_t held = g_pad_held;
    uint16_t pressed = g_pad_pressed;

    /* Built-in attract/demo AI when idle so booting immediately showcases full parallax + jumps! */
    if (g_demo_auto && !g_pl.won) {
        held = BTN_RIGHT;
        int16_t px = g_pl.x >> 4;
        int16_t py = g_pl.y >> 4;
        uint8_t ahead_low  = fg_get_tile((px + 14) >> 3, (py + 12) >> 3);
        uint8_t ahead_gap  = fg_get_tile((px + 14) >> 3, (py + 18) >> 3);
        uint8_t above_q    = fg_get_tile((px + 5) >> 3, (py - 12) >> 3);
        if (g_pl.on_ground && (tile_is_solid(ahead_low) || !tile_is_solid(ahead_gap) || above_q == 32u)) {
            pressed |= BTN_B;
            held |= BTN_B;
        }
        if (g_pl.vy < 0) held |= BTN_B;
        /* Jump over nearby active enemies */
        for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
            uint8_t ea = g_enemies[i].active;
            if (ea != ENEMY_NONE && ea != ENEMY_SQUISHED) {
                int16_t dx = (g_enemies[i].x >> 4) - px;
                if (dx > 8 && dx < 28 && g_pl.on_ground) {
                    pressed |= BTN_B;
                    held |= BTN_B;
                }
            }
        }
    }

    if (g_pl.won) {
        /* 3-Phase Classic Mario Flagpole & Castle Win Sequence! */
        int16_t max_cam = (int16_t)(FG_MAP_W * 8u - FB_W);
        int16_t target_cam = max_cam;
        g_cam_x += (target_cam - g_cam_x) >> 3;
        if (g_cam_x > max_cam) g_cam_x = max_cam;

        /* Keep celebratory firework particles alive during win sequence! */
        for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
            if (!g_parts[i].life) continue;
            g_parts[i].x += g_parts[i].vx;
            g_parts[i].y += g_parts[i].vy;
            g_parts[i].vy += 4;
            g_parts[i].life--;
        }

        if (g_win_phase == 1u) {
            /* Phase 1: Slide Mario & red pennant flag smoothly down the flagpole! */
            int16_t py = g_pl.y >> 4;
            if (py < 80) {
                g_pl.y += 24;
                if ((g_pl.y >> 4) > 80) g_pl.y = 80 << 4;
            }
            if (g_flag_y < 80u) {
                g_flag_y += 2u;
                if (g_flag_y > 80u) g_flag_y = 80u;
            }
            if ((g_pl.y >> 4) >= 80 && g_flag_y >= 80u) {
                g_win_phase = 2u;
                g_pl.x = (int16_t)((109 * 8 + 4) << 4);
                g_pl.vx = 14;
                g_pl.vy = -24;
                g_pl.on_ground = 0;
                cp_sfx_coin();
            }
        } else if (g_win_phase == 2u) {
            /* Phase 2: Hop off flagpole and run triumphantly into the Castle doorway! */
            g_pl.vy += 3;
            if (g_pl.vy > 48) g_pl.vy = 48;
            g_pl.x += g_pl.vx;
            g_pl.y += g_pl.vy;
            if ((g_pl.y >> 4) >= 80) {
                g_pl.y = 80 << 4;
                g_pl.vy = 0;
                g_pl.on_ground = 1u;
                g_pl.anim_tick++;
            }
            if ((g_pl.x >> 4) >= 932) {
                g_win_phase = 3u;
                g_pl.vx = 0;
                g_won_timer = (g_level + 1u < NUM_LEVELS) ? 96u : 135u;
            }
        } else {
            /* Phase 3: Inside Castle -> 3 celebratory fireworks bursts + advance stage! */
            if (g_won_timer == 84u) {
                spawn_particles(918, 34, 14u);
                cp_sfx_coin();
            } else if (g_won_timer == 60u) {
                spawn_particles(944, 26, 12u);
                cp_sfx_brick();
            } else if (g_won_timer == 36u) {
                spawn_particles(964, 36, 2u);
                cp_sfx_powerup();
            }
            if (g_won_timer > 0u) g_won_timer--;
            uint8_t advance = (uint8_t)((pressed & (BTN_START | BTN_B)) != 0u);
            if (g_level + 1u < NUM_LEVELS) {
                if (g_won_timer == 0u || advance) {
                    load_level((uint8_t)(g_level + 1u), 0u);
                }
            } else {
                if ((pressed & BTN_START) || (g_demo_auto && g_won_timer == 0u)) {
                    load_level(0u, 1u);
                }
            }
        }
        return;
    }

    if (pressed & BTN_START) {
        load_level(0u, 1u);
        return;
    }
    /* SELECT warps straight to the next world (W1-1 -> W1-2 -> W1-3 -> W1-4)! */
    if (pressed & BTN_SELECT) {
        cp_sfx_powerup();
        load_level((uint8_t)((g_level + 1u) % NUM_LEVELS), 0u);
        return;
    }

    if (g_pl.invuln) g_pl.invuln--;

    /* Horizontal movement with Mario-style momentum & acceleration (tuned for 30-45 FPS!) */
    int16_t max_vx = (held & BTN_Y) ? 24 : 16;
    if (held & BTN_RIGHT) {
        g_pl.vx += 3;
        if (g_pl.vx > max_vx) g_pl.vx = max_vx;
        g_pl.facing_left = 0;
    } else if (held & BTN_LEFT) {
        g_pl.vx -= 3;
        if (g_pl.vx < -max_vx) g_pl.vx = -max_vx;
        g_pl.facing_left = 1;
    } else {
        if (g_pl.vx > 2) g_pl.vx -= 2;
        else if (g_pl.vx < -2) g_pl.vx += 2;
        else g_pl.vx = 0;
    }

    /* Coyote time + variable jump height (BTN_B / BTN_A only -- BTN_UP does NOT jump!) */
    if (g_pl.on_ground) g_pl.coyote = 6u;
    else if (g_pl.coyote) g_pl.coyote--;

    if ((pressed & (BTN_B | BTN_A)) && g_pl.coyote > 0u) {
        g_pl.vy = -56;
        g_pl.on_ground = 0;
        g_pl.coyote = 0;
        cp_sfx_jump();
    }
    /* Shorter hop if jump button released early */
    if (!(held & (BTN_B | BTN_A)) && g_pl.vy < -24) {
        g_pl.vy = -24;
    }

    /* Gravity */
    g_pl.vy += 3;
    if (g_pl.vy > 60) g_pl.vy = 60;

    /* Horizontal collision (player hitbox: [x+2..x+9], [y+2..y+15]) */
    g_pl.x += g_pl.vx;
    if (g_pl.x < 0) { g_pl.x = 0; g_pl.vx = 0; }
    int16_t max_wx = (int16_t)((FG_MAP_W * 8u - 12u) << 4);
    if (g_pl.x > max_wx) { g_pl.x = max_wx; g_pl.vx = 0; }

    int16_t px = g_pl.x >> 4;
    int16_t py = g_pl.y >> 4;
    if (g_pl.vx > 0) {
        int16_t tx = (px + 10) >> 3;
        if (tile_is_solid(fg_get_tile(tx, (py + 2) >> 3)) ||
            tile_is_solid(fg_get_tile(tx, (py + 9) >> 3)) ||
            tile_is_solid(fg_get_tile(tx, (py + 14) >> 3))) {
            g_pl.x = (int16_t)(((tx << 3) - 10) << 4);
            g_pl.vx = 0;
        }
    } else if (g_pl.vx < 0) {
        int16_t tx = (px + 1) >> 3;
        if (tile_is_solid(fg_get_tile(tx, (py + 2) >> 3)) ||
            tile_is_solid(fg_get_tile(tx, (py + 9) >> 3)) ||
            tile_is_solid(fg_get_tile(tx, (py + 14) >> 3))) {
            g_pl.x = (int16_t)((((tx + 1) << 3) - 1) << 4);
            g_pl.vx = 0;
        }
    }

    /* Vertical collision + headbutt ?-blocks/bricks */
    g_pl.y += g_pl.vy;
    px = g_pl.x >> 4;
    py = g_pl.y >> 4;
    g_pl.on_ground = 0;

    if (g_pl.vy >= 0) {
        int16_t ty = (py + 16) >> 3;
        if (tile_is_solid(fg_get_tile((px + 2) >> 3, ty)) ||
            tile_is_solid(fg_get_tile((px + 9) >> 3, ty))) {
            g_pl.y = (int16_t)(((ty << 3) - 16) << 4);
            g_pl.vy = 0;
            g_pl.on_ground = 1;
        }
    } else {
        int16_t ty = (py + 1) >> 3;
        uint8_t t_l = fg_get_tile((px + 2) >> 3, ty);
        uint8_t t_r = fg_get_tile((px + 9) >> 3, ty);
        if (tile_is_solid(t_l) || tile_is_solid(t_r)) {
            int16_t mid_tx = (px + 6) >> 3;
            if (tile_is_solid(fg_get_tile(mid_tx, ty))) headbutt_tile((uint8_t)mid_tx, (uint8_t)ty);
            else if (tile_is_solid(t_l)) headbutt_tile((uint8_t)((px + 2) >> 3), (uint8_t)ty);
            else headbutt_tile((uint8_t)((px + 9) >> 3), (uint8_t)ty);
            g_pl.y = (int16_t)((((ty + 1) << 3) - 1) << 4);
            g_pl.vy = 6;
        }
    }

    px = g_pl.x >> 4;
    py = g_pl.y >> 4;
    check_coin_pickup(px, py);

    /* Pit fall check */
    if (py > 106) {
        cp_sfx_hurt();
        if (g_pl.lives > 1) g_pl.lives--;
        else g_pl.lives = 3;
        reset_level(0u);
        return;
    }

    /* Flagpole victory trigger -> kick off 3-phase Flagpole + Castle Win Sequence! */
    if (px >= (int16_t)pgm_read_word(&g_level_flag_x[g_level])) {
        g_pl.won = 1u;
        g_win_phase = 1u;
        g_flag_y = 32u;
        g_win_bonus = (py < 44) ? 1000u : ((py < 60) ? 500u : 200u);
        g_pl.score += g_win_bonus;
        g_pl.x = (int16_t)((109 * 8 - 6) << 4);
        g_pl.vx = 0;
        g_pl.vy = 0;
        g_pl.facing_left = 0;
        /* Remove static flag tile so animated pennant sprite slides smoothly down pole! */
        fg_set_tile(108u, 4u, 0u);
        spawn_particles((int16_t)(109 * 8), py, 14u);
        cp_music_select(1u, 0u); /* Play Stage Clear fanfare! */
        return;
    }

    if (g_pl.vx != 0 && g_pl.on_ground) g_pl.anim_tick++;
    else g_pl.anim_tick = 0;

    /* Update camera (smooth forward lookahead!) */
    int16_t target_cam = px - 52;
    if (target_cam < 0) target_cam = 0;
    int16_t max_cam = (int16_t)(FG_MAP_W * 8u - FB_W);
    if (target_cam > max_cam) target_cam = max_cam;
    g_cam_x += (target_cam - g_cam_x) >> 2;
    if (g_cam_x < 0) g_cam_x = 0;
    if (g_cam_x > max_cam) g_cam_x = max_cam;

    /* Update Multi-Type Enemy Squad (Goomba, Koopa, Shell, Piranha Plant, Paratroopa!) */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_enemies[i];
        uint8_t et = e->active;
        if (et == ENEMY_NONE) continue;
        if (et == ENEMY_SQUISHED) {
            if (e->timer > 0u) e->timer--;
            else e->active = ENEMY_NONE;
            continue;
        }
        int16_t ex = e->x >> 4;
        int16_t ey = e->y >> 4;
        /* Only tick enemies near camera (spinning shells keep rolling slightly further!) */
        if (ex < g_cam_x - 36 || ex > g_cam_x + (int16_t)FB_W + 48) {
            if (et == ENEMY_SHELL_SPIN) e->active = ENEMY_NONE;
            continue;
        }

        if (et == ENEMY_PIRANHA) {
            /* Smooth pipe emergence: 0..35 hidden, 36..51 rising, 52..95 chomping, 96..111 retreating */
            uint8_t ph = e->timer;
            if (ph < 36u) {
                /* Politely stay inside pipe when Mario is standing right beside/on it! */
                int16_t mdx = px - ex;
                if (mdx < -18 || mdx > 18) ph++;
            } else if (ph < 52u) {
                e->y -= 16; /* rise 1px/frame */
                ph++;
            } else if (ph < 96u) {
                ph++;
            } else if (ph < 112u) {
                e->y += 16; /* retreat 1px/frame */
                ph++;
            } else {
                ph = 0u;
                e->y = (int16_t)((uint16_t)(e->base_y + 16u) << 4);
            }
            e->timer = ph;
            ey = e->y >> 4;
        } else if (et == ENEMY_PARATROOPA) {
            /* Hopping winged red Paratroopa! */
            e->vy += 2;
            if (e->vy > 44) e->vy = 44;
            e->x += e->vx;
            e->y += e->vy;
            ex = e->x >> 4;
            ey = e->y >> 4;
            /* Bounce off solid horizontal walls or edge of level */
            int16_t ptx = (e->vx > 0) ? ((ex + 11) >> 3) : (ex >> 3);
            if (ex < 8 || tile_is_solid(fg_get_tile(ptx, (ey + 8) >> 3))) {
                e->vx = -e->vx;
            }
            /* Hop high again on landing on solid tile (or bounce off base_y ceiling) */
            int16_t fty = (ey + 16) >> 3;
            if (e->vy >= 0 && (tile_is_solid(fg_get_tile((ex + 3) >> 3, fty)) ||
                               tile_is_solid(fg_get_tile((ex + 8) >> 3, fty)))) {
                e->y = (int16_t)(((fty << 3) - 16) << 4);
                e->vy = -42;
            } else if (ey > (int16_t)e->base_y + 18) {
                /* Over open sky/lava: rhythmic wing bounce! */
                e->vy = -38;
            }
            ey = e->y >> 4;
        } else if (et == ENEMY_SHELL_IDLE) {
            if (e->timer > 0u) e->timer--;
        } else if (et == ENEMY_SHELL_SPIN) {
            if (e->timer > 0u) e->timer--;
            e->x += e->vx;
            e->vy += 4;
            if (e->vy > 52) e->vy = 52;
            e->y += e->vy;
            ex = e->x >> 4;
            ey = e->y >> 4;
            if (ey > 106) { e->active = ENEMY_NONE; continue; }
            int16_t fty = (ey + 12) >> 3;
            if (e->vy >= 0 && tile_is_solid(fg_get_tile((ex + 6) >> 3, fty))) {
                e->y = (int16_t)(((fty << 3) - 12) << 4);
                e->vy = 0;
                ey = e->y >> 4;
            }
            int16_t ptx = (e->vx > 0) ? ((ex + 11) >> 3) : (ex >> 3);
            if (ex <= 0 || tile_is_solid(fg_get_tile(ptx, (ey + 6) >> 3))) {
                e->vx = -e->vx;
                cp_sfx_brick();
            }
            /* Spinning Koopa shell bowls over every other enemy in its path! */
            for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
                if (j == i) continue;
                uint8_t ot = g_enemies[j].active;
                if (ot == ENEMY_NONE || ot == ENEMY_SQUISHED) continue;
                int16_t ox = g_enemies[j].x >> 4;
                int16_t oy = g_enemies[j].y >> 4;
                if (ex - ox > -11 && ex - ox < 11 && ey - oy > -14 && ey - oy < 14) {
                    g_enemies[j].active = ENEMY_NONE;
                    g_pl.score += 200u;
                    spawn_particles((int16_t)(ox + 6), (int16_t)(oy + 6), 14u);
                    cp_sfx_stomp();
                }
            }
        } else {
            /* Walking Goomba (12x12) or Koopa Troopa (12x16) */
            uint8_t eh = (et == ENEMY_KOOPA) ? 16u : 12u;
            e->x += e->vx;
            ex = e->x >> 4;
            int16_t probe_tx = (e->vx > 0) ? ((ex + 11) >> 3) : (ex >> 3);
            if (ex <= 0 ||
                tile_is_solid(fg_get_tile(probe_tx, (ey + 4) >> 3)) ||
                !tile_is_solid(fg_get_tile(probe_tx, (ey + (int16_t)eh + 1) >> 3))) {
                e->vx = -e->vx;
            }
        }

        /* Player vs Enemy collision */
        if (et == ENEMY_PIRANHA && e->timer < 38u) continue; /* safely hidden in pipe */
        int16_t dx = px - ex;
        int16_t dy = py - ey;
        uint8_t tall = (et == ENEMY_KOOPA || et == ENEMY_PARATROOPA) ? 1u : 0u;
        if (dx > -10 && dx < 10 && dy > -14 && dy < (tall ? 14 : 10)) {
            if (et == ENEMY_SHELL_IDLE) {
                /* Kick stationary Koopa shell! */
                if (e->timer == 0u) {
                    e->active = ENEMY_SHELL_SPIN;
                    e->vx = (px < ex) ? 40 : -40;
                    e->vy = 0;
                    e->timer = 10u; /* brief grace so kicking never hurts Mario! */
                    cp_sfx_stomp();
                    if (g_pl.vy > 0 && py < ey) g_pl.vy = -34;
                }
            } else if (et != ENEMY_PIRANHA && g_pl.vy > 0 && py < ey + 4) {
                /* STOMP! */
                g_pl.vy = -48;
                g_pl.score += 200u;
                cp_sfx_stomp();
                if (et == ENEMY_GOOMBA) {
                    e->active = ENEMY_SQUISHED;
                    e->timer = 20u;
                    spawn_particles((int16_t)(ex + 6), (int16_t)(ey + 6), 14u);
                } else if (et == ENEMY_PARATROOPA) {
                    /* Knock off wings -> becomes walking Koopa! */
                    e->active = ENEMY_KOOPA;
                    e->vy = 0;
                    spawn_particles((int16_t)(ex + 6), (int16_t)(ey + 4), 2u);
                } else if (et == ENEMY_KOOPA) {
                    /* Retract into kickable Koopa Shell! */
                    e->active = ENEMY_SHELL_IDLE;
                    e->vx = 0;
                    e->y = (int16_t)((ey + 4) << 4);
                    e->timer = 10u;
                    spawn_particles((int16_t)(ex + 6), (int16_t)(ey + 8), 8u);
                } else if (et == ENEMY_SHELL_SPIN) {
                    /* Stop spinning shell! */
                    e->active = ENEMY_SHELL_IDLE;
                    e->vx = 0;
                    e->timer = 10u;
                }
            } else if (!g_pl.invuln && !(et == ENEMY_SHELL_SPIN && e->timer > 0u)) {
                if (g_pl.powered) {
                    g_pl.powered = 0;
                    g_pl.invuln = 45u;
                    cp_sfx_hurt();
                } else {
                    cp_sfx_hurt();
                    g_pl.invuln = 45u;
                    g_pl.vy = -38;
                    if (g_pl.lives > 1) g_pl.lives--;
                    else reset_level(1u);
                }
            }
        }
    }

    /* Update spawned Item (Super Mushroom or Pop Coin) */
    if (g_item.active == 1u) {
        g_item.vy += 4;
        if (g_item.vy > 48) g_item.vy = 48;
        g_item.x += g_item.vx;
        g_item.y += g_item.vy;
        int16_t ix = g_item.x >> 4, iy = g_item.y >> 4;
        int16_t ty = (iy + 10) >> 3;
        if (tile_is_solid(fg_get_tile((ix + 5) >> 3, ty))) {
            g_item.y = (int16_t)(((ty << 3) - 10) << 4);
            g_item.vy = 0;
        }
        int16_t dx = px - ix, dy = py - iy;
        if (dx > -10 && dx < 10 && dy > -14 && dy < 10) {
            g_item.active = 0u;
            g_pl.powered = 1u;
            g_pl.score += 500u;
            cp_sfx_powerup();
        }
    } else if (g_item.active == 2u) {
        g_item.y += g_item.vy;
        g_item.vy += 5;
        if (g_item.timer) g_item.timer--;
        else g_item.active = 0u;
    }

    /* Update particles */
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].life) continue;
        g_parts[i].x += g_parts[i].vx;
        g_parts[i].y += g_parts[i].vy;
        g_parts[i].vy += 6;
        g_parts[i].life--;
    }
}

/* ---- Build HUD string & single multi-layer COPROC_CMD_FB_DRAW packet ---- */
static void put_u16_dec(char *dst, uint16_t v, uint8_t digits) {
    for (int8_t i = (int8_t)(digits - 1u); i >= 0; i--) {
        dst[i] = (char)('0' + (v % 10u));
        v /= 10u;
    }
}

static uint16_t build_draw_list(uint8_t *buf) {
    uint16_t p = 0;

    /* 0. Sky backdrop (y=8..49, color 0 = sky blue) + soft horizon band (y=50..95, color 3).
     *    Preserves top HUD strip (y=0..7) so unchanged HUD rows cost 0 dirty bytes! */
    buf[p++] = FB_OP_RECT;
    buf[p++] = 0u;
    buf[p++] = 0u; buf[p++] = 0u;        /* x = 0 */
    buf[p++] = 8u; buf[p++] = 0u;        /* y = 8 */
    buf[p++] = FB_W; buf[p++] = 0u;      /* w = 128 */
    buf[p++] = 42u; buf[p++] = 0u;       /* h = 42 */

    /* Horizon light-cyan glow (y=50..95) */
    buf[p++] = FB_OP_RECT;
    buf[p++] = 3u;
    buf[p++] = 0u; buf[p++] = 0u;        /* x = 0 */
    buf[p++] = 50u; buf[p++] = 0u;       /* y = 50 */
    buf[p++] = FB_W; buf[p++] = 0u;      /* w = 128 */
    buf[p++] = (uint8_t)(FB_H - 50u); buf[p++] = 0u; /* h = 46 */

    /* Helper macro to emit 18-byte COPROC_FB_OP_TILEMAP_4BPP */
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

    /* LAYER 0: Far drifting clouds & sun (skip in underground Crystal Cavern W1-2!) */
    if (g_level != 1u) {
        int16_t cloud_sx = (int16_t)(((g_cam_x >> 3) + (int16_t)(g_game_tick >> 3)) & 255);
        EMIT_TM4(MAP_OFF_CLOUDS, BG_MAP_W, CLOUDS_MAP_H, cloud_sx, 0, 8u, 36u,
                 TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);
    }

    /* LAYER 1: Distant snow-capped alpine mountains (parallax 1/4x) */
    EMIT_TM4(MAP_OFF_MTN, BG_MAP_W, MTN_MAP_H, (int16_t)(g_cam_x >> 2), 0, 24u, 56u,
             TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);

    /* LAYER 2: Mid-ground rolling hills, bushes & trees (parallax 1/2x) */
    EMIT_TM4(MAP_OFF_HILLS, BG_MAP_W, HILLS_MAP_H, (int16_t)(g_cam_x >> 1), 0, 40u, 56u,
             TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);

    /* Helper macro to emit 16-byte COPROC_FB_OP_SPRITE (packed 4bpp + transparent) */
    #define EMIT_SPR(dx, dy, sw, sh, soff, sstride, flg) do { \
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
    } while (0)

    /* Draw Piranha Plants BEFORE Layer 3 FG tilemap so warp pipes naturally mask them! */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        if (g_enemies[i].active != ENEMY_PIRANHA) continue;
        int16_t sx = (g_enemies[i].x >> 4) - g_cam_x;
        if (sx <= -12 || sx >= (int16_t)FB_W) continue;
        uint16_t poff = ((g_game_tick >> 3) & 1u) ? SPR_OFF_PIRANHA_OPEN : SPR_OFF_PIRANHA_SHUT;
        EMIT_SPR(sx, (g_enemies[i].y >> 4) - 8, 12u, 14u, poff, 6u, 0u);
    }

    /* LAYER 3: Interactive World tilemap (shifted up 8px to fit 128x96!) */
    EMIT_TM4(MAP_OFF_FG, FG_MAP_W, FG_MAP_H, g_cam_x, 16, 8u, (uint8_t)(FB_H - 8u),
             TM4_TRANSPARENT | TM4_TILE0_SKIP);

    /* Animated Flagpole Pennant Sprite during Level Win Sequence! */
    if (g_pl.won) {
        int16_t fx = (108 * 8) - g_cam_x;
        if (fx > -8 && fx < (int16_t)FB_W) {
            EMIT_SPR(fx, (int16_t)g_flag_y - 8, 8u, 8u, SPR_OFF_FLAG_PENNANT, 4u, 0u);
        }
    }

    /* Draw Item (Mushroom or Pop Coin) - shifted -8px to match 128x96 viewport! */
    if (g_item.active == 1u) {
        int16_t sx = (g_item.x >> 4) - g_cam_x;
        if (sx > -12 && sx < (int16_t)FB_W) {
            EMIT_SPR(sx, (g_item.y >> 4) - 8, 10u, 10u, SPR_OFF_MUSHROOM, 5u, 0u);
        }
    } else if (g_item.active == 2u) {
        int16_t sx = (g_item.x >> 4) - g_cam_x;
        uint16_t coff = (g_game_tick & 2u) ? SPR_OFF_COIN1 : SPR_OFF_COIN0;
        EMIT_SPR(sx, (g_item.y >> 4) - 8, 8u, 10u, coff, 4u, 0u);
    }

    /* Draw Goombas, Koopas, Shells & Winged Paratroopas */
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        uint8_t et = g_enemies[i].active;
        if (et == ENEMY_NONE || et == ENEMY_PIRANHA) continue;
        int16_t sx = (g_enemies[i].x >> 4) - g_cam_x;
        if (sx <= -12 || sx >= (int16_t)FB_W) continue;
        int16_t sy = (g_enemies[i].y >> 4) - 8;
        uint8_t fl = (g_enemies[i].vx < 0) ? SPR_FLIP_X : 0u;
        if (et == ENEMY_GOOMBA || et == ENEMY_SQUISHED) {
            uint16_t goff = (et == ENEMY_SQUISHED) ? SPR_OFF_GOOMBA_FLAT
                          : (((g_game_tick >> 3) & 1u) ? SPR_OFF_GOOMBA_W2 : SPR_OFF_GOOMBA_W1);
            EMIT_SPR(sx, sy, 12u, 12u, goff, 6u, 0u);
        } else if (et == ENEMY_KOOPA) {
            uint16_t koff = ((g_game_tick >> 3) & 1u) ? SPR_OFF_KOOPA_W2 : SPR_OFF_KOOPA_W1;
            EMIT_SPR(sx, sy, 12u, 16u, koff, 6u, fl);
        } else if (et == ENEMY_PARATROOPA) {
            uint16_t poff = ((g_game_tick >> 2) & 1u) ? SPR_OFF_PARA_UP : SPR_OFF_PARA_DN;
            EMIT_SPR(sx, sy, 12u, 16u, poff, 6u, fl);
        } else {
            /* ENEMY_SHELL_IDLE or ENEMY_SHELL_SPIN */
            EMIT_SPR(sx, sy, 12u, 12u, SPR_OFF_KOOPA_SHELL, 6u, 0u);
        }
    }

    /* Draw Player ("Uze") — hidden once Mario enters the Castle doorway in win phase 3! */
    if (!(g_pl.invuln & 2u) && !(g_pl.won && g_win_phase == 3u)) {
        uint16_t poff = SPR_OFF_PLAYER_IDLE;
        if (g_pl.invuln > 30u) {
            poff = SPR_OFF_PLAYER_HURT;
        } else if (g_pl.won && g_win_phase == 1u) {
            poff = SPR_OFF_PLAYER_JUMP; /* Clinging to flagpole! */
        } else if (!g_pl.on_ground) {
            poff = SPR_OFF_PLAYER_JUMP;
        } else if (g_pl.vx != 0) {
            /* Crisp grounded 3-pose stride cycle (run1 -> idle -> run2 -> idle) */
            uint8_t step = (g_pl.anim_tick >> 2) & 3u;
            if (step == 0u) poff = SPR_OFF_PLAYER_RUN1;
            else if (step == 2u) poff = SPR_OFF_PLAYER_RUN2;
            else poff = SPR_OFF_PLAYER_IDLE;
        }
        int16_t sx = (g_pl.x >> 4) - g_cam_x;
        int16_t sy = (g_pl.y >> 4) - 8;
        if (sy < 8) sy = 8;
        EMIT_SPR(sx, sy, 12u, 16u, poff, 6u, g_pl.facing_left ? SPR_FLIP_X : 0u);
    }

    /* Draw brick/sparkle/firework particles */
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].life) continue;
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

    /* LAYER 4: 1.5x Foreground Parallax Overlay (whips past IN FRONT OF Mario & world!) */
    {
        int16_t over_sx = (int16_t)((g_cam_x + (g_cam_x >> 1)) & 255);
        EMIT_TM4(MAP_OFF_OVER_TOP, BG_MAP_W, OVER_MAP_H, over_sx, 0, 8u, 8u,
                 TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);
        EMIT_TM4(MAP_OFF_OVER_BOT, BG_MAP_W, OVER_MAP_H, over_sx, 0, 88u, 8u,
                 TM4_TRANSPARENT | TM4_WRAP_X | TM4_TILE0_SKIP);
    }

    /* Top HUD bar + 4x6 TEXT_GRID: only emit when HUD text actually changed! */
    if (g_hud_dirty) {
        g_hud_dirty = 0u;
        buf[p++] = FB_OP_RECT;
        buf[p++] = 1u; /* black HUD strip */
        buf[p++] = 0u; buf[p++] = 0u;
        buf[p++] = 0u; buf[p++] = 0u;
        buf[p++] = FB_W; buf[p++] = 0u;
        buf[p++] = 8u; buf[p++] = 0u;

        /* COPROC_FB_OP_TEXT_GRID (20 B): 25 chars x 5px cell = 125px cleanly centered in 128px! */
        buf[p++] = FB_OP_TEXT_GRID;
        buf[p++] = SLOT_HUD_TEXT;
        buf[p++] = 0u; buf[p++] = 0u; /* text_off */
        buf[p++] = SLOT_FONT;
        buf[p++] = 25u; /* cols */
        buf[p++] = 1u;  /* rows */
        buf[p++] = 5u;  /* cell_w = 5px (4px glyph + 1px clean spacing!) */
        buf[p++] = 6u;  /* cell_h */
        buf[p++] = 4u;  /* glyph_w */
        buf[p++] = 6u;  /* glyph_h */
        buf[p++] = 32u; /* first_char */
        buf[p++] = 6u;  /* glyph_bytes */
        buf[p++] = 2u;  /* fg_col = pure white */
        buf[p++] = 1u;  /* bg_col = black */
        buf[p++] = 0u;  /* flags = transparent over black strip */
        buf[p++] = 2u; buf[p++] = 0u; /* x = 2 */
        buf[p++] = 1u; buf[p++] = 0u; /* y = 1 */
    }

    return p;
}

static void refresh_hud_string(void) {
    static char prev_hud[36];
    static uint8_t hud_inited = 0;
    char hud[36];
    memset(hud, ' ', sizeof(hud));
    if (g_pl.won) {
        if (g_level + 1u < NUM_LEVELS) {
            memcpy(hud + 0, "W1-1 CLEAR! BONUS +0000  ", 25);
            hud[3] = (char)('1' + g_level);
            put_u16_dec(hud + 19, g_win_bonus, 4);
        } else {
            memcpy(hud + 0, "ALL CLEAR! SUPER HERO!   ", 25);
        }
    } else {
        memcpy(hud + 0,  "UZE ", 4);
        put_u16_dec(hud + 4, g_pl.score, 4);
        memcpy(hud + 9,  "C:", 2);
        put_u16_dec(hud + 11, g_pl.coins, 2);
        memcpy(hud + 14, "W1-1 L", 6);
        hud[17] = (char)('1' + g_level);
        hud[20] = (char)('0' + g_pl.lives);
        hud[22] = 'F';
        put_u16_dec(hud + 23, g_fps_disp, 2);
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

    /* Start NTSC video ISR immediately */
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
    if (pgm_read_byte(&k_uzemario_rom_id[0]) != 'U') {
        for (;;) { }
    }

    if (!cp_init_and_upload()) {
        /* Fallback visual indicator if coprocessor didn't respond: red sky */
        uint8_t err_pal[16];
        memcpy_P(err_pal, &g_palettes_rgb332[0], 16);
        err_pal[0] = 0x07u;
        cp_set_palette(err_pal);
        for (;;) { }
    }

    reset_level(1u);
    g_fps_start_ntsc = g_frame_counter;

    uint8_t draw_buf[512];
    uint8_t hud_div = 0;

    /* Align initial kick-off right to scanline 232 (start of 63-line VBlank) */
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

        /* Pace cleanly to rock-solid 30.00 FPS (2 NTSC frames per game frame),
         * servicing audio during idle VBlank slack, and flip FB_front <-> FB_back
         * ONLY inside VBlank for 100% tear-free double-buffered video! */
        while ((int8_t)(g_vb_start_cnt - next_vb) < 0 || !cp_in_safe_vblank()) {
            if (cp_in_safe_vblank()) {
                cp_service_audio();
            }
        }
        g_fb_front_idx ^= 1u;
        /* Top off audio once more if still in early VBlank with room */
        if (cp_in_safe_vblank()) cp_service_audio();

        if ((int8_t)(g_vb_start_cnt - next_vb) >= 2) {
            next_vb = (uint8_t)(g_vb_start_cnt + 2u);
        } else {
            next_vb = (uint8_t)(next_vb + 2u);
        }

        /* Measure real delivered game FPS every ~1 second (rounded to nearest integer) */
        g_fps_frames++;
        uint16_t elapsed_ntsc = (uint16_t)(g_frame_counter - g_fps_start_ntsc);
        if (elapsed_ntsc >= 60u) {
            g_fps_disp = (uint8_t)(((uint32_t)g_fps_frames * 60UL + (elapsed_ntsc >> 1)) / elapsed_ntsc);
            g_fps_frames = 0;
            g_fps_start_ntsc = g_frame_counter;
        }
    }
}
