/*
 * pool_ccc_main.c - 3D Billiards Coprocessor Edition (256-color RGB332 3D).
 *
 * ATmega644 owns:
 *   - Cycle-exact 192x112 256-color 4x4 CCC NTSC video kernel (video_ccc.S)
 *   - Zero-tear double-buffered 128 KiB SPI RAM scanout (FB0/FB1)
 *   - 15,734 Hz 8-bit PWM procedural billiard SFX (pool_ccc_audio.c)
 *   - Dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard (pool_pad.c)
 *   - Deterministic 8-ball physics & WPA pockets (uze_billiards.c)
 *   - Native UzeNet v4 multiplayer + keyboard chat (pool_net.c over 1.79 Mbaud PA7 mux)
 *
 * ESP8266 Coprocessor owns:
 *   - Full 360-degree 3D textured mahogany table + lit emerald baize felt
 *   - 16 true 3D rolling, glossy, specular-highlighted spheres (COPROC_FB_OP_SPHERE_Z)
 *   - 3D tapered cue stick, aim laser, ghost cue ball, and 256-color overlays
 *   - Delta-compressed 4x4 CCC streaming (COPROC_FB_PACK_CCC | READ_DELTA)
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "pool_ccc_config.h"
#include "pool_spiram.h"
#include "pool_ccc_audio.h"
#include "pool_pad.h"
#include "pool_coproc_link.h"
#include "pool_ccc_hud.h"
#include "pool_3d_render.h"
#include "../uze_billiards.h"
#include "../pool_math_tables.h"
#include "../pool_net.h"

/* Official UzeNet ROM release identity marker (20 bytes in Flash) */
typedef struct __attribute__((packed)) {
    char     magic[8];
    char     rom_id[8];
    uint32_t build;
} UzenetRomIdentityMarker;

static const UzenetRomIdentityMarker g_uzenet_rom_id PROGMEM __attribute__((used)) = {
    { 'U','Z','R','O','M','I','D','1' },
    { '3','D','B','I','L','L','R','D' },
    11UL
};

/* ==================== Shared Globals with video_ccc.S ==================== */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_spi_enable = 0;
volatile uint8_t  g_video_mode = 0;
volatile uint8_t  g_in_stream_mode = 1;
uint8_t           g_jitter_base = 255;
uint8_t           g_spi_trash[48];
uint8_t           ccc_row_buf[2][ROW_BYTES];

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
volatile uint16_t        g_vblank_counter  = 0;
static volatile uint8_t  g_vblank_flag     = 0;

static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__ (
        "1: dec %0\n\t"
        "brne 1b\n\t"
        : "+r" (loops)
    );
}

static inline void delay_loops16(uint16_t loops) {
    __asm__ __volatile__ (
        "1: sbiw %0, 1\n\t"
        "brne 1b\n\t"
        : "+w" (loops)
    );
}

static void __attribute__((noinline)) isr_vsync_line(uint16_t line) {
    if (line < 3u || (line >= 6u && line < 9u)) {
        delay_loops8(7u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops16(209u);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops8(22u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else {
        delay_loops16(180u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops8(45u);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops16(193u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    }
}

static void __attribute__((noinline)) isr_prefetch_row0(uint8_t chunk) {
    if (chunk == 0u) {
        g_fb_display_base = g_fb_pending_base;
        spiram_seq_read_begin(g_fb_display_base);
    }
    uint8_t *dst = &ccc_row_buf[0][(uint8_t)(chunk << 5)];
    for (uint8_t i = 0; i < 32u; i++) *dst++ = spiram_read_byte_fast();
}

static inline void feed_audio_pwm(void) {
    uint16_t rp = g_audio_rpos;
    AUDIO_PWM_REG = g_audio_ring[rp];
    g_audio_rpos = (uint16_t)((rp + 1u) & AUDIO_RING_MASK);
}

void isr_blank_line_c(void) {
    uint16_t line = g_scanline;
    if (line < 9u) {
        isr_vsync_line(line);
        feed_audio_pwm();
    } else {
        feed_audio_pwm();
        if (g_video_spi_enable && line >= PREFETCH_ROW0_START && line < ACTIVE_START_LINE) {
            isr_prefetch_row0((uint8_t)(line - PREFETCH_ROW0_START));
        }
        if (line == VBLANK_LINE) {
            g_vblank_counter++;
            g_vblank_flag = 1u;
        }
    }
    line++;
    if (line >= TOTAL_LINES) line = 0;
    g_scanline = line;
}

static void wait_vblank(void) {
    g_vblank_flag = 0u;
    while (!g_vblank_flag) pool_ccc_audio_pump();
}

static void video_init(void) {
    VIDEO_DDR  = 0xFFu;
    VIDEO_PORT = 0x00u;
    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    /* Timer2 Fast PWM on PD7 (OC2A) for 15,734 Hz 8-bit audio */
    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    OCR2A  = 128u;

    /* Timer1 CTC at exactly 1,820 cycles/scanline (15,734.26 Hz NTSC) */
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_PER_LINE - 1u;
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

/* ==================== 8-Ball Match & Physics State ==================== */
enum {
    MODE_1P_CPU = 0,
    MODE_2P_LOCAL = 1,
    MODE_PRACTICE = 2,
    MODE_UZENET = 3
};

enum {
    ST_TITLE = 0,
    ST_PLAY_AIM,
    ST_PLAY_PLACE,
    ST_PLAY_SIM,
    ST_PAUSED,
    ST_WIN,
    ST_NET_WAIT,
    ST_NET_VS,
    ST_NET_DISC
};

static const BilliardsParams gP = {
    .dt       = (fix)((1L << 16) / POOL_PHYSICS_HZ),
    .g        = FX_FROM_INT(420),
    .mu_slide = (FX_ONE >> 2),
    .mu_roll  = (FX_ONE >> 7),
    .e_ball   = FX_ONE - (FX_ONE >> 6),
    .e_rail   = FX_ONE - (FX_ONE >> 4),
    .magnus_k = FX_FROM_INT(2)
};

static Pocket gPk[6];
static Ball   gBalls[MAX_BALLS];

typedef struct {
    uint8_t  mode;
    uint8_t  state;
    uint8_t  menu_sel;
    uint8_t  pause_sel;
    uint8_t  turn;           /* 0=P1, 1=P2 */
    uint8_t  group[2];       /* 0=open, 1=solids, 2=stripes */
    uint8_t  is_break;
    uint8_t  ball_in_hand;   /* 0=no, 1=kitchen only, 2=anywhere */
    uint8_t  winner;         /* 0 or 1 */
    uint8_t  call_pocket;    /* 0..5 */
    uint8_t  charging;
    uint8_t  power;          /* 12..100 */
    int8_t   power_dir;
    uint16_t aim_deg;        /* 0..359 */
    int8_t   spin_x;         /* -3..+3 */
    int8_t   spin_y;         /* -3..+3 */
    uint8_t  cam_yaw;
    uint8_t  cam_goal_yaw;
    uint8_t  cam_mode;       /* 0=3D, 1=LOW, 2=TOP */
    uint8_t  tick;
    uint8_t  sim_frames;
    uint8_t  ai_timer;
    uint16_t ai_target_deg;
    uint8_t  ai_target_pwr;
    uint8_t  snap_saved;
    uint16_t pocketed_before;
    uint8_t  hud_dirty;
    uint8_t  delta_ready;
    /* Online state */
    uint8_t  net_seat;
    uint8_t  vs_timer;
    uint8_t  vs_names_got;
    char     p1_name[21];
    char     p2_name[21];
    char     net_status[24];
    char     banner[49];
    uint8_t  banner_timer;
    /* Keyboard chat */
    uint8_t  chat_open;
    uint8_t  chat_len;
    char     chat_bar[49];
    uint8_t  chat_timer;
} GameState;

static GameState gG;
static PoolPadState gPad;
static uint16_t gPrevP1 = 0u, gPrevP2 = 0u, gPrevNet[2] = { 0u, 0u };
static uint16_t gLatchCurP1 = 0u, gLatchCurP2 = 0u;
static uint16_t gLatchPrP1 = 0u, gLatchPrP2 = 0u, gLatchRelP1 = 0u;
static uint8_t  gLatchKey = 0u;
static uint16_t gLastVb = 0u;

void pool_input_latch_vblank(void) {
    PoolPadState tmp = gPad;
    tmp.key_char = 0u;
    pool_pad_poll(&tmp, gG.chat_open);
    uint16_t c1 = (uint16_t)(tmp.p1_held | tmp.kbd_held);
    uint16_t c2 = tmp.p2_held;
    gLatchPrP1  |= (uint16_t)(c1 & (uint16_t)~gLatchCurP1);
    gLatchPrP2  |= (uint16_t)(c2 & (uint16_t)~gLatchCurP2);
    gLatchRelP1 |= (uint16_t)(gLatchCurP1 & (uint16_t)~c1);
    gLatchCurP1  = c1;
    gLatchCurP2  = c2;
    gPad.kbd_held   = tmp.kbd_held;
    gPad.kbd_probed = tmp.kbd_probed;
    if (!gLatchKey && tmp.key_char) gLatchKey = tmp.key_char;
}

static void set_banner_P(const char *pmsg, uint8_t frames) {
    uint8_t i = 0u;
    char c;
    while ((c = (char)pgm_read_byte(pmsg++)) != 0 && i < 48u) gG.banner[i++] = c;
    gG.banner[i] = 0;
    gG.banner_timer = frames;
    gG.hud_dirty = 1u;
}

static void copy_short_name(char dst[10], const char *src, const char *fallback) {
    const char *s = (src && src[0]) ? src : fallback;
    uint8_t i = 0u;
    while (s[i] && i < 9u) { dst[i] = s[i]; i++; }
    dst[i] = 0;
}

static uint8_t count_group_rem(uint8_t grp) {
    if (grp == 0u) return 7u;
    uint8_t c = 0u;
    for (uint8_t i = 1u; i < MAX_BALLS; i++) {
        if (gBalls[i].pocketed) continue;
        if (grp == 1u && gBalls[i].kind == BALL_SOLID)  c++;
        if (grp == 2u && gBalls[i].kind == BALL_STRIPE) c++;
    }
    return c;
}

static uint16_t pocketed_mask(void) {
    uint16_t m = 0u;
    for (uint8_t i = 0u; i < MAX_BALLS; i++) {
        if (gBalls[i].pocketed) m |= (uint16_t)(1u << i);
    }
    return m;
}

static uint32_t hash_table_state(void) {
    uint32_t h = 2166136261UL;
    for (uint8_t i = 0u; i < MAX_BALLS; i++) {
        uint32_t v = (uint32_t)(gBalls[i].x >> 8) ^ ((uint32_t)(gBalls[i].y >> 8) << 12) ^
                     ((uint32_t)gBalls[i].pocketed << 28);
        h ^= v;
        h *= 16777619UL;
    }
    h ^= ((uint32_t)gG.turn << 8) ^ ((uint32_t)gG.group[0] << 4) ^ gG.group[1];
    return h;
}

static void setup_rack(void) {
    for (uint8_t i = 0u; i < 6u; i++) BuildPocketWPA(&gPk[i], i);

    /* Cue ball at headstring center */
    Billiards_InitBall(&gBalls[0], HEAD_STRING_X, TABLE_H / 2, 0, 0, 0, 0, 0);
    gBalls[0].id = 0u;
    gBalls[0].number = 0u;
    gBalls[0].kind = BALL_CUE;

    /* Standard 8-ball 15-ball rack order (8 in center, solid & stripe in corners) */
    static const uint8_t kRackOrder[15] PROGMEM = {
        1,
        9, 2,
        10, 8, 3,
        4, 11, 5, 12,
        13, 6, 14, 7, 15
    };
    const int16_t foot_x = 128;
    const int16_t foot_y = TABLE_H / 2;
    const int16_t dx_step = BALL_DIAM - 1;
    const int16_t dy_step = BALL_DIAM;

    uint8_t idx = 0u;
    for (uint8_t row = 0u; row < 5u; row++) {
        int16_t bx = (int16_t)(foot_x + row * dx_step);
        int16_t by0 = (int16_t)(foot_y - ((int16_t)row * dy_step) / 2);
        for (uint8_t col = 0u; col <= row; col++) {
            uint8_t num = pgm_read_byte(&kRackOrder[idx]);
            uint8_t bi = (uint8_t)(idx + 1u);
            int16_t by = (int16_t)(by0 + (int16_t)col * dy_step);
            Billiards_InitBall(&gBalls[bi], bx, by, 0, 0, 0, 0, 0);
            gBalls[bi].id = bi;
            gBalls[bi].number = num;
            if (num == 8u)       gBalls[bi].kind = BALL_EIGHT;
            else if (num < 8u)   gBalls[bi].kind = BALL_SOLID;
            else                 gBalls[bi].kind = BALL_STRIPE;
            /* Vary initial ball orientation nicely so the rack looks natural in 3D */
            gBalls[bi].nx = (fix)((int32_t)((bi * 37) % 127 - 63) << 9);
            gBalls[bi].ny = (fix)((int32_t)((bi * 53) % 127 - 63) << 9);
            gBalls[bi].nz = FX_ONE;
            idx++;
        }
    }

    gG.turn         = 0u;
    gG.group[0]     = 0u;
    gG.group[1]     = 0u;
    gG.is_break     = 1u;
    gG.ball_in_hand = 0u;
    gG.call_pocket  = 2u;
    gG.charging     = 0u;
    gG.power        = 64u;
    gG.power_dir    = 2;
    gG.aim_deg      = 0u;
    gG.spin_x       = 0;
    gG.spin_y       = 0;
    gG.cam_yaw      = 0u;
    gG.cam_goal_yaw = 0u;
    gG.ai_timer     = 0u;
    gG.snap_saved   = 0u;
    gG.hud_dirty    = 1u;
    set_banner_P(PSTR("BREAK SHOT! HOLD A TO SHOOT"), 150u);
}

static uint8_t cue_spot_clear(int16_t cx, int16_t cy) {
    if (cx < BALL_RADIUS + 2 || cx > TABLE_W - BALL_RADIUS - 2) return 0u;
    if (cy < BALL_RADIUS + 2 || cy > TABLE_H - BALL_RADIUS - 2) return 0u;
    if (gG.ball_in_hand == 1u && cx > HEAD_STRING_X) return 0u;
    for (uint8_t i = 1u; i < MAX_BALLS; i++) {
        if (gBalls[i].pocketed) continue;
        int16_t dx = (int16_t)(cx - (int16_t)FX_TO_INT(gBalls[i].x));
        int16_t dy = (int16_t)(cy - (int16_t)FX_TO_INT(gBalls[i].y));
        if ((int32_t)dx * dx + (int32_t)dy * dy < (int32_t)(BALL_DIAM + 1) * (BALL_DIAM + 1)) return 0u;
    }
    return 1u;
}

static void respot_cue_ball(void) {
    int16_t sx = HEAD_STRING_X;
    int16_t sy = TABLE_H / 2;
    if (!cue_spot_clear(sx, sy)) {
        for (int16_t dy = -24; dy <= 24; dy += 6) {
            if (cue_spot_clear(sx, (int16_t)(sy + dy))) { sy = (int16_t)(sy + dy); break; }
        }
    }
    Billiards_InitBall(&gBalls[0], sx, sy, 0, 0, 0, 0, 0);
    gBalls[0].id = 0u;
    gBalls[0].number = 0u;
    gBalls[0].kind = BALL_CUE;
}

static void strike_cue_ball(uint16_t deg, uint8_t pwr, int8_t sx, int8_t sy) {
    gG.pocketed_before = pocketed_mask();
    Billiards_ResetTurnPhysicsFlags();

    /* Velocity magnitude: ~30..240 px/s in Q16.16 */
    int32_t spd = 28L + (int32_t)pwr * 22L / 10L;
    int32_t c = Pool_CosQuarter(deg, 0u);
    int32_t s = Pool_CosQuarter((uint16_t)((deg + 270u) % 360u), 0u);
    gBalls[0].vx = (fix)((spd * c) << 1);
    gBalls[0].vy = (fix)((spd * s) << 1);
    gBalls[0].active = 1u;
    /* English / follow / draw spin */
    gBalls[0].wz = FX_FROM_INT((int32_t)sx * 18);
    gBalls[0].wx = (fix)(((int32_t)sy * -s) * 2L);
    gBalls[0].wy = (fix)(((int32_t)sy *  c) * 2L);

    pool_ccc_audio_play(CCC_SFX_CUE_STRIKE, (uint8_t)(80u + pwr));
    gG.charging = 0u;
    gG.sim_frames = 0u;
    gG.state = ST_PLAY_SIM;
    gG.hud_dirty = 1u;
}

static uint8_t any_ball_moving(void) {
    for (uint8_t i = 0u; i < MAX_BALLS; i++) {
        if (gBalls[i].pocketed) {
            if (gBalls[i].drop_t > 0u) return 1u;
            continue;
        }
        if (!gBalls[i].active) continue;
        if (FX_ABS(gBalls[i].vx) > (FX_ONE >> 3) ||
            FX_ABS(gBalls[i].vy) > (FX_ONE >> 3) ||
            gBalls[i].z_q8 > 0) return 1u;
    }
    return 0u;
}

static void evaluate_turn_end(void) {
    uint16_t after = pocketed_mask();
    uint16_t sunk  = (uint16_t)(after & (uint16_t)~gG.pocketed_before);
    uint8_t  cur   = gG.turn;
    uint8_t  opp   = (uint8_t)(cur ^ 1u);

    uint8_t sunk_cue    = (sunk & 1u) != 0u;
    uint8_t sunk_eight  = 0u;
    uint8_t eight_pk    = 0xFFu;
    uint8_t sunk_solids = 0u;
    uint8_t sunk_stripes = 0u;
    for (uint8_t i = 1u; i < MAX_BALLS; i++) {
        if (!(sunk & (uint16_t)(1u << i))) continue;
        if (gBalls[i].kind == BALL_EIGHT) { sunk_eight = 1u; eight_pk = gBalls[i].drop_pk; }
        else if (gBalls[i].kind == BALL_SOLID)  sunk_solids++;
        else if (gBalls[i].kind == BALL_STRIPE) sunk_stripes++;
    }

    /* Practice mode: never end match, just respot cue on scratch */
    if (gG.mode == MODE_PRACTICE) {
        if (sunk_cue) respot_cue_ball();
        if (sunk_eight) { setup_rack(); return; }
        gG.is_break = 0u;
        gG.state = ST_PLAY_AIM;
        gG.hud_dirty = 1u;
        return;
    }

    uint8_t my_grp = gG.group[cur];
    uint8_t on_eight = (my_grp != 0u && count_group_rem(my_grp) == 0u) ? 1u : 0u;

    /* 8-ball resolution */
    if (sunk_eight) {
        if (gG.is_break) {
            /* 8 on the break: re-rack or win if no scratch */
            gG.winner = sunk_cue ? opp : cur;
        } else if (on_eight && !sunk_cue && (eight_pk == gG.call_pocket || eight_pk == 0xFFu)) {
            gG.winner = cur;
        } else {
            gG.winner = opp;
        }
        pool_ccc_audio_play(CCC_SFX_WIN, 210u);
        gG.state = ST_WIN;
        gG.hud_dirty = 1u;
        return;
    }

    /* Foul checks */
    uint8_t foul = 0u;
    if (sunk_cue) {
        foul = 1u;
        set_banner_P(PSTR("SCRATCH! BALL IN HAND"), 140u);
    } else if (!_uze_turn_hit_any) {
        foul = 1u;
        set_banner_P(PSTR("FOUL: NO BALL HIT!"), 140u);
    } else if (!gG.is_break && my_grp != 0u) {
        uint8_t expect = on_eight ? BALL_EIGHT : ((my_grp == 1u) ? BALL_SOLID : BALL_STRIPE);
        if (_uze_turn_first_hit_kind != expect) {
            foul = 1u;
            set_banner_P(PSTR("FOUL: WRONG BALL FIRST!"), 140u);
        }
    } else if (!sunk && !_uze_turn_rail_after_contact) {
        foul = 1u;
        set_banner_P(PSTR("FOUL: NO RAIL AFTER HIT!"), 140u);
    }

    /* Open-table group assignment after the break */
    uint8_t scored_own = 0u;
    if (!foul) {
        if (gG.is_break) {
            scored_own = (sunk_solids || sunk_stripes) ? 1u : 0u;
        } else if (my_grp == 0u) {
            if (sunk_solids && !sunk_stripes) {
                gG.group[cur] = 1u; gG.group[opp] = 2u;
                scored_own = 1u;
                set_banner_P(PSTR("SOLIDS CLAIMED!"), 110u);
            } else if (sunk_stripes && !sunk_solids) {
                gG.group[cur] = 2u; gG.group[opp] = 1u;
                scored_own = 1u;
                set_banner_P(PSTR("STRIPES CLAIMED!"), 110u);
            } else if (sunk_solids || sunk_stripes) {
                scored_own = 1u;
            }
        } else {
            scored_own = ((my_grp == 1u && sunk_solids) || (my_grp == 2u && sunk_stripes)) ? 1u : 0u;
        }
    }

    gG.is_break = 0u;
    if (foul) {
        pool_ccc_audio_play(CCC_SFX_FOUL, 180u);
        if (sunk_cue) respot_cue_ball();
        gG.turn = opp;
        gG.ball_in_hand = 2u;
        gG.state = ST_PLAY_PLACE;
    } else if (scored_own) {
        gG.ball_in_hand = 0u;
        gG.state = ST_PLAY_AIM;
    } else {
        gG.turn = opp;
        gG.ball_in_hand = 0u;
        gG.state = ST_PLAY_AIM;
    }

    /* Verify lockstep determinism after shot settles in UzeNet mode */
    if (gG.mode == MODE_UZENET) {
        PoolNet_Check(PoolNet_Now(), hash_table_state());
    }

    /* Smoothly orient 3D camera toward the new turn's cue ball! */
    gG.ai_timer = 0u;
    gG.hud_dirty = 1u;
}

/* ==================== Smart CPU Shot Planner (1P vs CPU) ==================== */
static uint16_t fast_atan2_deg(int16_t dy, int16_t dx) {
    /* Find best angle 0..359 in 3-deg steps maximizing dot product */
    uint16_t best_a = 0u;
    int32_t best_d = -2147483647L;
    for (uint16_t a = 0u; a < 360u; a += 3u) {
        int32_t d = (int32_t)dx * Pool_CosQuarter(a, 0u) +
                    (int32_t)dy * Pool_CosQuarter((uint16_t)((a + 270u) % 360u), 0u);
        if (d > best_d) { best_d = d; best_a = a; }
    }
    return best_a;
}

static void plan_cpu_shot(void) {
    int16_t cx = (int16_t)FX_TO_INT(gBalls[0].x);
    int16_t cy = (int16_t)FX_TO_INT(gBalls[0].y);
    uint8_t grp = gG.group[1];
    uint8_t want_eight = (grp != 0u && count_group_rem(grp) == 0u) ? 1u : 0u;

    uint16_t best_deg = 0u;
    uint8_t  best_pk  = 2u;
    int32_t  best_score = -1000000L;

    static const int16_t kPkX[6] = { 0, TABLE_W / 2, TABLE_W, 0, TABLE_W / 2, TABLE_W };
    static const int16_t kPkY[6] = { 0, 0, 0, TABLE_H, TABLE_H, TABLE_H };

    for (uint8_t i = 1u; i < MAX_BALLS; i++) {
        if (gBalls[i].pocketed) continue;
        if (want_eight) {
            if (gBalls[i].kind != BALL_EIGHT) continue;
        } else {
            if (gBalls[i].kind == BALL_EIGHT) continue;
            if (grp == 1u && gBalls[i].kind != BALL_SOLID) continue;
            if (grp == 2u && gBalls[i].kind != BALL_STRIPE) continue;
        }
        int16_t bx = (int16_t)FX_TO_INT(gBalls[i].x);
        int16_t by = (int16_t)FX_TO_INT(gBalls[i].y);
        for (uint8_t p = 0u; p < 6u; p++) {
            int16_t pvx = (int16_t)(kPkX[p] - bx);
            int16_t pvy = (int16_t)(kPkY[p] - by);
            int16_t cvx = (int16_t)(bx - cx);
            int16_t cvy = (int16_t)(by - cy);
            int32_t dot = (int32_t)pvx * cvx + (int32_t)pvy * cvy;
            if (dot <= 0) continue; /* obtuse cut impossible */
            int32_t d1 = (int32_t)pvx * pvx + (int32_t)pvy * pvy + 1L;
            int32_t d2 = (int32_t)cvx * cvx + (int32_t)cvy * cvy + 1L;
            /* Favor straight alignment & shorter distance */
            int32_t score = (dot * 64L) / ((d1 >> 6) + (d2 >> 6) + 1L);
            if (score > best_score) {
                best_score = score;
                /* Aim slightly behind object ball along pocket vector */
                int16_t gx = (int16_t)(bx - (pvx * 7) / (int16_t)(FX_ABS(pvx) + FX_ABS(pvy) + 1));
                int16_t gy = (int16_t)(by - (pvy * 7) / (int16_t)(FX_ABS(pvx) + FX_ABS(pvy) + 1));
                best_deg = fast_atan2_deg((int16_t)(gy - cy), (int16_t)(gx - cx));
                best_pk = p;
            }
        }
    }
    gG.ai_target_deg = best_deg;
    gG.ai_target_pwr = gG.is_break ? 92u : 58u;
    gG.call_pocket   = best_pk;
}

/* ==================== Keyboard Chat Helper (Online) ==================== */
static void format_chat_display(const char *prefix, const char *msg) {
    uint8_t p = 0u;
    while (prefix[p] && p < 48u) { gG.chat_bar[p] = prefix[p]; p++; }
    for (uint8_t i = 0u; msg[i] && p < 48u; i++) gG.chat_bar[p++] = msg[i];
    gG.chat_bar[p] = 0;
    gG.chat_timer = 240u;
    gG.hud_dirty = 1u;
}

static void refresh_chat_compose(void) {
    gG.chat_bar[0] = 'C'; gG.chat_bar[1] = 'H'; gG.chat_bar[2] = 'A';
    gG.chat_bar[3] = 'T'; gG.chat_bar[4] = ':'; gG.chat_bar[5] = ' ';
    uint8_t p = 6u;
    for (uint8_t i = 0u; i < gG.chat_len && p < 46u; i++) gG.chat_bar[p++] = gChatTx[i];
    gG.chat_bar[p++] = '_';
    gG.chat_bar[p] = 0;
    gG.hud_dirty = 1u;
}

static void update_chat(uint16_t pressed, uint8_t key) {
    if (gG.mode != MODE_UZENET) return;

    /* Check incoming OOB chat message */
    uint8_t sender = 0u;
    if (PoolNet_ChatTake(&sender)) {
        format_chat_display(sender ? "P2: " : "P1: ", gChatRx);
        pool_ccc_audio_play(CCC_SFX_UI_TICK, 110u);
    }

    if (gG.chat_open) {
        if (key == POOL_KEY_ESC) {
            gG.chat_open = 0u;
            gG.chat_len = 0u;
            gG.chat_bar[0] = 0;
            gG.hud_dirty = 1u;
        } else if (key == POOL_KEY_BACKSPACE) {
            if (gG.chat_len > 0u) {
                gG.chat_len--;
                gChatTx[gG.chat_len] = 0;
                refresh_chat_compose();
            }
        } else if (key == POOL_KEY_ENTER) {
            if (gG.chat_len > 0u && !PoolNet_ChatBusy()) {
                gChatTx[gG.chat_len] = 0;
                if (PoolNet_ChatSend(gG.chat_len)) {
                    format_chat_display("ME: ", gChatTx);
                    pool_ccc_audio_play(CCC_SFX_UI_TICK, 120u);
                }
            }
            gG.chat_open = 0u;
            gG.chat_len = 0u;
        } else if (key >= 32u && key <= 95u && gG.chat_len < POOL_CHAT_MAX) {
            gChatTx[gG.chat_len++] = (char)key;
            gChatTx[gG.chat_len] = 0;
            refresh_chat_compose();
        }
        return;
    }

    /* Open chat with BTN_X, ENTER, or direct typing */
    if ((pressed & BTN_X) || key == POOL_KEY_ENTER || (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) {
        gG.chat_open = 1u;
        gG.chat_len = 0u;
        gChatTx[0] = 0;
        if (key >= 32u && key <= 95u && key != POOL_KEY_ENTER) {
            gChatTx[gG.chat_len++] = (char)key;
            gChatTx[gG.chat_len] = 0;
        }
        refresh_chat_compose();
    }
}

/* ==================== HUD & 3D Frame Presentation ==================== */
static void update_hud(void) {
    PoolHudModel hm;
    memset(&hm, 0, sizeof(hm));
    if (gG.mode == MODE_UZENET) {
        copy_short_name(hm.p1_name, gG.p1_name, "P1");
        copy_short_name(hm.p2_name, gG.p2_name, "P2");
        hm.is_net = 1u;
    } else if (gG.mode == MODE_1P_CPU) {
        copy_short_name(hm.p1_name, "YOU", "YOU");
        copy_short_name(hm.p2_name, "CPU", "CPU");
    } else if (gG.mode == MODE_PRACTICE) {
        copy_short_name(hm.p1_name, "PRACTICE", "P1");
        copy_short_name(hm.p2_name, "FREE", "P2");
    } else {
        copy_short_name(hm.p1_name, "P1", "P1");
        copy_short_name(hm.p2_name, "P2", "P2");
    }
    hm.p1_group = gG.group[0];
    hm.p2_group = gG.group[1];
    hm.p1_rem   = count_group_rem(gG.group[0]);
    hm.p2_rem   = count_group_rem(gG.group[1]);
    hm.turn     = gG.turn;
    hm.is_menu  = (gG.state == ST_TITLE || gG.state == ST_NET_WAIT ||
                   gG.state == ST_NET_VS || gG.state == ST_NET_DISC) ? 1u : 0u;
    hm.power    = gG.power;
    hm.spin_x   = gG.spin_x;
    hm.spin_y   = gG.spin_y;
    hm.cam_mode = gG.cam_mode;
    hm.call_pocket = gG.call_pocket;
    hm.chat_active = gG.chat_open;
    memcpy(hm.chat_line, gG.chat_bar, sizeof(hm.chat_line));

    if (gG.banner_timer > 0u && gG.banner[0]) {
        memcpy(hm.status_line, gG.banner, sizeof(hm.status_line));
    } else if (gG.state == ST_TITLE) {
        memcpy_P(hm.status_line, PSTR("UP/DOWN: SELECT MODE   A/START: PLAY"), 37u);
    } else if (gG.state == ST_NET_WAIT) {
        memcpy_P(hm.status_line, PSTR("CONNECTING TO UZENET ROOM 3DBILLRD..."), 38u);
    } else if (gG.state == ST_NET_VS) {
        memcpy_P(hm.status_line, PSTR("OPPONENT MATCHED! SYNCING RACK..."), 34u);
    } else if (gG.state == ST_NET_DISC) {
        memcpy_P(hm.status_line, PSTR("Y: RETRY MATCH   B: RETURN TO TITLE"), 36u);
    } else if (gG.state == ST_PLAY_PLACE) {
        memcpy_P(hm.status_line, PSTR("BALL IN HAND: MOVE CUE, PRESS A"), 32u);
    } else if (gG.state == ST_PLAY_SIM) {
        memcpy_P(hm.status_line, PSTR("BALLS IN MOTION..."), 19u);
    } else if (gG.charging) {
        memcpy_P(hm.status_line, PSTR("RELEASE A TO SHOOT  (B: CANCEL)"), 32u);
    } else if (gG.mode == MODE_UZENET && gG.turn != gG.net_seat) {
        memcpy_P(hm.status_line, PSTR("OPPONENT'S TURN..."), 19u);
    } else if (gG.mode == MODE_1P_CPU && gG.turn == 1u) {
        memcpy_P(hm.status_line, PSTR("CPU THINKING..."), 16u);
    } else {
        memcpy_P(hm.status_line, PSTR("AIM L/R  HOLD A:SHOOT  Y+PAD:SPIN"), 34u);
    }

    pool_ccc_hud_draw_top(&hm);
    pool_ccc_hud_draw_bottom(&hm);
    gG.hud_dirty = 0u;
}

static uint32_t begin_3d_target_fb(void) {
    if (g_coproc.fb_band_h >= VIEW_H) {
        return gG.delta_ready ? SPIRAM_FB0_BASE : SPIRAM_FB1_BASE;
    }
    return (g_fb_display_base == SPIRAM_FB0_BASE) ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
}

static void finish_3d_target_fb(uint32_t target_fb, uint8_t ok) {
    if (!ok) return;
    if (g_coproc.fb_band_h >= VIEW_H) {
        if (!gG.delta_ready) {
            /* First full frame landed on FB1 -> flip to FB1, mirror to FB0, enable delta! */
            g_fb_pending_base = SPIRAM_FB1_BASE;
            wait_vblank();
            spiram_copy_rows(SPIRAM_FB0_BASE, SPIRAM_FB1_BASE, VIEW_ROW_START, VIEW_ROW_COUNT);
            g_fb_pending_base = SPIRAM_FB0_BASE;
            pool_ccc_hud_set_single_fb(1u);
            gG.delta_ready = 1u;
        }
    } else {
        /* Tear-free double-buffered flip for 2-band / 3-band ESP8266 DRAM mode */
        g_fb_pending_base = target_fb;
    }
}

static void present_title_3d(void) {
    uint8_t bh = g_coproc.fb_band_h ? g_coproc.fb_band_h : VIEW_H;
    uint32_t fb = begin_3d_target_fb();
    uint8_t ok = 1u;
    for (uint8_t y0 = 0u; y0 < VIEW_H; y0 = (uint8_t)(y0 + bh)) {
        uint8_t h = (y0 + bh > VIEW_H) ? (uint8_t)(VIEW_H - y0) : bh;
        pool_3d_set_band(y0, h);
        (void)pool_3d_render_title(gG.menu_sel, gG.tick, g_coproc.pa7_mux);
        if (!pool_coproc_stream_ccc(fb, (uint8_t)(VIEW_ROW_START + (y0 >> 2)),
                                    (uint8_t)(h >> 2), (bh >= VIEW_H) ? gG.delta_ready : 0u)) {
            ok = 0u;
            break;
        }
    }
    finish_3d_target_fb(fb, ok);
}

static void present_modal_3d(const char *title, const char *l1,
                             const char *l2, const char *l3, uint8_t accent) {
    uint8_t bh = g_coproc.fb_band_h ? g_coproc.fb_band_h : VIEW_H;
    uint32_t fb = begin_3d_target_fb();
    uint8_t ok = 1u;
    for (uint8_t y0 = 0u; y0 < VIEW_H; y0 = (uint8_t)(y0 + bh)) {
        uint8_t h = (y0 + bh > VIEW_H) ? (uint8_t)(VIEW_H - y0) : bh;
        pool_3d_set_band(y0, h);
        (void)pool_3d_render_modal(title, l1, l2, l3, accent, gG.tick);
        if (!pool_coproc_stream_ccc(fb, (uint8_t)(VIEW_ROW_START + (y0 >> 2)),
                                    (uint8_t)(h >> 2), (bh >= VIEW_H) ? gG.delta_ready : 0u)) {
            ok = 0u;
            break;
        }
    }
    finish_3d_target_fb(fb, ok);
}

static void present_table_3d(const Pool3dViewState *vs) {
    uint8_t bh = g_coproc.fb_band_h ? g_coproc.fb_band_h : VIEW_H;
    uint32_t fb = begin_3d_target_fb();
    uint8_t ok = 1u;
    for (uint8_t y0 = 0u; y0 < VIEW_H; y0 = (uint8_t)(y0 + bh)) {
        uint8_t h = (y0 + bh > VIEW_H) ? (uint8_t)(VIEW_H - y0) : bh;
        pool_3d_set_band(y0, h);
        (void)pool_3d_render_table(gBalls, MAX_BALLS, vs);
        if (!pool_coproc_stream_ccc(fb, (uint8_t)(VIEW_ROW_START + (y0 >> 2)),
                                    (uint8_t)(h >> 2), (bh >= VIEW_H) ? gG.delta_ready : 0u)) {
            ok = 0u;
            break;
        }
    }
    finish_3d_target_fb(fb, ok);
}

/* ==================== Start / Net Transitions ==================== */
static void start_local_game(uint8_t mode) {
    gG.mode = mode;
    gG.chat_open = 0u;
    gG.chat_bar[0] = 0;
    setup_rack();
    gG.state = ST_PLAY_AIM;
    gG.hud_dirty = 1u;
}

static void start_online_match(void) {
    if (!g_coproc.pa7_mux) {
        set_banner_P(PSTR("UZENET PA7 LINK UNAVAILABLE"), 150u);
        return;
    }
    gG.mode = MODE_UZENET;
    gG.chat_open = 0u;
    gG.chat_len = 0u;
    gG.chat_bar[0] = 0;
    gG.p1_name[0] = 0;
    gG.p2_name[0] = 0;
    gG.net_status[0] = 0;
    gG.vs_names_got = 0u;
    PoolNet_SetStatusBuf(gG.net_status);
    PoolNet_AttachActivePa7(pool_coproc_active_ubrr());
    PoolNet_Start(PoolNet_Now(), 0u);
    gG.state = ST_NET_WAIT;
    gG.hud_dirty = 1u;
}

/* ==================== Main Loop ==================== */
int main(void) {
    memset(&gG, 0, sizeof(gG));
    pool_pad_init();
    spiram_init();
    pool_ccc_audio_init();

    /* Start NTSC video first so TV sync is active immediately with boot status */
    pool_ccc_hud_draw_boot_banner("3D BILLIARDS COPROC 256C", "LINKING ESP8266 COPROC...");
    g_fb_display_base = SPIRAM_FB0_BASE;
    g_fb_pending_base = SPIRAM_FB0_BASE;
    video_init();
    g_video_spi_enable = 1u;
    wait_vblank();

    /* Negotiate PA7 895K mux (exact UzeDoom/UNOS open-drain handshake + cold reset) */
    uint8_t ok = pool_coproc_init();
    if (ok) {
        if (!pool_coproc_setup_scene(RGB332(0, 0, 1))) {
            g_coproc.init_err = 4u;
            ok = 0u;
        } else {
            pool_ccc_hud_upload_font();
        }
    }

    if (!ok) {
        static const char e0[] PROGMEM = "CHECK ESP8266 COPROC FW";
        static const char e1[] PROGMEM = "ERR 1: PA7 LINK TIMEOUT";
        static const char e2[] PROGMEM = "ERR 2: COPROC NO PING";
        static const char e3[] PROGMEM = "ERR 3: BAUD 895K FAIL";
        if (g_coproc.init_err == 4u) {
            static const char kHex[16] PROGMEM = "0123456789ABCDEF";
            char *p = gG.banner;
            p[0]='E'; p[1]='R'; p[2]='R'; p[3]=' '; p[4]='4'; p[5]=':'; p[6]=' ';
            p[7]='S'; p[8]=pgm_read_byte(&kHex[g_coproc.setup_stage & 15u]); p[9]=' ';
            p[10]='O'; p[11]='P';
            p[12]=pgm_read_byte(&kHex[(g_coproc.last_op >> 4) & 15u]);
            p[13]=pgm_read_byte(&kHex[g_coproc.last_op & 15u]); p[14]=' ';
            p[15]='E';
            p[16]=pgm_read_byte(&kHex[(g_coproc.last_err >> 4) & 15u]);
            p[17]=pgm_read_byte(&kHex[g_coproc.last_err & 15u]);
            p[18]=0;
        } else {
            const char *ep = e0;
            if (g_coproc.init_err == 1u)      ep = e1;
            else if (g_coproc.init_err == 2u) ep = e2;
            else if (g_coproc.init_err == 3u) ep = e3;
            set_banner_P(ep, 0u);
        }
        pool_ccc_hud_draw_boot_banner("ESP8266 COPROC ERROR!", gG.banner);
        for (;;) { wait_vblank(); }
    }

    PoolNet_Init();
    PoolNet_SetStatusBuf(gG.net_status);

    gG.state = ST_TITLE;
    gG.hud_dirty = 1u;
    gLastVb = g_vblank_counter;

    for (;;) {
        uint16_t vb_now = g_vblank_counter;
        uint16_t vb_diff = (uint16_t)(vb_now - gLastVb);
        gLastVb = vb_now;
        uint8_t dt_vb = (vb_diff == 0u) ? 1u : ((vb_diff > 60u) ? 60u : (uint8_t)vb_diff);

        gG.tick++;
        if (gG.banner_timer > 0u) {
            if (gG.banner_timer > dt_vb) gG.banner_timer = (uint8_t)(gG.banner_timer - dt_vb);
            else { gG.banner_timer = 0u; gG.hud_dirty = 1u; }
        }
        if (gG.chat_timer > 0u) {
            if (gG.chat_timer > dt_vb) gG.chat_timer = (uint8_t)(gG.chat_timer - dt_vb);
            else { gG.chat_timer = 0u; if (!gG.chat_open) { gG.chat_bar[0] = 0; gG.hud_dirty = 1u; } }
        }

        /* 1. Pump active UzeNet 0x7E session inside dedicated VBlank PA7 window */
        if (gG.mode == MODE_UZENET && gG.state >= ST_PLAY_AIM) {
            pool_coproc_net_pump_window();
            PoolNet_Pump(PoolNet_Now());
            (void)PoolNet_ChatPump(PoolNet_Now());
            pool_coproc_net_pa7(0u);
            if (gG.state != ST_NET_DISC && gG.state != ST_TITLE &&
                PoolNet_Phase() == PN_FAILED) {
                gG.state = ST_NET_DISC;
                gG.banner_timer = 0u;
                gG.hud_dirty = 1u;
            }
        }

        /* 2. Poll SNES Joypads, Mouse & Uzebus PS/2 Keyboard (merging VBlank latches) */
        pool_pad_poll(&gPad, gG.chat_open);
        uint16_t cur_p1 = (uint16_t)(gPad.p1_held | gPad.kbd_held);
        uint16_t cur_p2 = gPad.p2_held;
        uint16_t pr_p1  = (uint16_t)((cur_p1 & (uint16_t)~gPrevP1) | gLatchPrP1);
        uint16_t pr_p2  = (uint16_t)((cur_p2 & (uint16_t)~gPrevP2) | gLatchPrP2);
        uint16_t rel_p1 = (uint16_t)((gPrevP1 & (uint16_t)~cur_p1) | gLatchRelP1);
        if (!gPad.key_char && gLatchKey) gPad.key_char = gLatchKey;
        gLatchPrP1 = gLatchPrP2 = gLatchRelP1 = 0u;
        gLatchKey = 0u;
        gLatchCurP1 = cur_p1;
        gLatchCurP2 = cur_p2;
        gPrevP1 = cur_p1;
        gPrevP2 = cur_p2;

        /* Local 3D camera controls (always responsive, never affect lockstep!) */
        if (gG.state == ST_PLAY_AIM || gG.state == ST_PLAY_PLACE || gG.state == ST_PLAY_SIM) {
            uint8_t orb_step = (g_coproc.fb_band_h < VIEW_H) ? 8u : 3u;
            int8_t  cam_slew = (g_coproc.fb_band_h < VIEW_H) ? 10 : 4;
            if (cur_p1 & BTN_SL) gG.cam_goal_yaw = (uint8_t)(gG.cam_goal_yaw - orb_step);
            if (cur_p1 & BTN_SR) gG.cam_goal_yaw = (uint8_t)(gG.cam_goal_yaw + orb_step);
            if (pr_p1 & BTN_SELECT) {
                gG.cam_mode = (uint8_t)((gG.cam_mode + 1u) % 3u);
                pool_ccc_audio_play(CCC_SFX_UI_TICK, 100u);
                gG.hud_dirty = 1u;
            }
            /* Smoothly interpolate cam_yaw toward cam_goal_yaw */
            int8_t diff = (int8_t)(gG.cam_goal_yaw - gG.cam_yaw);
            if (diff > cam_slew) gG.cam_yaw = (uint8_t)(gG.cam_yaw + (uint8_t)cam_slew);
            else if (diff < -cam_slew) gG.cam_yaw = (uint8_t)(gG.cam_yaw - (uint8_t)cam_slew);
            else gG.cam_yaw = gG.cam_goal_yaw;
        }

        /* Keyboard chat handling during online play */
        if (gG.mode == MODE_UZENET && (gG.state == ST_PLAY_AIM || gG.state == ST_PLAY_PLACE || gG.state == ST_PLAY_SIM)) {
            update_chat(pr_p1, gPad.key_char);
        }

        /* ==================== State Machine ==================== */
        if (gG.state == ST_TITLE) {
            if (pr_p1 & BTN_UP) {
                gG.menu_sel = (uint8_t)((gG.menu_sel + 3u) & 3u);
                pool_ccc_audio_play(CCC_SFX_UI_TICK, 110u);
            } else if (pr_p1 & BTN_DOWN) {
                gG.menu_sel = (uint8_t)((gG.menu_sel + 1u) & 3u);
                pool_ccc_audio_play(CCC_SFX_UI_TICK, 110u);
            } else if ((pr_p1 & (BTN_A | BTN_START)) || gPad.key_char == POOL_KEY_ENTER) {
                pool_ccc_audio_play(CCC_SFX_CUE_STRIKE, 140u);
                if (gG.menu_sel == MODE_UZENET) start_online_match();
                else start_local_game(gG.menu_sel);
                continue;
            }
            if (gG.hud_dirty) update_hud();
            present_title_3d();
            wait_vblank();
            continue;
        }

        if (gG.state == ST_NET_WAIT) {
            if (pr_p1 & BTN_B) {
                PoolNet_Close(PoolNet_Now());
                pool_coproc_net_pump_window();
                PoolNet_Pump(PoolNet_Now());
                gG.state = ST_TITLE;
                gG.hud_dirty = 1u;
            } else if (PoolNet_Phase() == PN_READY) {
                gG.net_seat = PoolNet_Seat();
                gG.vs_names_got = 0u;
                gG.vs_timer = 110u;
                gG.state = ST_NET_VS;
                gG.hud_dirty = 1u;
            }
            const char *st_line = gG.net_status[0] ? gG.net_status : "WAITING FOR OPPONENT";
            char dots[5] = { '.', '.', '.', 0, 0 };
            dots[(gG.tick >> 4) & 3u] = 0;
            if (gG.hud_dirty) update_hud();
            present_modal_3d("UZENET 3D MATCH", st_line, dots, "PRESS B TO CANCEL",
                             RGB332(2, 6, 3));
            wait_vblank();
            continue;
        }

        if (gG.state == ST_NET_VS) {
            if (!(gG.vs_names_got & 1u)) {
                if (PoolNet_Name(PoolNet_Now(), 0u, gG.p1_name)) gG.vs_names_got |= 1u;
            } else if (!(gG.vs_names_got & 2u)) {
                if (PoolNet_Name(PoolNet_Now(), 1u, gG.p2_name)) gG.vs_names_got |= 2u;
            } else if (gG.vs_timer > 0u) {
                gG.vs_timer = (gG.vs_timer > dt_vb) ? (uint8_t)(gG.vs_timer - dt_vb) : 0u;
            } else if (PoolNet_Begin(PoolNet_Now())) {
                setup_rack();
                gPrevNet[0] = gPrevNet[1] = 0u;
                gG.state = ST_PLAY_AIM;
                gG.hud_dirty = 1u;
            }
            char vs_line[32];
            uint8_t p = 0u;
            const char *n1 = gG.p1_name[0] ? gG.p1_name : "PLAYER 1";
            const char *n2 = gG.p2_name[0] ? gG.p2_name : "PLAYER 2";
            for (uint8_t i = 0u; n1[i] && i < 10u; i++) vs_line[p++] = n1[i];
            vs_line[p++] = ' '; vs_line[p++] = 'V'; vs_line[p++] = 'S'; vs_line[p++] = ' ';
            for (uint8_t i = 0u; n2[i] && i < 10u; i++) vs_line[p++] = n2[i];
            vs_line[p] = 0;
            if (gG.hud_dirty) update_hud();
            present_modal_3d("MATCH FOUND!", vs_line,
                             gG.net_seat ? "YOU ARE PLAYER 2" : "YOU ARE PLAYER 1",
                             "GET READY TO BREAK!", RGB332(7, 6, 1));
            wait_vblank();
            continue;
        }

        if (gG.state == ST_NET_DISC) {
            if (pr_p1 & BTN_Y) {
                start_online_match();
            } else if (pr_p1 & BTN_B) {
                gG.state = ST_TITLE;
                gG.hud_dirty = 1u;
            }
            const char *why = gG.net_status[0] ? gG.net_status : "CONNECTION LOST";
            if (gG.hud_dirty) update_hud();
            present_modal_3d("DISCONNECTED", why, "", "Y: RETRY    B: TITLE",
                             RGB332(7, 2, 1));
            wait_vblank();
            continue;
        }

        if (gG.state == ST_PAUSED) {
            if (pr_p1 & BTN_UP)   gG.pause_sel = (uint8_t)((gG.pause_sel + 2u) % 3u);
            if (pr_p1 & BTN_DOWN) gG.pause_sel = (uint8_t)((gG.pause_sel + 1u) % 3u);
            if (pr_p1 & (BTN_B | BTN_START)) {
                gG.state = ST_PLAY_AIM;
                gG.hud_dirty = 1u;
            } else if (pr_p1 & BTN_A) {
                if (gG.pause_sel == 0u) {
                    gG.state = ST_PLAY_AIM;
                } else if (gG.pause_sel == 1u && gG.mode != MODE_UZENET) {
                    setup_rack();
                    gG.state = ST_PLAY_AIM;
                } else {
                    if (gG.mode == MODE_UZENET) {
                        PoolNet_Close(PoolNet_Now());
                        pool_coproc_net_pump_window();
                        PoolNet_Pump(PoolNet_Now());
                    }
                    gG.state = ST_TITLE;
                }
                gG.hud_dirty = 1u;
            }
            if (gG.hud_dirty) update_hud();
            present_modal_3d("PAUSED",
                             (gG.pause_sel == 0u) ? "> RESUME MATCH" : "  RESUME MATCH",
                             (gG.pause_sel == 1u) ? "> NEW RACK"     : "  NEW RACK",
                             (gG.pause_sel == 2u) ? "> EXIT TO TITLE": "  EXIT TO TITLE",
                             RGB332(7, 6, 1));
            wait_vblank();
            continue;
        }

        if (gG.state == ST_WIN) {
            if (pr_p1 & BTN_A) {
                if (gG.mode == MODE_UZENET) start_online_match();
                else { setup_rack(); gG.state = ST_PLAY_AIM; }
            } else if (pr_p1 & BTN_B) {
                if (gG.mode == MODE_UZENET) {
                    PoolNet_Close(PoolNet_Now());
                    pool_coproc_net_pump_window();
                    PoolNet_Pump(PoolNet_Now());
                }
                gG.state = ST_TITLE;
            }
            const char *wname = (gG.winner == 0u)
                ? (gG.p1_name[0] ? gG.p1_name : "PLAYER 1")
                : (gG.p2_name[0] ? gG.p2_name : (gG.mode == MODE_1P_CPU ? "CPU" : "PLAYER 2"));
            if (gG.hud_dirty) update_hud();
            present_modal_3d("MATCH COMPLETE!", wname, "WINS THE RACK!",
                             "A: PLAY AGAIN   B: TITLE", RGB332(2, 7, 1));
            wait_vblank();
            continue;
        }

        /* Pause shortcut (not while typing chat) */
        if (!gG.chat_open && (pr_p1 & BTN_START)) {
            gG.pause_sel = 0u;
            gG.state = ST_PAUSED;
            gG.hud_dirty = 1u;
            continue;
        }

        /* ==================== Active Gameplay (Aim / Place / Sim) ==================== */
        if (gG.state == ST_PLAY_AIM || gG.state == ST_PLAY_PLACE) {
            uint16_t act_held = 0u, act_pr = 0u, act_rel = 0u;
            uint8_t  have_step = 1u;

            if (gG.mode == MODE_UZENET) {
                /* Pack local gameplay buttons (mask out local camera L/R/SELECT/START/X) */
                uint32_t local_bits = gG.chat_open ? 0UL :
                    (uint32_t)(cur_p1 & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_A | BTN_B | BTN_Y));
                uint32_t pads[2] = { 0UL, 0UL };
                if (PoolNet_Input(PoolNet_Now(), local_bits, pads)) {
                    uint16_t cur_a = (uint16_t)pads[gG.turn];
                    uint16_t prv_a = gPrevNet[gG.turn];
                    act_held = cur_a;
                    act_pr   = (uint16_t)(cur_a & (uint16_t)~prv_a);
                    act_rel  = (uint16_t)(prv_a & (uint16_t)~cur_a);
                    gPrevNet[0] = (uint16_t)pads[0];
                    gPrevNet[1] = (uint16_t)pads[1];
                } else {
                    have_step = 0u;
                }
            } else if (gG.mode == MODE_1P_CPU && gG.turn == 1u) {
                /* CPU turn */
                have_step = 0u;
                if (gG.state == ST_PLAY_PLACE) {
                    respot_cue_ball();
                    gG.ball_in_hand = 0u;
                    gG.state = ST_PLAY_AIM;
                } else {
                    if (gG.ai_timer == 0u) plan_cpu_shot();
                    {
                        uint16_t nt = (uint16_t)gG.ai_timer + dt_vb;
                        gG.ai_timer = (nt > 255u) ? 255u : (uint8_t)nt;
                    }
                    int16_t da = (int16_t)gG.ai_target_deg - (int16_t)gG.aim_deg;
                    if (da > 180) da -= 360; else if (da < -180) da += 360;
                    if (da > 4) gG.aim_deg = (uint16_t)((gG.aim_deg + 4u) % 360u);
                    else if (da < -4) gG.aim_deg = (uint16_t)((gG.aim_deg + 356u) % 360u);
                    else {
                        gG.aim_deg = gG.ai_target_deg;
                        if (gG.ai_timer > 35u) {
                            gG.power = gG.ai_target_pwr;
                            strike_cue_ball(gG.aim_deg, gG.power, 0, 0);
                        }
                    }
                }
            } else if (gG.mode == MODE_2P_LOCAL && gG.turn == 1u && cur_p2 != 0u) {
                act_held = cur_p2;
                act_pr   = pr_p2;
                act_rel  = 0u;
            } else {
                act_held = cur_p1;
                act_pr   = pr_p1;
                act_rel  = rel_p1;
            }

            if (have_step && gG.state == ST_PLAY_PLACE) {
                int16_t nx = (int16_t)FX_TO_INT(gBalls[0].x);
                int16_t ny = (int16_t)FX_TO_INT(gBalls[0].y);
                if (act_held & BTN_LEFT)  nx -= 2;
                if (act_held & BTN_RIGHT) nx += 2;
                if (act_held & BTN_UP)    ny -= 2;
                if (act_held & BTN_DOWN)  ny += 2;
                if (cue_spot_clear(nx, ny)) {
                    gBalls[0].x = FX_FROM_INT(nx);
                    gBalls[0].y = FX_FROM_INT(ny);
                }
                if (act_pr & BTN_A) {
                    gG.ball_in_hand = 0u;
                    gG.state = ST_PLAY_AIM;
                    gG.hud_dirty = 1u;
                }
            } else if (have_step && gG.state == ST_PLAY_AIM) {
                /* Practice mode Y: quick restore snapshot */
                if (gG.mode == MODE_PRACTICE && (act_pr & BTN_X) && gG.snap_saved) {
                    spiram_read_block(SPIRAM_SNAP_BASE, (uint8_t *)gBalls, sizeof(gBalls));
                    set_banner_P(PSTR("SHOT RESTORED!"), 70u);
                }

                if (act_held & BTN_Y) {
                    /* Hold Y + D-pad to adjust cue-ball English/Spin */
                    if ((act_pr & BTN_LEFT)  && gG.spin_x > -3) { gG.spin_x--; gG.hud_dirty = 1u; }
                    if ((act_pr & BTN_RIGHT) && gG.spin_x <  3) { gG.spin_x++; gG.hud_dirty = 1u; }
                    if ((act_pr & BTN_UP)    && gG.spin_y <  3) { gG.spin_y++; gG.hud_dirty = 1u; }
                    if ((act_pr & BTN_DOWN)  && gG.spin_y > -3) { gG.spin_y--; gG.hud_dirty = 1u; }
                } else if (gG.charging) {
                    /* Smooth power meter sweep while holding A; release A to shoot, B to cancel */
                    int16_t np = (int16_t)gG.power + gG.power_dir * 5;
                    if (np >= 100) { np = 100; gG.power_dir = -1; }
                    if (np <= 12)  { np = 12;  gG.power_dir =  1; }
                    gG.power = (uint8_t)np;
                    gG.hud_dirty = 1u;
                    if (act_pr & BTN_B) {
                        gG.charging = 0u;
                        gG.hud_dirty = 1u;
                    } else if (act_rel & BTN_A) {
                        if (gG.mode == MODE_PRACTICE) {
                            spiram_write_block(SPIRAM_SNAP_BASE, (const uint8_t *)gBalls, sizeof(gBalls));
                            gG.snap_saved = 1u;
                        }
                        strike_cue_ball(gG.aim_deg, gG.power, gG.spin_x, gG.spin_y);
                    }
                } else {
                    uint8_t step = (act_held & BTN_B) ? 1u : 3u;
                    if (act_held & BTN_LEFT)  gG.aim_deg = (uint16_t)((gG.aim_deg + 360u - step) % 360u);
                    if (act_held & BTN_RIGHT) gG.aim_deg = (uint16_t)((gG.aim_deg + step) % 360u);
                    if (gG.mode != MODE_UZENET && gPad.mouse_dx != 0) {
                        int16_t md = (int16_t)gG.aim_deg + (gPad.mouse_dx >> 1);
                        while (md < 0) md += 360;
                        gG.aim_deg = (uint16_t)(md % 360);
                    }
                    if ((act_held & BTN_UP)   && gG.power < 100u) { gG.power += 2u; gG.hud_dirty = 1u; }
                    if ((act_held & BTN_DOWN) && gG.power > 14u)  { gG.power -= 2u; gG.hud_dirty = 1u; }
                    /* Cycle called 8-ball pocket with X offline when on 8-ball */
                    if (gG.mode != MODE_UZENET && (act_pr & BTN_X)) {
                        gG.call_pocket = (uint8_t)((gG.call_pocket + 1u) % 6u);
                        gG.hud_dirty = 1u;
                    }
                    if (act_pr & BTN_A) {
                        gG.charging = 1u;
                        gG.power = 18u;
                        gG.power_dir = 1;
                        gG.hud_dirty = 1u;
                    }
                }
            }
        } else if (gG.state == ST_PLAY_SIM) {
            /* Advance deterministic billiards physics (2 steps/render in 1-band, 6 in 2-band) */
            uint8_t sim_steps = (g_coproc.fb_band_h < VIEW_H) ? 6u : 2u;
            for (uint8_t s = 0u; s < sim_steps; s++) {
                Billiards_StepWithPockets(gBalls, MAX_BALLS, &gP, gPk, 6u);
                gG.sim_frames++;
                if (!any_ball_moving() || gG.sim_frames > 240u) {
                    evaluate_turn_end();
                    break;
                }
            }
        }

        /* ==================== Render 256-Color 3D Scene & HUD ==================== */
        if (gG.hud_dirty) update_hud();

        Pool3dViewState vs;
        vs.yaw          = gG.cam_yaw;
        vs.pitch_mode   = gG.cam_mode;
        vs.show_aim     = (gG.state == ST_PLAY_AIM) ? 1u : 0u;
        vs.aim_deg      = gG.aim_deg;
        vs.pullback_px  = gG.charging ? (uint8_t)(gG.power >> 2) : 0u;
        vs.call_pocket  = (gG.group[gG.turn] != 0u && count_group_rem(gG.group[gG.turn]) == 0u)
                          ? gG.call_pocket : 0xFFu;
        vs.ball_in_hand = (gG.state == ST_PLAY_PLACE) ? 1u : 0u;
        vs.frame_tick   = gG.tick;

        present_table_3d(&vs);
        pool_ccc_audio_pump();
        wait_vblank();
    }
    return 0;
}
