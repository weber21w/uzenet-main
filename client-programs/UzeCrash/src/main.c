/*
 * main.c - UzeCrash ("Wumpa Island 3D")
 *
 * True third-person into-the-screen 3D Crash Bandicoot demake for Uzebox + UzeNet
 * ESP8266 Coprocessor (128x96 16-color, locked 30.00 FPS, 128 KiB SPI RAM true
 * double buffering, hardware 3D perspective quads + Z-scaled billboards, and
 * 4-song tropical marimba/tribal-drum UZM1 ProTracker soundtrack + Crash SFX).
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "coproc_client.h"
#include "assets_data.h"

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32) */
static const uint8_t k_uzecrash_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','Z','C','R','A','S','H','1',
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
#define BTN_X            (1u << 9)
#define BTN_L            (1u << 10)
#define BTN_R            (1u << 11)
#define BTN_CROUCH       (BTN_Y | BTN_X | BTN_L | BTN_R)

/* Crash facing directions */
#define DIR_BACK         0u
#define DIR_RIGHT        1u
#define DIR_LEFT         2u
#define DIR_FRONT        3u

/* ---- Coprocessor FB_DRAW ops ---- */
#define FB_OP_RECT         0x02u
#define FB_OP_LINE         0x03u
#define FB_OP_TRI_FLAT     0x04u
#define FB_OP_SPRITE       0x05u
#define FB_OP_MODE7        0x07u
#define FB_OP_CIRCLE       0x09u
#define FB_OP_CLIP         0x0Du
#define FB_OP_BILLBOARD_Z  0x12u
#define FB_OP_TRI_TEX      0x14u
#define FB_OP_POLY_FLAT    0x1Au
#define FB_OP_TEXT_GRID    0x20u

#define SPR_TRANSP_4BPP    (0x01u | 0x04u)
#define SPR_FLIP_X         0x02u
#define BB_KEY_TRANS       0x01u
#define BB_FLIP_X          0x02u
#define TRITEX_WRAP        0x02u

/* ---- Exact NTSC VSYNC & blank-line handler ---- */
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

    if (line == 220u) g_vb_start_cnt++;

    line++;
    if (line >= TOTAL_LINES) {
        line = 0;
        g_vblank_flag = 1;
        g_frame_counter++;
    }
    g_scanline = line;
}

/* ---- SNES Joypad Polling ---- */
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
        if (!(PAD_PIN & (1 << PAD_DATA1_BIT))) buttons |= (uint16_t)(1u << i);
        PAD_PORT |= (1 << PAD_CLK_BIT);
        delay_loops8(6);
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        delay_loops8(6);
    }
    g_pad_pressed = (uint16_t)(buttons & ~g_pad_prev);
    g_pad_prev = buttons;
    g_pad_held = buttons;
}

/* ---- 3D World Constants & Types ---- */
#define SEG_LEN        16u
#define DRAW_SEGS      7u
#define HORIZON_Y      25
#define ROAD_HALF_W    34
#define WALL_OUTER_W   68
#define MAX_PARTICLES  8u

#define OBJ_NONE       0u
#define OBJ_WOOD       1u
#define OBJ_Q          2u
#define OBJ_TNT        3u
#define OBJ_BOUNCE     4u
#define OBJ_AKU        5u
#define OBJ_CKPT       6u
#define OBJ_WUMPA      7u
#define OBJ_CRAB       8u
#define OBJ_TURTLE     9u
#define OBJ_GUARD      10u
#define OBJ_BOULDER    11u
#define OBJ_PORTAL     12u

typedef struct {
    uint8_t type;    /* OBJ_* (0 = broken/collected) */
    int8_t  x;       /* Lateral offset on 3D road [-36..+36] */
    uint8_t y;       /* Height above road (0..40) */
    int16_t z;       /* World Z coordinate (0..1279) */
    int8_t  vx;      /* Patrol velocity (or bounce hits remaining) */
    uint8_t state;   /* TNT countdown timer (>0 = lit!) */
} WorldObj;

typedef struct {
    int16_t sx, sy;  /* Screen Q4 coords */
    int8_t  vx, vy;
    uint8_t life;
    uint8_t col;
} Particle;

typedef struct {
    int16_t x;            /* Q4 lateral X (-576..+576 -> -36..+36 world units) */
    int16_t y;            /* Q4 vertical height above ground (0 = on road, >0 = jumping!) */
    int16_t z;            /* Q4 forward world Z (0..20480) */
    int16_t vx, vy, vz;
    uint8_t on_ground;
    uint8_t facing;       /* DIR_BACK / DIR_RIGHT / DIR_LEFT / DIR_FRONT */
    uint8_t flipping;     /* 1 = tucked ninja flip jump! */
    uint8_t jump_flip_armed; /* 1 = launched moving/holding dir; turns into ninja flip if held! */
    uint8_t jump_dir_hold;/* frames direction held continuously after directional jump */
    uint8_t ducking;      /* 1 = crouched low */
    uint8_t slide_timer;  /* >0 = Crash Slide Kick! */
    uint8_t slam_state;   /* 0=off, 1..4=mid-air hang, 5=slamming down! */
    uint8_t spin_timer;   /* >0 = Crash Tornado Spin Attack! */
    uint8_t spin_cd;
    uint8_t aku_level;    /* 0=none, 1=Aku Aku, 2=Golden, 3=Invincible! */
    uint8_t invinc_timer;
    uint8_t invuln;
    uint8_t anim_tick;
    uint8_t won;
    uint8_t won_timer;
    uint8_t lives;
    uint8_t wumpa;
    uint8_t crates_hit;
    uint8_t crates_total;
    uint16_t score;
} Crash;

static Crash    g_pl;
static WorldObj g_objs[STAGE_MAX_OBJS];
static Particle g_parts[MAX_PARTICLES];

static uint8_t  g_stage = 0;
static int16_t  g_ckpt_z = 32 << 4;
static uint16_t g_game_tick = 0;
static uint8_t  g_fps_disp = 30;
static uint16_t g_fps_start_ntsc = 0;
static uint8_t  g_fps_frames = 0;
static uint8_t  g_demo_auto = 1;
static uint8_t  g_hud_dirty = 1;
static uint8_t  g_shake = 0;

/* Read stage segment (curve_dx, hill_y, flags) from PROGMEM */
static void get_seg(uint8_t s, int8_t *cdx, int8_t *hy, uint8_t *fl) {
    if (s >= STAGE_SEGS) s = (uint8_t)(STAGE_SEGS - 1u);
    const uint8_t *p = &g_stage_segs[(uint16_t)g_stage * STAGE_SEG_BYTES + (uint16_t)s * 3u];
    *cdx = (int8_t)pgm_read_byte(p);
    *hy  = (int8_t)pgm_read_byte(p + 1);
    *fl  = pgm_read_byte(p + 2);
}

static uint8_t seg_is_pit(int16_t wz) {
    if (wz < 0) return 0u;
    uint8_t s = (uint8_t)(wz >> 4);
    int8_t c, h; uint8_t fl;
    get_seg(s, &c, &h, &fl);
    return (fl & 1u);
}

static void spawn_burst(int16_t sx, int16_t sy, uint8_t col) {
    static const int8_t vx_t[4] = { -22, 22, -12, 12 };
    static const int8_t vy_t[4] = { -34, -34, -18, -18 };
    for (uint8_t k = 0; k < 4u; k++) {
        for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
            if (!g_parts[i].life) {
                g_parts[i].sx = (int16_t)(sx << 4);
                g_parts[i].sy = (int16_t)(sy << 4);
                g_parts[i].vx = vx_t[k];
                g_parts[i].vy = vy_t[k];
                g_parts[i].life = 16u;
                g_parts[i].col = col;
                break;
            }
        }
    }
}

static void load_stage(uint8_t st, uint8_t full_reset, uint8_t use_ckpt) {
    if (st >= NUM_STAGES) st = 0u;
    g_stage = st;

    cp_set_palette_P(&g_palettes_rgb332[(uint16_t)g_stage * 16u]);
    cp_force_resync();
    cp_music_select(pgm_read_byte(&g_stage_song[g_stage]), 1u);

    if (!use_ckpt) g_ckpt_z = 36 << 4;

    g_pl.x = 0;
    g_pl.y = 0;
    g_pl.z = g_ckpt_z;
    g_pl.vx = 0;
    g_pl.vy = 0;
    g_pl.vz = 0;
    g_pl.on_ground = 1u;
    g_pl.facing = DIR_BACK;
    g_pl.flipping = 0u;
    g_pl.jump_flip_armed = 0u;
    g_pl.jump_dir_hold = 0u;
    g_pl.ducking = 0u;
    g_pl.slide_timer = 0u;
    g_pl.slam_state = 0u;
    g_pl.spin_timer = 0;
    g_pl.spin_cd = 0;
    g_pl.invinc_timer = 0;
    g_pl.invuln = 0;
    g_pl.anim_tick = 0;
    g_pl.won = 0;
    g_pl.won_timer = 0;
    g_shake = 0;
    if (full_reset) {
        g_pl.aku_level = 0;
        g_pl.lives = 3;
        g_pl.wumpa = 0;
        g_pl.score = 0;
    }
    if (!use_ckpt) {
        g_pl.crates_hit = 0;
    }
    g_pl.crates_total = 0;
    g_hud_dirty = 1u;
    memset(g_parts, 0, sizeof(g_parts));

    /* Load 3D world objects for this stage */
    const uint8_t *op = &g_stage_objs[(uint16_t)g_stage * STAGE_OBJ_BYTES];
    for (uint8_t i = 0; i < STAGE_MAX_OBJS; i++) {
        uint8_t t  = pgm_read_byte(op + i * 4u + 0u);
        int8_t  ox = (int8_t)pgm_read_byte(op + i * 4u + 1u);
        uint8_t sz = pgm_read_byte(op + i * 4u + 2u);
        uint8_t oy = pgm_read_byte(op + i * 4u + 3u);
        g_objs[i].type = t;
        g_objs[i].x = ox;
        g_objs[i].y = oy;
        g_objs[i].z = (int16_t)((uint16_t)sz * SEG_LEN + 8u);
        g_objs[i].state = 0u;
        if (t >= OBJ_WOOD && t <= OBJ_CKPT) g_pl.crates_total++;
        if (t == OBJ_BOUNCE) g_objs[i].vx = 3; /* 3 bounces! */
        else if (t == OBJ_CRAB) g_objs[i].vx = 1;
        else if (t == OBJ_TURTLE) g_objs[i].vx = -1;
        else if (t == OBJ_GUARD) g_objs[i].vx = 1;
        else g_objs[i].vx = 0;
    }
}

static void add_wumpa(uint8_t n) {
    g_pl.wumpa = (uint8_t)(g_pl.wumpa + n);
    g_pl.score += (uint16_t)n * 10u;
    if (g_pl.wumpa >= 50u) {
        g_pl.wumpa -= 50u;
        if (g_pl.lives < 9u) g_pl.lives++;
        cp_sfx_aku();
    }
}

static void hurt_crash(uint8_t pit_fall) {
    if (!pit_fall && (g_pl.invuln || g_pl.invinc_timer)) return;
    if (!pit_fall && g_pl.aku_level > 0u) {
        g_pl.aku_level--;
        g_pl.invuln = 55u;
        g_shake = 8u;
        cp_sfx_hurt();
        spawn_burst(64, 62, 14u);
        return;
    }
    cp_sfx_hurt();
    if (g_pl.lives > 1u) {
        g_pl.lives--;
        load_stage(g_stage, 0u, 1u);
    } else {
        load_stage(0u, 1u, 0u);
    }
}

static void smash_crate(WorldObj *o) {
    uint8_t t = o->type;
    o->type = OBJ_NONE;
    g_pl.crates_hit++;
    g_pl.score += 50u;
    cp_sfx_crate();
    spawn_burst(64, 64, 10u);
    if (t == OBJ_WOOD) {
        add_wumpa(1u);
    } else if (t == OBJ_Q) {
        add_wumpa(4u);
        cp_sfx_wumpa();
    } else if (t == OBJ_AKU) {
        if (g_pl.aku_level < 2u) {
            g_pl.aku_level++;
        } else {
            /* 3rd Aku Aku Mask -> Invincibility! */
            g_pl.invinc_timer = 210u;
        }
        cp_sfx_aku();
        spawn_burst(64, 54, 14u);
    } else if (t == OBJ_CKPT) {
        g_ckpt_z = (int16_t)((o->z - 12) << 4);
        if (g_ckpt_z < (36 << 4)) g_ckpt_z = 36 << 4;
        cp_sfx_aku();
        spawn_burst(64, 56, 15u);
    }
}

static void explode_tnt(WorldObj *o) {
    int16_t tz = o->z;
    int8_t  tx = o->x;
    o->type = OBJ_NONE;
    o->state = 0u;
    g_pl.crates_hit++;
    g_shake = 12u;
    cp_sfx_boom();
    spawn_burst(64, 58, 12u);
    spawn_burst(56, 54, 14u);
    /* Chain-react nearby crates! */
    for (uint8_t i = 0; i < STAGE_MAX_OBJS; i++) {
        WorldObj *n = &g_objs[i];
        if (n->type >= OBJ_WOOD && n->type <= OBJ_CKPT) {
            int16_t dz = n->z - tz;
            int16_t dx = (int16_t)n->x - (int16_t)tx;
            if (dz > -26 && dz < 26 && dx > -26 && dx < 26) {
                if (n->type == OBJ_TNT) n->state = 8u;
                else smash_crate(n);
            }
        }
    }
    /* Hurt Crash if still standing right next to blast! */
    int16_t pdz = (g_pl.z >> 4) - tz;
    int16_t pdx = (g_pl.x >> 4) - tx;
    if (pdz > -22 && pdz < 22 && pdx > -20 && pdx < 20) {
        hurt_crash(0u);
    }
}

static void update_game(void) {
    g_game_tick++;
    if (g_pad_held != 0u) g_demo_auto = 0u;

    uint16_t held = g_pad_held;
    uint16_t pressed = g_pad_pressed;

    /* SELECT quick-warps between all 4 3D Island Stages! */
    if (!g_demo_auto && (pressed & BTN_SELECT)) {
        load_stage((uint8_t)((g_stage + 1u) % NUM_STAGES), 0u, 0u);
        return;
    }

    /* Built-in Attract Demo AI so booting immediately showcases 3D running, jumping & spinning! */
    if (g_demo_auto && !g_pl.won) {
        held = BTN_UP;
        int16_t pz = g_pl.z >> 4;
        int16_t px = g_pl.x >> 4;
        if (g_pl.on_ground && (seg_is_pit(pz + 14) || seg_is_pit(pz + 8))) {
            pressed |= BTN_B;
            held |= BTN_B;
        }
        for (uint8_t i = 0; i < STAGE_MAX_OBJS; i++) {
            WorldObj *o = &g_objs[i];
            if (!o->type) continue;
            int16_t dz = o->z - pz;
            if (dz > 4 && dz < 36) {
                int16_t dx = (int16_t)o->x - px;
                if (o->type == OBJ_TNT || o->type == OBJ_BOULDER) {
                    if (dx > -14 && dx < 14) held |= (px >= 0) ? BTN_LEFT : BTN_RIGHT;
                } else if (o->type == OBJ_WOOD || o->type == OBJ_Q || o->type == OBJ_AKU ||
                           o->type == OBJ_CKPT || o->type == OBJ_CRAB || o->type == OBJ_TURTLE || o->type == OBJ_GUARD) {
                    if (dz < 18 && dx > -14 && dx < 14 && !g_pl.spin_timer) pressed |= BTN_A;
                } else if (o->type == OBJ_WUMPA && dx > 4) {
                    held |= BTN_RIGHT;
                } else if (o->type == OBJ_WUMPA && dx < -4) {
                    held |= BTN_LEFT;
                }
            }
        }
    }

    if (g_shake) g_shake--;
    if (g_pl.invuln) g_pl.invuln--;
    if (g_pl.invinc_timer) {
        g_pl.invinc_timer--;
        if ((g_game_tick & 3u) == 0u) spawn_burst(64, 62, 14u);
    }
    if (g_pl.spin_timer) g_pl.spin_timer--;
    if (g_pl.spin_cd) g_pl.spin_cd--;
    if (g_pl.slide_timer) g_pl.slide_timer--;

    /* ---- Warp Portal Victory Sequence ---- */
    if (g_pl.won) {
        g_pl.vz = 0;
        g_pl.vx = 0;
        g_pl.y = 0;
        g_pl.facing = DIR_FRONT;
        g_pl.won_timer++;
        if (g_pl.won_timer == 10u || g_pl.won_timer == 30u || g_pl.won_timer == 50u) {
            spawn_burst(64, 52, (g_pl.won_timer & 16u) ? 14u : 15u);
            cp_sfx_wumpa();
        }
        if (g_pl.won_timer > 95u || (pressed & (BTN_START | BTN_A | BTN_B))) {
            if (g_stage + 1u < NUM_STAGES) load_stage((uint8_t)(g_stage + 1u), 0u, 0u);
            else load_stage(0u, 1u, 0u);
        }
        for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
            if (!g_parts[i].life) continue;
            g_parts[i].sx += g_parts[i].vx;
            g_parts[i].sy += g_parts[i].vy;
            g_parts[i].vy += 4;
            g_parts[i].life--;
        }
        return;
    }

    /* ---- Authentic PS1 Crash Controls: Directional Facing, Duck, Slide, Flip & Body Slam! ---- */
    uint8_t crouch_held = (uint8_t)((held & BTN_CROUCH) != 0u);
    uint8_t crouch_tap  = (uint8_t)((pressed & BTN_CROUCH) != 0u);

    if (g_pl.on_ground) {
        if (crouch_tap && !g_pl.slide_timer && (g_pl.vz > 10 || g_pl.vz < -10 || g_pl.vx > 10 || g_pl.vx < -10)) {
            /* CRASH SLIDE KICK! Boosts forward in facing direction! */
            g_pl.slide_timer = 13u;
            g_pl.ducking = 0u;
            if (g_pl.facing == DIR_BACK)       { g_pl.vz = 44; g_pl.vx = 0; }
            else if (g_pl.facing == DIR_FRONT) { g_pl.vz = -34; g_pl.vx = 0; }
            else if (g_pl.facing == DIR_RIGHT) { g_pl.vx = 40; }
            else                               { g_pl.vx = -40; }
            cp_sfx_spin();
            spawn_burst(64, 78, 10u);
        }
        g_pl.ducking = (uint8_t)(crouch_held && !g_pl.slide_timer && !g_pl.spin_timer);
    } else {
        g_pl.ducking = 0u;
        /* Mid-Air BELLY FLOP / BODY SLAM! */
        if (crouch_tap && g_pl.slam_state == 0u && !g_pl.spin_timer) {
            g_pl.slam_state = 1u;
            g_pl.flipping = 0u;
            g_pl.vx = 0;
            g_pl.vz = 0;
            g_pl.vy = 8; /* brief dramatic hang before slam! */
            cp_sfx_spin();
        }
    }

    /* Forward / Back & Lateral Steering (tight, crisp PS1 Crash speeds!) */
    if (!g_pl.slide_timer && g_pl.slam_state == 0u) {
        int16_t max_vz = g_pl.ducking ? 12 : 32;
        int16_t max_vx = g_pl.ducking ? 12 : 28;
        if (held & BTN_UP) {
            g_pl.vz += 5;
            if (g_pl.vz > max_vz) g_pl.vz = max_vz;
        } else if (held & BTN_DOWN) {
            g_pl.vz -= 5;
            if (g_pl.vz < -22) g_pl.vz = -22;
        } else {
            if (g_pl.vz > 5) g_pl.vz -= 5;
            else if (g_pl.vz < -5) g_pl.vz += 5;
            else g_pl.vz = 0;
        }

        if (held & BTN_LEFT) {
            g_pl.vx -= 5;
            if (g_pl.vx < -max_vx) g_pl.vx = -max_vx;
        } else if (held & BTN_RIGHT) {
            g_pl.vx += 5;
            if (g_pl.vx > max_vx) g_pl.vx = max_vx;
        } else {
            if (g_pl.vx > 5) g_pl.vx -= 5;
            else if (g_pl.vx < -5) g_pl.vx += 5;
            else g_pl.vx = 0;
        }

        /* Turn Crash to face the direction he moves! */
        if (held & BTN_LEFT) {
            if (!(held & (BTN_UP | BTN_DOWN)) || -g_pl.vx >= (g_pl.vz < 0 ? -g_pl.vz : g_pl.vz))
                g_pl.facing = DIR_LEFT;
        } else if (held & BTN_RIGHT) {
            if (!(held & (BTN_UP | BTN_DOWN)) || g_pl.vx >= (g_pl.vz < 0 ? -g_pl.vz : g_pl.vz))
                g_pl.facing = DIR_RIGHT;
        }
        if ((held & BTN_UP) && !(held & (BTN_LEFT | BTN_RIGHT))) {
            g_pl.facing = DIR_BACK;
        } else if ((held & BTN_DOWN) && !(held & (BTN_LEFT | BTN_RIGHT))) {
            g_pl.facing = DIR_FRONT;
        }
    } else if (g_pl.slide_timer) {
        /* Smooth slide friction */
        if (g_pl.vz > 2) g_pl.vz -= 2;
        else if (g_pl.vz < -2) g_pl.vz += 2;
        if (g_pl.vx > 2) g_pl.vx -= 2;
        else if (g_pl.vx < -2) g_pl.vx += 2;
    }

    /* B = Jump:
     *  - Press Jump FIRST without pressing a direction -> straight-up jump (can steer later mid-air!).
     *  - Facing/moving in ANY direction when pressing Jump & holding it -> tucked Ninja Flip Jump!
     *  - Ducking + Jump -> High Crouch-Jump; Sliding + Jump -> Super Slide-Jump! */
    uint8_t any_dir_held = (uint8_t)((held & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)) != 0u);
    if ((pressed & BTN_B) && g_pl.on_ground) {
        if (g_pl.slide_timer) {
            g_pl.vy = 76;
            g_pl.slide_timer = 0u;
            g_pl.flipping = 1u;
            g_pl.jump_flip_armed = 0u;
            cp_sfx_bounce();
        } else if (g_pl.ducking) {
            g_pl.vy = 72;
            g_pl.ducking = 0u;
            g_pl.flipping = 0u;
            g_pl.jump_flip_armed = 0u;
            cp_sfx_bounce();
        } else {
            g_pl.vy = 58;
            uint8_t moving_now = (uint8_t)(any_dir_held || g_pl.vx > 6 || g_pl.vx < -6 || g_pl.vz > 6 || g_pl.vz < -6);
            g_pl.flipping = 0u;
            g_pl.jump_flip_armed = moving_now;
            g_pl.jump_dir_hold = 0u;
            cp_sfx_jump();
        }
        g_pl.on_ground = 0u;
    }
    /* If launched moving/holding any direction and player keeps holding a direction -> Ninja Flip! */
    if (!g_pl.on_ground && g_pl.jump_flip_armed && !g_pl.slam_state && !g_pl.spin_timer) {
        if (any_dir_held) {
            if (g_pl.jump_dir_hold < 10u) g_pl.jump_dir_hold++;
            if (g_pl.jump_dir_hold >= 3u) g_pl.flipping = 1u;
        } else {
            g_pl.jump_flip_armed = 0u;
        }
    }
    /* Variable jump height when releasing B early */
    if (!g_pl.on_ground && !(held & BTN_B) && g_pl.vy > 24 && !g_pl.slam_state) {
        g_pl.vy = 24;
    }

    /* A = Iconic Crash Tornado Spin Attack! */
    if ((pressed & BTN_A) && !g_pl.spin_timer && !g_pl.spin_cd && !g_pl.slam_state) {
        g_pl.spin_timer = 14u;
        g_pl.spin_cd = 20u;
        g_pl.slide_timer = 0u;
        g_pl.ducking = 0u;
        g_pl.flipping = 0u;
        cp_sfx_spin();
    }

    /* Save previous 3D position for true solid AABB resolution! */
    int16_t prev_py = g_pl.y >> 4;

    /* Integrate horizontal X & Z */
    g_pl.x += g_pl.vx;
    if (g_pl.x < -(ROAD_HALF_W - 6) * 16) g_pl.x = -(ROAD_HALF_W - 6) * 16;
    if (g_pl.x >  (ROAD_HALF_W - 6) * 16) g_pl.x =  (ROAD_HALF_W - 6) * 16;

    g_pl.z += g_pl.vz;
    if (g_pl.z < (32 << 4)) g_pl.z = 32 << 4;

    /* Vertical jump, Body Slam, & gravity */
    int16_t pz = g_pl.z >> 4;
    uint8_t over_pit = seg_is_pit(pz);
    uint8_t slam_landed = 0u;
    if (!g_pl.on_ground || over_pit) {
        g_pl.on_ground = 0u;
        if (g_pl.slam_state > 0u) {
            if (g_pl.slam_state < 5u) {
                g_pl.slam_state++;
                g_pl.vy = 0;
            } else {
                g_pl.vy = -96; /* Rocket straight downward! */
            }
        } else {
            g_pl.vy -= 7;
            if (g_pl.vy < -80) g_pl.vy = -80;
        }
        g_pl.y += g_pl.vy;
        if (!over_pit && g_pl.y <= 0) {
            g_pl.y = 0;
            g_pl.vy = 0;
            g_pl.on_ground = 1u;
            g_pl.flipping = 0u;
            g_pl.jump_flip_armed = 0u;
            g_pl.jump_dir_hold = 0u;
            if (g_pl.slam_state >= 5u) {
                slam_landed = 1u;
                g_pl.slam_state = 0u;
                g_shake = 10u;
                cp_sfx_boom();
                spawn_burst(64, 76, 14u);
                spawn_burst(58, 76, 10u);
            } else {
                g_pl.slam_state = 0u;
            }
        }
        if (g_pl.y < -(28 << 4)) {
            hurt_crash(1u);
            return;
        }
    }

    if (g_pl.vz > 3 || g_pl.vz < -3 || g_pl.vx > 3 || g_pl.vx < -3) {
        g_pl.anim_tick++;
    }

    /* ---- Update 3D Objects & TRUE SOLID 3D AABB Collisions! ---- */
    int16_t px = g_pl.x >> 4;
    int16_t py = g_pl.y >> 4;
    pz = g_pl.z >> 4;
    int16_t crash_h = g_pl.ducking ? 9 : 15;
    uint8_t attacking = (uint8_t)(g_pl.spin_timer || g_pl.slide_timer || g_pl.invinc_timer || g_pl.slam_state >= 5u || slam_landed);

    for (uint8_t i = 0; i < STAGE_MAX_OBJS; i++) {
        WorldObj *o = &g_objs[i];
        uint8_t t = o->type;
        if (!t) continue;

        /* TNT Countdown! */
        if (t == OBJ_TNT && o->state > 0u) {
            o->state--;
            if (o->state == 40u) cp_sfx_tnt_tick(3u);
            else if (o->state == 24u) cp_sfx_tnt_tick(2u);
            else if (o->state == 10u) cp_sfx_tnt_tick(1u);
            else if (o->state == 0u) {
                explode_tnt(o);
                continue;
            }
        }

        /* Active Enemy Patrol & Giant Boulder Roll! */
        int16_t dz = o->z - pz;
        if (dz > -40 && dz < 220) {
            if (t == OBJ_CRAB || t == OBJ_TURTLE || t == OBJ_GUARD) {
                if ((g_game_tick & 1u) == 0u) {
                    o->x += o->vx;
                    if (o->x > 24 || o->x < -24) o->vx = -o->vx;
                }
            } else if (t == OBJ_BOULDER && dz < 165) {
                o->z -= 2;
                if ((g_game_tick & 7u) == 0u) g_shake = 2u;
                if (o->z < pz - 32) { o->type = OBJ_NONE; continue; }
            }
        }

        /* Belly Flop Shockwave smashes nearby crates & enemies on landing! */
        if (slam_landed) {
            int16_t sdz = o->z - pz;
            int16_t sdx = (int16_t)o->x - px;
            if (sdz > -18 && sdz < 18 && sdx > -18 && sdx < 18) {
                if (t >= OBJ_WOOD && t <= OBJ_CKPT) {
                    if (t == OBJ_TNT) explode_tnt(o);
                    else smash_crate(o);
                    continue;
                } else if (t == OBJ_CRAB || t == OBJ_TURTLE || t == OBJ_GUARD) {
                    o->type = OBJ_NONE;
                    g_pl.score += 150u;
                    cp_sfx_crate();
                    spawn_burst(64, 62, 12u);
                    continue;
                }
            }
        }

        /* ---- True 3D AABB Hitbox Check vs Crash! ---- */
        px = g_pl.x >> 4;
        py = g_pl.y >> 4;
        pz = g_pl.z >> 4;
        dz = o->z - pz;
        int16_t dx = (int16_t)o->x - px;

        if (t >= OBJ_WOOD && t <= OBJ_CKPT) {
            /* Proportional 3D crate box: half-w = 5, half-z = 4, height = 11!
             * Crash half-w = 4, half-z = 4 -> combined XZ overlap threshold = 9 (or 12 when spinning)! */
            int16_t lim_x = g_pl.spin_timer ? 13 : 9;
            int16_t lim_z = g_pl.spin_timer ? 12 : 8;
            int16_t c_bot = (int16_t)o->y;
            int16_t c_top = (int16_t)(o->y + 11u);

            if (dx > -lim_x && dx < lim_x && dz > -lim_z && dz < lim_z &&
                py < c_top && (py + crash_h) > c_bot) {

                /* 1. Attacking (Spin / Slide / Body Slam / Invincible) smashes crates! */
                if (attacking) {
                    if (t == OBJ_TNT) {
                        explode_tnt(o);
                    } else {
                        smash_crate(o);
                    }
                    continue;
                }

                /* 2. Stomping onto top of crate from above! */
                if (prev_py >= c_top - 3 && g_pl.vy <= 0) {
                    if (t == OBJ_TNT) {
                        g_pl.y = (int16_t)(c_top << 4);
                        g_pl.vy = 54;
                        g_pl.on_ground = 0u;
                        g_pl.flipping = 0u;
                        if (o->state == 0u) {
                            o->state = 45u;
                            cp_sfx_tnt_tick(3u);
                        }
                    } else if (t == OBJ_BOUNCE) {
                        g_pl.y = (int16_t)(c_top << 4);
                        g_pl.vy = 84; /* Super Bounce to reach aerial crates! */
                        g_pl.on_ground = 0u;
                        g_pl.flipping = 0u;
                        add_wumpa(2u);
                        cp_sfx_bounce();
                        if (o->vx > 1) o->vx--;
                        else smash_crate(o);
                    } else {
                        g_pl.y = (int16_t)(c_top << 4);
                        g_pl.vy = 50;
                        g_pl.on_ground = 0u;
                        g_pl.flipping = 0u;
                        smash_crate(o);
                    }
                    continue;
                }

                /* 3. Headbutting floating crate from underneath! */
                if (prev_py + crash_h <= c_bot + 3 && g_pl.vy > 0) {
                    g_pl.vy = -12;
                    if (t == OBJ_TNT) {
                        if (o->state == 0u) { o->state = 45u; cp_sfx_tnt_tick(3u); }
                    } else {
                        smash_crate(o);
                    }
                    continue;
                }

                /* 4. SOLID 3D PUSH-OUT (NEVER walk through crates from ANY direction!) */
                int16_t pen_x = lim_x - ((dx < 0) ? -dx : dx);
                int16_t pen_z = lim_z - ((dz < 0) ? -dz : dz);
                if (pen_x < pen_z) {
                    if (dx > 0) g_pl.x = (int16_t)(((int16_t)o->x - lim_x) << 4);
                    else        g_pl.x = (int16_t)(((int16_t)o->x + lim_x) << 4);
                    g_pl.vx = 0;
                } else {
                    if (dz > 0) g_pl.z = (int16_t)((o->z - lim_z) << 4);
                    else        g_pl.z = (int16_t)((o->z + lim_z) << 4);
                    g_pl.vz = 0;
                }
            }
            continue;
        }

        /* Non-crate objects (Wumpa, Portal, Enemies, Boulder) */
        int16_t dy = py - (int16_t)o->y;
        int16_t hit_r = g_pl.spin_timer ? 13 : 9;
        if (dz > -10 && dz < 10 && dx > -hit_r && dx < hit_r) {
            if (t == OBJ_WUMPA) {
                if (dy > -12 && dy < 15) {
                    o->type = OBJ_NONE;
                    add_wumpa(1u);
                    cp_sfx_wumpa();
                    spawn_burst(64, 56, 14u);
                }
            } else if (t == OBJ_PORTAL) {
                g_pl.won = 1u;
                g_pl.won_timer = 0u;
                g_pl.score += 500u + (uint16_t)g_pl.crates_hit * 25u;
                g_hud_dirty = 1u;
                cp_sfx_warp();
                cp_music_select(1u, 0u);
                return;
            } else if (t == OBJ_CRAB || t == OBJ_TURTLE || t == OBJ_GUARD) {
                if (dy > 14) continue;
                if (attacking) {
                    o->type = OBJ_NONE;
                    g_pl.score += 100u;
                    cp_sfx_crate();
                    spawn_burst(64, 60, 12u);
                } else if (t == OBJ_CRAB && !g_pl.on_ground && g_pl.vy < 0 && dy >= 3) {
                    o->type = OBJ_NONE;
                    g_pl.vy = 56;
                    g_pl.score += 100u;
                    cp_sfx_bounce();
                    spawn_burst(64, 60, 12u);
                } else {
                    hurt_crash(0u);
                }
            } else if (t == OBJ_BOULDER) {
                if (dy < 15) hurt_crash(0u);
            }
        }
    }

    /* Update particles */
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].life) continue;
        g_parts[i].sx += g_parts[i].vx;
        g_parts[i].sy += g_parts[i].vy;
        g_parts[i].vy += 4;
        g_parts[i].life--;
    }
}

/* ---- Auto-Flushing 3D Draw Stream (Unlimited 3D Geometry with only 512 B SRAM!) ---- */
#define DS_BUF_SIZE 896u

typedef struct {
    uint8_t  buf[DS_BUF_SIZE];
    uint16_t p;
} DrawStream;

static void ds_ensure(DrawStream *ds, uint8_t need) {
    if (ds->p + need >= DS_BUF_SIZE) {
        cp_send_draw_ops(ds->buf, ds->p);
        ds->p = 0u;
    }
}

static void put_u16_dec(char *dst, uint16_t v, uint8_t digits) {
    for (int8_t i = (int8_t)(digits - 1u); i >= 0; i--) {
        dst[i] = (char)('0' + (v % 10u));
        v /= 10u;
    }
}

static void ds_clip(DrawStream *ds, int16_t x, int16_t y, uint16_t w, uint16_t h) {
    ds_ensure(ds, 10u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_CLIP; b[p++] = 0u;
    b[p++] = (uint8_t)(x & 0xFFu); b[p++] = (uint8_t)((uint16_t)x >> 8);
    b[p++] = (uint8_t)(y & 0xFFu); b[p++] = (uint8_t)((uint16_t)y >> 8);
    b[p++] = (uint8_t)(w & 0xFFu); b[p++] = (uint8_t)(w >> 8);
    b[p++] = (uint8_t)(h & 0xFFu); b[p++] = (uint8_t)(h >> 8);
    ds->p = p;
}

static void ds_rect(DrawStream *ds, uint8_t col, int16_t x, int16_t y, uint16_t w, uint16_t h) {
    ds_ensure(ds, 10u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_RECT; b[p++] = col;
    b[p++] = (uint8_t)(x & 0xFFu); b[p++] = (uint8_t)((uint16_t)x >> 8);
    b[p++] = (uint8_t)(y & 0xFFu); b[p++] = (uint8_t)((uint16_t)y >> 8);
    b[p++] = (uint8_t)(w & 0xFFu); b[p++] = (uint8_t)(w >> 8);
    b[p++] = (uint8_t)(h & 0xFFu); b[p++] = (uint8_t)(h >> 8);
    ds->p = p;
}

static void ds_line(DrawStream *ds, uint8_t col, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    ds_ensure(ds, 10u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_LINE; b[p++] = col;
    int16_t v[4] = { x0, y0, x1, y1 };
    memcpy(b + p, v, 8u);
    ds->p = (uint16_t)(p + 8u);
}

static void ds_tri(DrawStream *ds, uint8_t col, int16_t x0, int16_t y0,
                   int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
    ds_ensure(ds, 14u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_TRI_FLAT; b[p++] = col;
    int16_t v[6] = { x0, y0, x1, y1, x2, y2 };
    memcpy(b + p, v, 12u);
    ds->p = (uint16_t)(p + 12u);
}

static void ds_quad(DrawStream *ds, uint8_t col,
                    int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                    int16_t x2, int16_t y2, int16_t x3, int16_t y3) {
    ds_ensure(ds, 20u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_POLY_FLAT; b[p++] = col; b[p++] = 0u; b[p++] = 4u;
    int16_t v[8] = { x0, y0, x1, y1, x2, y2, x3, y3 };
    memcpy(b + p, v, 16u);
    ds->p = (uint16_t)(p + 16u);
}

static void ds_mode7(DrawStream *ds, int16_t start_y, int16_t end_y,
                     int16_t cam_x, int16_t cam_y, int16_t cam_z, int16_t yaw, int16_t horiz_y) {
    ds_ensure(ds, 18u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_MODE7;
    b[p++] = SLOT_BILLBOARDS; /* TEX_FLOOR_M7 is at offset 0 (16x16)! */
    b[p++] = 16u;
    b[p++] = 0u;
    int16_t v[7] = { start_y, end_y, cam_x, cam_y, cam_z, yaw, horiz_y };
    memcpy(b + p, v, 14u);
    ds->p = (uint16_t)(p + 14u);
}

static void ds_tri_tex(DrawStream *ds, uint16_t toff, uint8_t tw, uint8_t th,
                       int16_t x0, int16_t y0, uint8_t u0, uint8_t v0,
                       int16_t x1, int16_t y1, uint8_t u1, uint8_t v1,
                       int16_t x2, int16_t y2, uint8_t u2, uint8_t v2) {
    ds_ensure(ds, 32u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_TRI_TEX;
    b[p++] = SLOT_BILLBOARDS;
    b[p++] = (uint8_t)(toff & 0xFFu); b[p++] = (uint8_t)(toff >> 8);
    b[p++] = tw; b[p++] = 0u;
    b[p++] = th; b[p++] = 0u;
    b[p++] = tw; b[p++] = 0u;
    b[p++] = 0u; b[p++] = 0u;
    b[p++] = TRITEX_WRAP; b[p++] = 0u;
    int16_t xy[6] = { x0, y0, x1, y1, x2, y2 };
    memcpy(b + p, xy, 12u); p += 12u;
    b[p++] = u0; b[p++] = v0;
    b[p++] = u1; b[p++] = v1;
    b[p++] = u2; b[p++] = v2;
    ds->p = p;
}

static void ds_quad_tex(DrawStream *ds, uint16_t toff, uint8_t tw, uint8_t th,
                        int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                        int16_t x2, int16_t y2, int16_t x3, int16_t y3) {
    uint8_t umax = (uint8_t)(tw - 1u);
    uint8_t vmax = (uint8_t)(th - 1u);
    ds_tri_tex(ds, toff, tw, th, x0, y0, 0u, 0u, x1, y1, umax, 0u, x2, y2, umax, vmax);
    ds_tri_tex(ds, toff, tw, th, x0, y0, 0u, 0u, x2, y2, umax, vmax, x3, y3, 0u, vmax);
}

static void ds_circle(DrawStream *ds, uint8_t col, int16_t cx, int16_t cy, uint8_t r) {
    if (r == 0u) return;
    ds_ensure(ds, 8u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_CIRCLE; b[p++] = col;
    b[p++] = 0u; /* flags: 0 = filled disc */
    b[p++] = r;
    b[p++] = (uint8_t)(cx & 0xFFu); b[p++] = (uint8_t)((uint16_t)cx >> 8);
    b[p++] = (uint8_t)(cy & 0xFFu); b[p++] = (uint8_t)((uint16_t)cy >> 8);
    ds->p = p;
}

static void ds_bb(DrawStream *ds, uint16_t off, uint8_t sw, uint8_t sh,
                  int16_t dx, int16_t dy, uint16_t dw, uint16_t dh, uint8_t flg) {
    if (dw < 2u || dh < 2u) return;
    if (dw > 64u) dw = 64u;
    if (dh > 64u) dh = 64u;
    if (dx + (int16_t)dw <= 0 || dx >= (int16_t)FB_W || dy + (int16_t)dh <= 8 || dy >= (int16_t)FB_H) return;
    ds_ensure(ds, 22u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_BILLBOARD_Z;
    b[p++] = SLOT_BILLBOARDS;
    b[p++] = (uint8_t)(off & 0xFFu); b[p++] = (uint8_t)(off >> 8);
    b[p++] = sw; b[p++] = 0u;
    b[p++] = sh; b[p++] = 0u;
    b[p++] = sw; b[p++] = 0u;
    b[p++] = (uint8_t)(dx & 0xFFu); b[p++] = (uint8_t)((uint16_t)dx >> 8);
    b[p++] = (uint8_t)(dy & 0xFFu); b[p++] = (uint8_t)((uint16_t)dy >> 8);
    b[p++] = (uint8_t)(dw & 0xFFu); b[p++] = (uint8_t)(dw >> 8);
    b[p++] = (uint8_t)(dh & 0xFFu); b[p++] = (uint8_t)(dh >> 8);
    b[p++] = 0u; b[p++] = 0u;
    b[p++] = (uint8_t)(BB_KEY_TRANS | flg);
    b[p++] = 0u;
    ds->p = p;
}

static void ds_spr(DrawStream *ds, int16_t dx, int16_t dy,
                   uint8_t sw, uint8_t sh, uint16_t soff, uint8_t sstride, uint8_t flg) {
    ds_ensure(ds, 16u);
    uint8_t *b = ds->buf; uint16_t p = ds->p;
    b[p++] = FB_OP_SPRITE;
    b[p++] = SLOT_SPRITES;
    b[p++] = (uint8_t)(SPR_TRANSP_4BPP | flg);
    b[p++] = 0u;
    b[p++] = (uint8_t)(dx & 0xFFu); b[p++] = (uint8_t)((uint16_t)dx >> 8);
    b[p++] = (uint8_t)(dy & 0xFFu); b[p++] = (uint8_t)((uint16_t)dy >> 8);
    b[p++] = sw; b[p++] = 0u;
    b[p++] = sh; b[p++] = 0u;
    b[p++] = (uint8_t)(soff & 0xFFu); b[p++] = (uint8_t)(soff >> 8);
    b[p++] = sstride; b[p++] = 0u;
    ds->p = p;
}

/* Ultra-fast ATmega644 hardware-MUL signed (a * iz) >> 8 (zero __mulsi3 calls!) */
static inline int16_t proj_scale(int16_t a, uint16_t iz) {
    uint8_t neg = 0u;
    uint16_t ua;
    if (a < 0) { neg = 1u; ua = (uint16_t)(-a); }
    else { ua = (uint16_t)a; }
    uint8_t al = (uint8_t)(ua & 0xFFu);
    uint8_t ah = (uint8_t)(ua >> 8);
    uint8_t zl = (uint8_t)(iz & 0xFFu);
    uint8_t zh = (uint8_t)(iz >> 8);
    uint16_t res = (uint16_t)(((uint16_t)al * zl) >> 8) + (uint16_t)((uint16_t)al * zh);
    if (ah) {
        res = (uint16_t)(res + (uint16_t)((uint16_t)ah * zl) + (uint16_t)(((uint16_t)ah * zh) << 8));
    }
    return neg ? (int16_t)(-(int16_t)res) : (int16_t)res;
}

/* Sample exact interpolated road curve X and elevation Y at any world Z! */
static void sample_road_interp(int16_t wz, uint8_t base_seg,
                               const int16_t *wx_seg, const int8_t *hy_seg,
                               int16_t *out_wx, int16_t *out_hy) {
    int16_t rel = wz - (int16_t)((uint16_t)base_seg << 4);
    if (rel < 0) rel = 0;
    uint8_t k = (uint8_t)(rel >> 4);
    uint8_t f = (uint8_t)(rel & 15);
    if (k >= DRAW_SEGS) {
        *out_wx = wx_seg[DRAW_SEGS];
        *out_hy = hy_seg[DRAW_SEGS];
        return;
    }
    *out_wx = (int16_t)(wx_seg[k] + ((((int16_t)wx_seg[k + 1] - wx_seg[k]) * (int16_t)f) >> 4));
    *out_hy = (int16_t)(hy_seg[k] + ((((int16_t)hy_seg[k + 1] - hy_seg[k]) * (int16_t)f) >> 4));
}

/* Render a TRUE PS1 TEXTURE-MAPPED 3D CUBIC CRATE (exact unified 3D projection!) */
static void emit_crate_3d(DrawStream *ds, const WorldObj *o,
                          int16_t cam_x, int16_t cam_y, int16_t cam_z, int8_t shake_y,
                          uint8_t base_seg, const int16_t *wx_seg, const int8_t *hy_seg) {
    int16_t zf = o->z - 4;
    int16_t zb = o->z + 4;
    int16_t dz_f = zf - cam_z;
    int16_t dz_b = zb - cam_z;
    if (dz_f < 10 || dz_b > 248) return;

    int16_t rwx_f, rhy_f, rwx_b, rhy_b;
    sample_road_interp(zf, base_seg, wx_seg, hy_seg, &rwx_f, &rhy_f);
    sample_road_interp(zb, base_seg, wx_seg, hy_seg, &rwx_b, &rhy_b);

    uint16_t iz_f = pgm_read_word(&g_inv_z_lut[(uint8_t)dz_f]);
    uint16_t iz_b = pgm_read_word(&g_inv_z_lut[(uint8_t)dz_b]);

    /* Exact unified 3D projection of front & back faces (10x10x8 cube!) */
    int16_t fx  = (int16_t)(64 + proj_scale((int16_t)(rwx_f + o->x - cam_x), iz_f));
    int16_t gyf = (int16_t)(HORIZON_Y + shake_y + proj_scale((int16_t)(cam_y - rhy_f), iz_f));
    int16_t fhw = proj_scale(5, iz_f);
    int16_t fh  = proj_scale(10, iz_f);
    if (fhw < 1) fhw = 1;
    if (fh < 2) fh = 2;
    int16_t fby = (int16_t)(gyf - proj_scale((int16_t)o->y, iz_f));
    int16_t fty = (int16_t)(fby - fh);
    int16_t flx = (int16_t)(fx - fhw);
    int16_t frx = (int16_t)(fx + fhw);

    int16_t bx  = (int16_t)(64 + proj_scale((int16_t)(rwx_b + o->x - cam_x), iz_b));
    int16_t gyb = (int16_t)(HORIZON_Y + shake_y + proj_scale((int16_t)(cam_y - rhy_b), iz_b));
    int16_t bhw = proj_scale(5, iz_b);
    int16_t bh  = proj_scale(10, iz_b);
    if (bhw < 1) bhw = 1;
    if (bh < 2) bh = 2;
    int16_t bby = (int16_t)(gyb - proj_scale((int16_t)o->y, iz_b));
    int16_t bty = (int16_t)(bby - bh);
    int16_t blx = (int16_t)(bx - bhw);
    int16_t brx = (int16_t)(bx + bhw);

    if (frx < 0 || flx >= (int16_t)FB_W || fby < 8 || bty >= (int16_t)FB_H) return;

    /* Ground contact shadow directly underneath crate (works for floating aerial crates too!) */
    if (gyf >= 8 && gyf < (int16_t)FB_H && fhw >= 3) {
        ds_quad(ds, 1u, blx, gyb, brx, gyb, frx, gyf, flx, gyf);
    }

    uint16_t boff = BB_OFF_CRATE_WOOD;
    uint16_t side_tex = BB_OFF_CRATE_WOOD;
    uint8_t top_c = 10u, side_c = 8u;
    if (o->type == OBJ_Q) {
        boff = BB_OFF_CRATE_Q;
    } else if (o->type == OBJ_TNT) {
        uint8_t lit = (o->state && (g_game_tick & 2u));
        boff = lit ? BB_OFF_CRATE_TNT_LIT : BB_OFF_CRATE_TNT;
        side_tex = boff;
        top_c = lit ? 14u : 12u;
        side_c = lit ? 12u : 4u;
    } else if (o->type == OBJ_BOUNCE) {
        boff = BB_OFF_CRATE_BOUNCE;
        side_tex = BB_OFF_CRATE_BOUNCE;
        top_c = 14u; side_c = 8u;
    } else if (o->type == OBJ_AKU) {
        boff = BB_OFF_CRATE_AKU;
    } else if (o->type == OBJ_CKPT) {
        boff = BB_OFF_CRATE_CKPT;
        side_tex = BB_OFF_CRATE_CKPT;
        top_c = 15u; side_c = 4u;
    }

    /* 1. Backface-culled 3D Side Wall (PS1 TRI_TEX when wide & close, crisp quad when thin/far!) */
    uint8_t use_tex = (dz_f <= 42);
    if (blx < flx) {
        if (use_tex && (flx - blx) >= 6) ds_quad_tex(ds, side_tex, BB_W_CRATE_WOOD, BB_H_CRATE_WOOD, blx, bty, flx, fty, flx, fby, blx, bby);
        else ds_quad(ds, side_c, blx, bty, flx, fty, flx, fby, blx, bby);
    } else if (brx > frx) {
        if (use_tex && (brx - frx) >= 6) ds_quad_tex(ds, side_tex, BB_W_CRATE_WOOD, BB_H_CRATE_WOOD, frx, fty, brx, bty, brx, bby, frx, fby);
        else ds_quad(ds, side_c, frx, fty, brx, bty, brx, bby, frx, fby);
    }

    /* 2. 3D Sunlit Top Lid (PS1 TRI_TEX wooden cross-brace when close & tall enough!) */
    if (bty < fty) {
        if (use_tex && (fty - bty) >= 5) ds_quad_tex(ds, side_tex, BB_W_CRATE_WOOD, BB_H_CRATE_WOOD, blx, bty, brx, bty, frx, fty, flx, fty);
        else ds_quad(ds, top_c, blx, bty, brx, bty, frx, fty, flx, fty);
    }

    /* 3. Crisp Front Crate Face Decal */
    ds_bb(ds, boff, BB_W_CRATE_WOOD, BB_H_CRATE_WOOD, flx, fty, (uint16_t)(frx - flx + 1), (uint16_t)(fh + 1), 0u);
}

/* Render a TRUE 3D TEXTURE-MAPPED OVERHEAD TEMPLE / JUNGLE ARCHWAY! */
static void emit_arch_3d(DrawStream *ds, uint8_t use_tex,
                         int16_t lx0, int16_t rx0, int16_t y0, uint16_t iz0,
                         int16_t lx1, int16_t rx1, int16_t y1, uint16_t iz1) {
    int16_t ph0 = proj_scale(38, iz0);
    int16_t ph1 = proj_scale(38, iz1);
    int16_t pw0 = proj_scale(8, iz0);
    int16_t bh0 = proj_scale(9, iz0);
    int16_t bh1 = proj_scale(9, iz1);
    if (pw0 < 2) pw0 = 2;
    if (bh0 < 2) bh0 = 2;
    if (bh1 < 1) bh1 = 1;

    uint8_t front_c = (g_stage == 0u || g_stage == 2u) ? 9u : 10u;
    uint8_t inner_c = (g_stage == 0u || g_stage == 2u) ? 8u : 4u;
    uint8_t trim_c  = (g_stage == 3u) ? 7u : 14u;
    uint16_t atex   = (g_stage == 0u) ? BB_OFF_CRATE_WOOD : BB_OFF_TEX_WALL;
    uint8_t  atw    = (g_stage == 0u) ? BB_W_CRATE_WOOD   : BB_W_TEX_WALL;

    int16_t top0 = (int16_t)(y0 - ph0), top1 = (int16_t)(y1 - ph1);
    int16_t bot0 = (int16_t)(top0 + bh0), bot1 = (int16_t)(top1 + bh1);

    /* 1. Left & Right Inner 3D Depth Faces of Pillars + crisp dark floor seam */
    ds_quad(ds, inner_c, lx1, top1, lx0, top0, lx0, y0, lx1, y1);
    ds_quad(ds, inner_c, rx0, top0, rx1, top1, rx1, y1, rx0, y0);
    ds_line(ds, 1u, lx1, y1, lx0, y0);
    ds_line(ds, 1u, rx1, y1, rx0, y0);

    /* 2. Shaded 3D Underside of Overhead Cross-Beam */
    ds_quad(ds, inner_c, lx1, bot1, rx1, bot1, rx0, bot0, lx0, bot0);

    /* 3. Front Pillar Faces (crisp shaded quads) & Overhead Lintel (PS1 TRI_TEX carved stone/timber when close!) */
    ds_quad(ds, front_c, (int16_t)(lx0 - pw0), top0, lx0, top0, lx0, y0, (int16_t)(lx0 - pw0), y0);
    ds_quad(ds, front_c, rx0, top0, (int16_t)(rx0 + pw0), top0, (int16_t)(rx0 + pw0), y0, rx0, y0);
    if (use_tex) {
        ds_quad_tex(ds, atex, atw, atw, (int16_t)(lx0 - pw0), top0, (int16_t)(rx0 + pw0), top0,
                    (int16_t)(rx0 + pw0), bot0, (int16_t)(lx0 - pw0), bot0);
    } else {
        ds_quad(ds, front_c, (int16_t)(lx0 - pw0), top0, (int16_t)(rx0 + pw0), top0,
                (int16_t)(rx0 + pw0), bot0, (int16_t)(lx0 - pw0), bot0);
    }
    ds_line(ds, 1u, (int16_t)(lx0 - pw0), bot0, (int16_t)(rx0 + pw0), bot0);
    int16_t mid_x = (int16_t)((lx0 + rx0) >> 1);
    int16_t kw = (int16_t)(pw0 >> 1);
    if (kw >= 2 && top0 >= 8 && bot0 < (int16_t)FB_H) {
        ds_rect(ds, trim_c, (int16_t)(mid_x - kw), (int16_t)(top0 + 1),
                (uint16_t)(kw * 2), (uint16_t)(bh0 > 2 ? bh0 - 2 : 1));
    }
}

/* Render a TRUE 3D MULTI-FACETED SHADED ROLLING BOULDER! */
static void emit_boulder_3d(DrawStream *ds, int16_t cx, int16_t gy, uint16_t iz) {
    uint8_t r = (uint8_t)proj_scale(11, iz);
    if (r < 3u) r = 3u;
    if (r > 26u) r = 26u;
    int16_t cy = (int16_t)(gy - r);
    if (cx + r < 0 || cx - r >= (int16_t)FB_W || gy < 8) return;

    ds_rect(ds, 1u, (int16_t)(cx - r), (int16_t)(gy - 2), (uint16_t)(r * 2u), 3u);
    ds_circle(ds, 1u, cx, cy, (uint8_t)(r + 1u));
    ds_circle(ds, 4u, cx, cy, r);
    ds_circle(ds, 8u, (int16_t)(cx - (r >> 3)), (int16_t)(cy - (r >> 3)), (uint8_t)((r * 5u) / 6u));
    ds_circle(ds, 9u, (int16_t)(cx - (r >> 2)), (int16_t)(cy - (r >> 2)), (uint8_t)((r * 3u) / 5u));
    if (r >= 6u) {
        ds_circle(ds, 10u, (int16_t)(cx - (r >> 2) - 1), (int16_t)(cy - (r >> 2) - 1), (uint8_t)(r / 3u));
        int8_t ph = (int8_t)((g_game_tick * 3u) % (uint16_t)(r * 2u)) - (int8_t)r;
        int16_t fy = (int16_t)(cy + (ph >> 1));
        int16_t fw = (int16_t)(r >> 1);
        ds_tri(ds, 1u, (int16_t)(cx - fw), fy, (int16_t)(cx + fw), (int16_t)(fy - 2),
               (int16_t)(cx + (fw >> 1)), (int16_t)(fy + 3));
    }
}

static void emit_crash_sprite(DrawStream *ds, int16_t crash_cx, int16_t ground_y, int16_t jump_px) {
    /* Iconic Crash 3D drop shadow directly on the ground (shrinks with jump height, vanishes over pits!) */
    if (!seg_is_pit(g_pl.z >> 4)) {
        uint8_t sw = (jump_px > 14) ? 9u : ((jump_px > 5) ? 12u : 15u);
        ds_rect(ds, 1u, (int16_t)(crash_cx - (sw >> 1)), (int16_t)(ground_y - 2), sw, 3u);
    }

    if (g_pl.invuln & 2u) return;

    int16_t cy = (int16_t)(ground_y - jump_px);
    uint8_t moving = (uint8_t)(g_pl.vz > 3 || g_pl.vz < -3 || g_pl.vx > 3 || g_pl.vx < -3);
    if (g_pl.spin_timer) {
        ds_rect(ds, 14u, (int16_t)(crash_cx - 11), (int16_t)(cy - 3), 22u, 2u);
        uint16_t sp = (g_game_tick & 1u) ? SPR_OFF_CRASH_SPIN2 : SPR_OFF_CRASH_SPIN1;
        ds_spr(ds, (int16_t)(crash_cx - 10), (int16_t)(cy - 20), 20u, 20u, sp, 10u, 0u);
    } else if (g_pl.slam_state > 0u) {
        ds_spr(ds, (int16_t)(crash_cx - 10), (int16_t)(cy - 16), 20u, 16u, SPR_OFF_CRASH_SLAM, 10u, 0u);
    } else if (g_pl.slide_timer > 0u) {
        uint8_t sfl = (g_pl.facing == DIR_LEFT) ? SPR_FLIP_X : 0u;
        ds_spr(ds, (int16_t)(crash_cx - 10), (int16_t)(cy - 14), 20u, 14u, SPR_OFF_CRASH_SLIDE, 10u, sfl);
    } else if (g_pl.ducking) {
        uint8_t dfl = (g_pl.facing == DIR_LEFT) ? SPR_FLIP_X : 0u;
        ds_spr(ds, (int16_t)(crash_cx - 9), (int16_t)(cy - 14), 18u, 14u, SPR_OFF_CRASH_DUCK, 9u, dfl);
    } else if (!g_pl.on_ground && g_pl.flipping) {
        /* Directional Tucked Ninja Flip Jump! */
        uint16_t fp = ((g_game_tick >> 1) & 1u) ? SPR_OFF_CRASH_FLIP2 : SPR_OFF_CRASH_FLIP1;
        uint8_t ffl = (g_pl.facing == DIR_LEFT) ? SPR_FLIP_X : 0u;
        ds_spr(ds, (int16_t)(crash_cx - 9), (int16_t)(cy - 18), 18u, 18u, fp, 9u, ffl);
    } else if (!g_pl.on_ground) {
        /* Upright Straight-Up Jump (turns left/right if steered mid-air!) */
        ds_spr(ds, (int16_t)(crash_cx - 9), (int16_t)(cy - 22), 18u, 22u, SPR_OFF_CRASH_JUMP, 9u,
               (g_pl.facing == DIR_LEFT) ? SPR_FLIP_X : 0u);
    } else if (g_pl.won) {
        uint16_t wp = ((g_game_tick >> 2) & 1u) ? SPR_OFF_CRASH_WIN : SPR_OFF_CRASH_FRONT_IDLE;
        ds_spr(ds, (int16_t)(crash_cx - 9), (int16_t)(cy - 22), 18u, 22u, wp, 9u, 0u);
    } else {
        uint16_t poff = SPR_OFF_CRASH_BACK_IDLE;
        uint8_t fl = 0u;
        uint8_t step = (g_pl.anim_tick >> 2) & 3u;
        if (g_pl.facing == DIR_RIGHT || g_pl.facing == DIR_LEFT) {
            fl = (g_pl.facing == DIR_LEFT) ? SPR_FLIP_X : 0u;
            if (!moving) poff = SPR_OFF_CRASH_SIDE_IDLE;
            else if (step == 0u) poff = SPR_OFF_CRASH_SIDE_RUN1;
            else if (step == 2u) poff = SPR_OFF_CRASH_SIDE_RUN2;
            else poff = SPR_OFF_CRASH_SIDE_IDLE;
        } else if (g_pl.facing == DIR_FRONT) {
            if (!moving) poff = SPR_OFF_CRASH_FRONT_IDLE;
            else if (step == 0u) { poff = SPR_OFF_CRASH_FRONT_RUN; fl = 0u; }
            else if (step == 2u) { poff = SPR_OFF_CRASH_FRONT_RUN; fl = SPR_FLIP_X; }
            else poff = SPR_OFF_CRASH_FRONT_IDLE;
        } else {
            if (!moving) poff = SPR_OFF_CRASH_BACK_IDLE;
            else if (step == 0u) { poff = SPR_OFF_CRASH_BACK_RUN; fl = 0u; }
            else if (step == 2u) { poff = SPR_OFF_CRASH_BACK_RUN; fl = SPR_FLIP_X; }
            else poff = SPR_OFF_CRASH_BACK_IDLE;
        }
        ds_spr(ds, (int16_t)(crash_cx - 9), (int16_t)(cy - 22), 18u, 22u, poff, 9u, fl);
    }

    if (g_pl.aku_level > 0u || g_pl.invinc_timer > 0u) {
        int16_t ax = (int16_t)(crash_cx + 11);
        int16_t ay = (int16_t)(cy - 22 + (((g_game_tick >> 2) & 1u) ? -2 : 0));
        if (ax > 114) ax = (int16_t)(crash_cx - 21);
        ds_spr(ds, ax, ay, 12u, 14u, SPR_OFF_AKU_MASK, 6u, 0u);
    }
}

static void render_frame_3d(void) {
    static DrawStream ds;
    ds.p = 0u;

    int8_t shake_y = (g_shake && (g_game_tick & 1u)) ? 2 : 0;
    int16_t pz = g_pl.z >> 4;
    int16_t cam_z = pz - 32;
    if (cam_z < 0) cam_z = 0;
    uint8_t base_seg = (uint8_t)(cam_z >> 4);
    int16_t sub_z = cam_z & 15;
    int16_t cam_x = ((g_pl.x >> 4) * 3) >> 2;

    /* 1. Hardware clip 3D viewport to y=8..83 so tall arches/crates NEVER touch HUD! */
    ds_clip(&ds, 0, 8, FB_W, (uint16_t)(FB_H - 8u));

    /* Sky + Horizon Glow (sleek widescreen 128x84 framing!) */
    ds_rect(&ds, 0u, 0, 8, FB_W, 13u);
    ds_rect(&ds, 3u, 0, 21, FB_W, 14u);

    int8_t cur_cdx, cur_hy; uint8_t cur_fl;
    get_seg(base_seg, &cur_cdx, &cur_hy, &cur_fl);
    /* Only run full-screen MODE7 valley floor when a Pit Gap or Suspension Bridge is in view! */
    uint8_t has_abyss = 0u;
    for (uint8_t ck = 0; ck < DRAW_SEGS; ck++) {
        int8_t t1, t2; uint8_t tf;
        get_seg((uint8_t)(base_seg + ck), &t1, &t2, &tf);
        if (tf & 3u) { has_abyss = 1u; break; }
    }
    if (has_abyss) {
        ds_mode7(&ds, 35, FB_H,
                 (int16_t)(cam_z * 12), (int16_t)(cam_x * 6), 36,
                 (int16_t)(cur_cdx * 180), (int16_t)(25 + shake_y));
    } else {
        ds_rect(&ds, (g_stage == 0u || g_stage == 3u) ? 6u : 4u, 0, 35, FB_W, (uint16_t)(FB_H - 35u));
    }

    /* Drifting Parallax Sky Clouds */
    int16_t bg_pan = (int16_t)(-(cam_x >> 2) - cur_cdx);
    if (g_stage != 3u) {
        int16_t c1 = (int16_t)(((18 + bg_pan + (int16_t)(g_game_tick >> 3)) & 127));
        int16_t c2 = (int16_t)(((82 + bg_pan + (int16_t)(g_game_tick >> 3)) & 127));
        ds_rect(&ds, 2u, c1, 11, 18u, 3u);
        ds_rect(&ds, 2u, (int16_t)(c1 + 4), 9, 10u, 2u);
        ds_rect(&ds, 2u, c2, 14, 14u, 3u);
    }

    /* 2. Distant Twin-Shaded 3D Volcanic Peaks / Mesas / Castle Spires */
    int16_t peaks[3] = { (int16_t)(24 + bg_pan), (int16_t)(68 + bg_pan), (int16_t)(112 + bg_pan) };
    uint8_t phs[3]   = { 14u, 18u, 12u };
    for (uint8_t m = 0; m < 3u; m++) {
        int16_t px = peaks[m];
        int16_t top = (int16_t)(35 - phs[m] + shake_y);
        ds_tri(&ds, 5u, (int16_t)(px - 26), 35, px, top, (int16_t)(px + 4), 35);
        ds_tri(&ds, 4u, px, top, (int16_t)(px + 26), 35, (int16_t)(px + 4), 35);
    }

    /* 3. Compute UNIFIED Exact 3D Corridor Slices (NO +12 offset mismatch -> 100% pixel-aligned boxes!) */
    int16_t wx_seg[DRAW_SEGS + 1];
    int8_t  hy_seg[DRAW_SEGS + 1];
    int16_t sx_c[DRAW_SEGS + 1];
    int16_t sy_g[DRAW_SEGS + 1];
    int16_t r_hw[DRAW_SEGS + 1];
    int16_t w_hw[DRAW_SEGS + 1];
    int16_t w_ht[DRAW_SEGS + 1];
    uint8_t seg_fl[DRAW_SEGS + 1];
    uint16_t inv_s[DRAW_SEGS + 1];

    int16_t acc_x = 0;
    int16_t ddx = 0;
    for (uint8_t k = 0; k <= DRAW_SEGS; k++) {
        uint8_t sidx = (uint8_t)(base_seg + k);
        int8_t cdx, hy; uint8_t fl;
        get_seg(sidx, &cdx, &hy, &fl);
        seg_fl[k] = fl;
        hy_seg[k] = hy;
        if (k > 0u) {
            ddx += cdx;
            acc_x += (ddx >> 2);
        }
        wx_seg[k] = acc_x;
    }

    /* Exact camera elevation anchored to Crash's road height at pz! */
    int16_t pl_rwx, pl_rhy;
    sample_road_interp(pz, base_seg, wx_seg, hy_seg, &pl_rwx, &pl_rhy);
    int16_t cam_y = (int16_t)(29 + pl_rhy + (g_pl.y >> 5));
    /* Shift world curves so Crash's current road center stays anchored cleanly under cam_x! */
    for (uint8_t k = 0; k <= DRAW_SEGS; k++) {
        wx_seg[k] = (int16_t)(wx_seg[k] - pl_rwx);
        int16_t dz = (int16_t)((int16_t)k * SEG_LEN - sub_z);
        if (dz < 10) dz = 10;
        if (dz > 255) dz = 255;
        uint16_t iz = pgm_read_word(&g_inv_z_lut[(uint8_t)dz]);
        inv_s[k] = iz;

        sx_c[k] = (int16_t)(64 + proj_scale((int16_t)(wx_seg[k] - cam_x), iz));
        sy_g[k] = (int16_t)(HORIZON_Y + shake_y + proj_scale((int16_t)(cam_y - hy_seg[k]), iz));
        r_hw[k] = proj_scale(ROAD_HALF_W, iz);
        w_hw[k] = proj_scale(WALL_OUTER_W, iz);
        w_ht[k] = proj_scale(20, iz);
    }

    /* Compute Crash's EXACT unified 3D screen position at dz = 32! */
    uint16_t iz_p = pgm_read_word(&g_inv_z_lut[32]);
    int16_t crash_cx = (int16_t)(64 + proj_scale((int16_t)((g_pl.x >> 4) - cam_x), iz_p));
    int16_t crash_gy = (int16_t)(HORIZON_Y + shake_y + proj_scale((int16_t)(cam_y - pl_rhy), iz_p));
    int16_t jump_px  = proj_scale((int16_t)(g_pl.y >> 4), iz_p);
    uint8_t crash_drawn = 0u;
    uint8_t pl_seg = (uint8_t)(pz >> 4);

    /* Single-pass O(N) object bucketing into visible segments (eliminates 1,152-iter scan!) */
    uint8_t seg_objs[DRAW_SEGS][8];
    uint8_t seg_cnt[DRAW_SEGS];
    memset(seg_cnt, 0, sizeof(seg_cnt));
    for (uint8_t i = 0; i < STAGE_MAX_OBJS; i++) {
        WorldObj *o = &g_objs[i];
        if (!o->type) continue;
        int16_t dz = o->z - cam_z;
        if (dz < 12 || dz > 240) continue;
        uint8_t os = (uint8_t)(o->z >> 4);
        if (os < base_seg) continue;
        uint8_t sk = (uint8_t)(os - base_seg);
        if (sk < DRAW_SEGS && seg_cnt[sk] < 8u) {
            seg_objs[sk][seg_cnt[sk]++] = i;
        }
    }

    /* 4. Painter's Algorithm Back-to-Front: PS1 TRI_TEX Road, Walls, Pit Cliffs, Arches, Objects & Crash! */
    for (int8_t k = (int8_t)(DRAW_SEGS - 1); k >= 0; k--) {
        uint8_t sidx = (uint8_t)(base_seg + (uint8_t)k);
        uint8_t fl = seg_fl[k];
        uint8_t alt = sidx & 1u;
        uint8_t near_tex = (k == 1 || k == 2);

        int16_t lx0 = sx_c[k]     - r_hw[k],     rx0 = sx_c[k]     + r_hw[k],     y0 = sy_g[k];
        int16_t lx1 = sx_c[k + 1] - r_hw[k + 1], rx1 = sx_c[k + 1] + r_hw[k + 1], y1 = sy_g[k + 1];

        /* Left & Right 3D Sloped Canyon / Jungle Walls (PS1 TRI_TEX masonry on huge near wall!) */
        if (k == 1 && g_stage != 0u) {
            ds_quad_tex(&ds, BB_OFF_TEX_WALL, BB_W_TEX_WALL, BB_H_TEX_WALL,
                        (int16_t)(sx_c[k + 1] - w_hw[k + 1]), (int16_t)(y1 - w_ht[k + 1]),
                        lx1, y1, lx0, y0,
                        (int16_t)(sx_c[k] - w_hw[k]), (int16_t)(y0 - w_ht[k]));
            ds_quad_tex(&ds, BB_OFF_TEX_WALL, BB_W_TEX_WALL, BB_H_TEX_WALL,
                        rx1, y1,
                        (int16_t)(sx_c[k + 1] + w_hw[k + 1]), (int16_t)(y1 - w_ht[k + 1]),
                        (int16_t)(sx_c[k] + w_hw[k]), (int16_t)(y0 - w_ht[k]),
                        rx0, y0);
        } else {
            uint8_t wall_c = alt ? 7u : 6u;
            ds_quad(&ds, wall_c,
                    (int16_t)(sx_c[k + 1] - w_hw[k + 1]), (int16_t)(y1 - w_ht[k + 1]),
                    lx1, y1, lx0, y0,
                    (int16_t)(sx_c[k] - w_hw[k]), (int16_t)(y0 - w_ht[k]));
            ds_quad(&ds, wall_c,
                    rx1, y1,
                    (int16_t)(sx_c[k + 1] + w_hw[k + 1]), (int16_t)(y1 - w_ht[k + 1]),
                    (int16_t)(sx_c[k] + w_hw[k]), (int16_t)(y0 - w_ht[k]),
                    rx0, y0);
        }

        /* 3D Perspective Road, Wooden Suspension Bridge, or Pit Chasm (revealing MODE7 floor below!) */
        if (fl & 1u) {
            /* Pit gap: leaves the scrolling MODE7 3D floor visible below, plus a 3D vertical cliff wall! */
            if (!(seg_fl[k + 1] & 1u)) {
                int16_t drop = proj_scale(18, inv_s[k + 1]);
                if (drop < 4) drop = 4;
                if (near_tex) {
                    ds_quad_tex(&ds, BB_OFF_TEX_WALL, BB_W_TEX_WALL, BB_H_TEX_WALL,
                                lx1, y1, rx1, y1, rx1, (int16_t)(y1 + drop), lx1, (int16_t)(y1 + drop));
                } else {
                    ds_quad(&ds, 4u, lx1, y1, rx1, y1, rx1, (int16_t)(y1 + drop), lx1, (int16_t)(y1 + drop));
                }
                ds_line(&ds, 10u, lx1, y1, rx1, y1);
            }
        } else if (fl & 2u) {
            /* Textured Wooden Suspension Bridge suspended over the MODE7 3D valley! */
            if (near_tex) {
                ds_quad_tex(&ds, BB_OFF_CRATE_WOOD, BB_W_CRATE_WOOD, BB_H_CRATE_WOOD,
                            (int16_t)(lx1 + 4), y1, (int16_t)(rx1 - 4), y1,
                            (int16_t)(rx0 - 4), y0, (int16_t)(lx0 + 4), y0);
            } else {
                ds_quad(&ds, alt ? 10u : 9u,
                        (int16_t)(lx1 + 4), y1, (int16_t)(rx1 - 4), y1,
                        (int16_t)(rx0 - 4), y0, (int16_t)(lx0 + 4), y0);
            }
            ds_line(&ds, 1u, (int16_t)(lx0 + 4), y0, (int16_t)(rx0 - 4), y0);
        } else {
            /* PS1 TRI_TEX Cobblestone / Jungle Trail on closest 5 segments, fast alternating bands afar! */
            if (near_tex) {
                ds_quad_tex(&ds, BB_OFF_TEX_ROAD, BB_W_TEX_ROAD, BB_H_TEX_ROAD,
                            lx1, y1, rx1, y1, rx0, y0, lx0, y0);
            } else {
                ds_quad(&ds, alt ? 9u : 8u, lx1, y1, rx1, y1, rx0, y0, lx0, y0);
            }
            if (k <= 3) {
                uint8_t curb_c = (g_stage == 3u) ? 7u : 10u;
                ds_line(&ds, curb_c, lx1, y1, lx0, y0);
                ds_line(&ds, curb_c, rx1, y1, rx0, y0);
            }
        }

        /* Side 3D Palms / Tiki Pillars */
        if (!(fl & 4u) && (sidx & 1u) == 0u && k >= 1 && k <= (int8_t)(DRAW_SEGS - 2u)) {
            uint16_t iz = inv_s[k];
            uint8_t is_palm = (g_stage == 0u);
            uint16_t off = is_palm ? BB_OFF_PALM_TREE : BB_OFF_TIKI_PILLAR;
            uint8_t  sw  = is_palm ? BB_W_PALM_TREE   : BB_W_TIKI_PILLAR;
            uint8_t  sh  = is_palm ? BB_H_PALM_TREE   : BB_H_TIKI_PILLAR;
            uint16_t dw  = (uint16_t)proj_scale(sw, iz);
            uint16_t dh  = (uint16_t)proj_scale(sh, iz);
            int16_t side_off = proj_scale((int16_t)(ROAD_HALF_W + 9), iz);
            int16_t sx = ((sidx & 2u) == 0u) ? (int16_t)(sx_c[k] - side_off) : (int16_t)(sx_c[k] + side_off);
            ds_bb(&ds, off, sw, sh, (int16_t)(sx - (int16_t)(dw >> 1)), (int16_t)(y0 - (int16_t)dh),
                  dw, dh, ((sidx & 2u) == 0u) ? 0u : BB_FLIP_X);
        }

        /* Draw 3D objects bucketed in segment `k`, depth-interleaved with Crash! */
        uint8_t n_ob = seg_cnt[(uint8_t)k];
        for (uint8_t zhalf = 0u; zhalf < 2u; zhalf++) {
            /* zhalf=0: objects at o->z >= pz (behind Crash); zhalf=1: objects at o->z < pz (in front of Crash!) */
            if (zhalf == 1u && sidx == pl_seg && !crash_drawn) {
                emit_crash_sprite(&ds, crash_cx, crash_gy, jump_px);
                crash_drawn = 1u;
            }
            if (n_ob == 0u) continue;
            for (uint8_t pass = 0; pass < 2u; pass++) {
                for (uint8_t bi = 0; bi < n_ob; bi++) {
                    uint8_t i = seg_objs[(uint8_t)k][bi];
                    WorldObj *o = &g_objs[i];
                    if (zhalf == 0u && o->z < pz) continue;
                    if (zhalf == 1u && o->z >= pz) continue;
                    if ((pass == 0u && o->y > 0u) || (pass == 1u && o->y == 0u)) continue;

                    int16_t dz = o->z - cam_z;

                    if (o->type >= OBJ_WOOD && o->type <= OBJ_CKPT) {
                        emit_crate_3d(&ds, o, cam_x, cam_y, cam_z, shake_y, base_seg, wx_seg, hy_seg);
                    } else if (o->type == OBJ_BOULDER) {
                        int16_t rwx, rhy;
                        sample_road_interp(o->z, base_seg, wx_seg, hy_seg, &rwx, &rhy);
                        uint16_t iz = pgm_read_word(&g_inv_z_lut[(uint8_t)dz]);
                        int16_t ox = (int16_t)(64 + proj_scale((int16_t)(rwx + o->x - cam_x), iz));
                        int16_t gy = (int16_t)(HORIZON_Y + shake_y + proj_scale((int16_t)(cam_y - rhy), iz));
                        emit_boulder_3d(&ds, ox, gy, iz);
                    } else {
                        int16_t rwx, rhy;
                        sample_road_interp(o->z, base_seg, wx_seg, hy_seg, &rwx, &rhy);
                        uint16_t iz = pgm_read_word(&g_inv_z_lut[(uint8_t)dz]);
                        int16_t ox = (int16_t)(64 + proj_scale((int16_t)(rwx + o->x - cam_x), iz));
                        int16_t ground_y = (int16_t)(HORIZON_Y + shake_y + proj_scale((int16_t)(cam_y - rhy), iz));
                        int16_t bob = (o->type == OBJ_WUMPA) ? (((g_game_tick + i * 3u) & 8u) ? 3 : 1) : 0;
                        int16_t oy = (int16_t)(ground_y - proj_scale((int16_t)(o->y + bob), iz));

                        uint16_t boff = BB_OFF_WUMPA;
                        uint8_t  bw = BB_W_WUMPA, bh = BB_H_WUMPA, bfl = 0u;
                        if (o->type == OBJ_CRAB) {
                            boff = BB_OFF_CRAB; bw = BB_W_CRAB; bh = BB_H_CRAB; bfl = (g_game_tick & 4u) ? BB_FLIP_X : 0u;
                        } else if (o->type == OBJ_TURTLE) {
                            boff = BB_OFF_TURTLE; bw = BB_W_TURTLE; bh = BB_H_TURTLE; bfl = (o->vx > 0) ? BB_FLIP_X : 0u;
                        } else if (o->type == OBJ_GUARD) {
                            boff = BB_OFF_GUARD; bw = BB_W_GUARD; bh = BB_H_GUARD; bfl = (g_game_tick & 8u) ? BB_FLIP_X : 0u;
                        } else if (o->type == OBJ_PORTAL) {
                            boff = BB_OFF_PORTAL; bw = BB_W_PORTAL; bh = BB_H_PORTAL; bfl = (g_game_tick & 2u) ? BB_FLIP_X : 0u;
                        }
                        uint16_t dw = (uint16_t)proj_scale(bw, iz);
                        uint16_t dh = (uint16_t)proj_scale(bh, iz);

                        if (dw >= 4u && ground_y >= 8 && ground_y < (int16_t)FB_H) {
                            uint16_t sw_sh = (uint16_t)((dw * 2u) / 3u);
                            ds_rect(&ds, 1u, (int16_t)(ox - (int16_t)(sw_sh >> 1)), (int16_t)(ground_y - 1), sw_sh, 2u);
                        }
                        ds_bb(&ds, boff, bw, bh, (int16_t)(ox - (int16_t)(dw >> 1)), (int16_t)(oy - (int16_t)dh), dw, dh, bfl);
                    }
                }
            }
        }

        /* TRUE 3D TEXTURED OVERHEAD ARCHWAY! */
        if ((fl & 4u) && k >= 2 && k <= (int8_t)(DRAW_SEGS - 2u)) {
            emit_arch_3d(&ds, (uint8_t)(k <= 2), lx0, rx0, y0, inv_s[k], lx1, rx1, y1, inv_s[k + 1]);
        }

        if (sidx == pl_seg && !crash_drawn) {
            emit_crash_sprite(&ds, crash_cx, crash_gy, jump_px);
            crash_drawn = 1u;
        }
    }

    if (!crash_drawn) {
        emit_crash_sprite(&ds, crash_cx, crash_gy, jump_px);
    }

    /* 6. Splinter / Wumpa / TNT Explosion Particles */
    for (uint8_t i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].life) continue;
        int16_t sx = g_parts[i].sx >> 4;
        int16_t sy = g_parts[i].sy >> 4;
        if (sx < 0 || sx >= (int16_t)FB_W || sy < 8 || sy >= (int16_t)FB_H) continue;
        ds_rect(&ds, g_parts[i].col, sx, sy, 3u, 3u);
    }

    /* 7. Reset clip & emit Top HUD Strip only when HUD text changes! */
    ds_clip(&ds, 0, 0, 0u, 0u);
    if (g_hud_dirty) {
        g_hud_dirty = 0u;
        ds_rect(&ds, 1u, 0, 0, FB_W, 8u);
        ds_ensure(&ds, 20u);
        uint8_t *b = ds.buf; uint16_t p = ds.p;
        b[p++] = FB_OP_TEXT_GRID;
        b[p++] = SLOT_HUD_TEXT;
        b[p++] = 0u; b[p++] = 0u;
        b[p++] = SLOT_FONT;
        b[p++] = 25u; b[p++] = 1u;
        b[p++] = 5u; b[p++] = 6u;
        b[p++] = 4u; b[p++] = 6u;
        b[p++] = 32u; b[p++] = 6u;
        b[p++] = 14u;
        b[p++] = 1u;
        b[p++] = 0u;
        b[p++] = 2u; b[p++] = 0u;
        b[p++] = 1u; b[p++] = 0u;
        ds.p = p;
    }

    /* Flush final chunk + stream dirty RLE rows into SPI RAM back buffer! */
    (void)cp_draw_and_stream_frame(ds.buf, ds.p);
}

static void refresh_hud_string(void) {
    static char prev_hud[36];
    static uint8_t hud_inited = 0;
    static const char k_snames[4][4] PROGMEM = { "NSB", "TMP", "BLD", "CTX" };
    char hud[36];
    memset(hud, ' ', sizeof(hud));

    if (g_pl.won) {
        if (g_stage + 1u < NUM_STAGES) {
            memcpy(hud + 0, "STAGE 1 CLEAR! B:00/00   ", 25);
            hud[6] = (char)('1' + g_stage);
            put_u16_dec(hud + 17, g_pl.crates_hit, 2);
            put_u16_dec(hud + 20, g_pl.crates_total, 2);
        } else {
            memcpy(hud + 0, "ISLAND SAVED! CRASH WINS!", 25);
        }
    } else {
        /* "NSB W:00 B:00/12 L3 F30 *" -> 25 crisp chars */
        hud[0] = (char)pgm_read_byte(&k_snames[g_stage][0]);
        hud[1] = (char)pgm_read_byte(&k_snames[g_stage][1]);
        hud[2] = (char)pgm_read_byte(&k_snames[g_stage][2]);
        memcpy(hud + 4, "W:", 2);
        put_u16_dec(hud + 6, g_pl.wumpa, 2);
        memcpy(hud + 9, "B:", 2);
        put_u16_dec(hud + 11, g_pl.crates_hit, 2);
        hud[13] = '/';
        put_u16_dec(hud + 14, g_pl.crates_total, 2);
        hud[17] = 'L';
        hud[18] = (char)('0' + g_pl.lives);
        hud[20] = 'F';
        put_u16_dec(hud + 21, g_fps_disp, 2);
        if (g_pl.aku_level) hud[24] = '*';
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
    if (pgm_read_byte(&k_uzecrash_rom_id[0]) != 'U') {
        for (;;) { }
    }

    if (!cp_init_and_upload()) {
        uint8_t err_pal[16];
        memcpy_P(err_pal, &g_palettes_rgb332[0], 16);
        err_pal[0] = 0x07u;
        cp_set_palette(err_pal);
        for (;;) { }
    }

    load_stage(0u, 1u, 0u);
    g_fps_start_ntsc = g_frame_counter;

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

        /* Start render IMMEDIATELY at the top of VBlank so CMD_FB_DRAW transmits at
         * full 3.58 Mbaud (no active-line TX stall!) and the first 35+ dirty rows blast
         * directly into SPI RAM during VBlank at 100% CPU! */
        render_frame_3d();

        /* Top off 15.7 kHz audio ring right after streaming (uses leftover VBlank for free!) */
        cp_service_audio();

        /* Wait for next VBlank edge (scanline 232!) so render_frame_3d ALWAYS gets
         * the FULL 70-scanline VBlank window for zero-stall 3.58 Mbaud draw TX! */
        while ((int8_t)(g_vb_start_cnt - next_vb) < 0) {
            if (cp_in_safe_vblank()) cp_service_audio();
        }
        while (!cp_in_safe_vblank()) { }
        g_fb_front_idx ^= 1u;

        /* Lock ceiling to smooth 30 FPS (+2 NTSC frames) WITHOUT the 30->15 FPS cliff! */
        next_vb = (uint8_t)(g_vb_start_cnt + 2u);

        g_fps_frames++;
        uint16_t elapsed_ntsc = (uint16_t)(g_frame_counter - g_fps_start_ntsc);
        if (elapsed_ntsc >= 60u) {
            g_fps_disp = (uint8_t)(((uint32_t)g_fps_frames * 60UL + (elapsed_ntsc >> 1)) / elapsed_ntsc);
            g_fps_frames = 0;
            g_fps_start_ntsc = g_frame_counter;
        }
    }
}
