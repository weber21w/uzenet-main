/*
 * ft_main.c - FreeTennis 16-Color 4bpp Coprocessor Edition
 *             (160x168 4bpp SPI-RAM Video + 160x144 True 3D Stadium +
 *              IMA ADPCM Music/SFX + Grand Slam Tour + UzeNet v4 Lockstep).
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/eeprom.h>
#include <stdint.h>
#include <string.h>

#include "ft_config.h"
#include "spiram.h"
#include "snes_pad.h"
#include "ft_audio.h"
#include "ft_sd_pack.h"
#include "ft_coproc.h"
#include "ft_hud.h"
#include "ft_render3d.h"

#include "../TennisTypes.h"
#include "../TennisData.h"
#include "../TennisInput.h"
#include "../TennisPhysics.h"
#include "../TennisProfiles.h"
#include "../TennisPlay.h"
#include "../TennisAI.h"
#include "../network/FreeTennisNet.h"

#define FT_COMPAT_VER 0x00010001UL
#define FT_NET_FLAG_SETUP 0x8000u
#define FT_NET_FLAG_LEAVE 0x4000u
#define FT_EEPROM_ADDR    ((void *)0x0200u)

/* ==================== Shared Globals with video_4bpp.S ==================== */
volatile uint16_t g_scanline = 0u;
volatile uint8_t  g_video_spi_enable = 0u;
volatile uint8_t  g_in_stream_mode = 1u;
volatile uint8_t  g_pal_surface = 0u;

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
static volatile uint16_t g_vblank_counter  = 0u;
static volatile uint8_t  g_vblank_flag     = 0u;

static uint32_t g_back_fb = SPIRAM_FB1_BASE;

/* ==================== Timing & Video Blank ISR ==================== */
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
        SYNC_PORT &= (uint8_t)~(1 << SYNC_PIN_BIT);
        delay_loops8(22u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else {
        delay_loops16(180u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops8(45u);
        SYNC_PORT &= (uint8_t)~(1 << SYNC_PIN_BIT);
        delay_loops16(193u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    }
}

static inline __attribute__((always_inline)) void feed_audio_pwm(void) {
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
        if (line == PA7_GUARD_LINE) {
            ft_net_isr_pause_if_active();
        }
        if (g_video_spi_enable && line == PREFETCH_LINE) {
            g_fb_display_base = g_fb_pending_base;
            spiram_seq_read_begin(g_fb_display_base);
        }
    }

    if (line == VBLANK_LINE) {
        g_vblank_flag = 1u;
        g_vblank_counter++;
    }

    line++;
    if (line >= TOTAL_LINES) line = 0u;
    g_scanline = line;
}

uint16_t ft_vblank_counter(void) {
    uint16_t a, b;
    do { a = g_vblank_counter; b = g_vblank_counter; } while (a != b);
    return a;
}

void ft_wait_vblank(void) {
    while (!g_vblank_flag) {
        ft_coproc_uart_pump();
        ft_audio_pump();
    }
    g_vblank_flag = 0u;
    ft_audio_music_refill();
    ft_audio_pump();
}

static void set_display_base_atomic(uint32_t base) {
    uint8_t sreg = SREG;
    cli();
    g_fb_pending_base = base;
    SREG = sreg;
}

static void present_back_buffer(void) {
    set_display_base_atomic(g_back_fb);
    g_back_fb = (g_back_fb == SPIRAM_FB0_BASE) ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
}

/* ==================== Game State, Save Data & Modes ==================== */
enum {
    ST_TITLE = 0,
    ST_SETUP,
    ST_TOUR_BRACKET,
    ST_PLAY,
    ST_PAUSE,
    ST_SUMMARY,
    ST_ONLINE_LOBBY,
    ST_OPTIONS
};

enum {
    MODE_QUICK_1P = 0,
    MODE_TOUR,
    MODE_LOCAL_2P,
    MODE_ONLINE,
    MODE_CPU_EXHIB,
    MODE_OPTIONS,
    MODE_TITLE_COUNT
};

typedef struct __attribute__((packed)) {
    uint8_t  magic[4];   /* "FT4B" */
    uint16_t wins;
    uint16_t losses;
    uint8_t  trophies;
    uint8_t  music_on;
    uint8_t  audio_on;
    uint8_t  cam_mode;
    uint8_t  surface;
    uint8_t  format;
    uint8_t  p1_prof;
    uint8_t  checksum;
} FtSaveData;

/* Exported globals (also readable by automated CUzeBoxEX verification harness!) */
uint8_t         ft_state = ST_TITLE;
uint8_t         ft_online_active = 0u;
uint8_t         ft_online_coproc_up = 0u;
uint8_t         ft_online_setup_done = 0u;
uint16_t        ft_frame_count = 0u;
TennisPlayer    ft_players[2];
TennisBall      ft_ball;
TennisPlayState ft_play;

static TennisAIState g_ai[2];
static DualPadState  g_pads;
static FtSaveData    g_save;

static uint8_t  g_title_sel = 0u;
static uint8_t  g_setup_sel = 0u;
static uint8_t  g_pause_sel = 0u;
static uint8_t  g_opt_sel   = 0u;
static uint8_t  g_game_mode = MODE_QUICK_1P;
static uint8_t  g_tour_round = 0u;
static uint8_t  g_p1_prof = TENNIS_PLAYER_MATS;
static uint8_t  g_p2_prof = TENNIS_PLAYER_PETE;
static uint8_t  g_surface = TENNIS_SURFACE_CEMENT;
static uint8_t  g_format  = FT_FORMAT_1SET;
static uint8_t  g_cam_mode = FT_CAM_DYNAMIC;
static uint8_t  g_cur_track = 0xFFu;
static uint8_t  g_cheer_timer = 0u;
static uint8_t  g_bounce_timer = 0u;
static int16_t  g_bounce_x_cm = 0;
static int16_t  g_bounce_z_cm = 0;
static uint8_t  g_callout_timer = 0u;
static uint8_t  g_callout_code = FT_CALL_NONE;
static uint8_t  g_summary_saved = 0u;
static uint16_t g_online_prev_pad[2] = { 0u, 0u };
static uint8_t  g_online_peer_left = 0u;
static uint16_t g_online_steps = 0u;
static uint16_t g_hud_sig[2] = { 0xFFFFu, 0xFFFFu };
static FtTrailPt g_trail[3];

static void invalidate_hud(void) {
    g_hud_sig[0] = 0xFFFFu;
    g_hud_sig[1] = 0xFFFFu;
}

/* ==================== EEPROM Save / Load ==================== */
static uint8_t save_checksum(const FtSaveData *s) {
    const uint8_t *p = (const uint8_t *)s;
    uint8_t c = 0x5Au;
    for (uint8_t i = 0u; i < (uint8_t)(sizeof(FtSaveData) - 1u); i++) c ^= p[i];
    return c;
}

static void ft_save_write(void) {
    g_save.magic[0] = 'F'; g_save.magic[1] = 'T'; g_save.magic[2] = '4'; g_save.magic[3] = 'B';
    g_save.music_on = ft_audio_music_enabled();
    g_save.audio_on = ft_audio_enabled();
    g_save.cam_mode = g_cam_mode;
    g_save.surface  = g_surface;
    g_save.format   = g_format;
    g_save.p1_prof  = g_p1_prof;
    g_save.checksum = save_checksum(&g_save);
    eeprom_update_block(&g_save, FT_EEPROM_ADDR, sizeof(g_save));
}

static void ft_save_load(void) {
    eeprom_read_block(&g_save, FT_EEPROM_ADDR, sizeof(g_save));
    if (g_save.magic[0] == 'F' && g_save.magic[1] == 'T' &&
        g_save.magic[2] == '4' && g_save.magic[3] == 'B' &&
        g_save.checksum == save_checksum(&g_save)) {
        ft_audio_set_enabled(g_save.audio_on ? 1u : 0u);
        ft_audio_set_music_enabled(g_save.music_on ? 1u : 0u);
        g_cam_mode = (g_save.cam_mode <= FT_CAM_CLOSE) ? g_save.cam_mode : FT_CAM_DYNAMIC;
        g_surface  = (g_save.surface < TENNIS_SURFACE_COUNT) ? g_save.surface : TENNIS_SURFACE_CEMENT;
        g_format   = (g_save.format < FT_FORMAT_COUNT) ? g_save.format : FT_FORMAT_1SET;
        g_p1_prof  = (g_save.p1_prof < TENNIS_PLAYER_COUNT) ? g_save.p1_prof : TENNIS_PLAYER_MATS;
    } else {
        memset(&g_save, 0, sizeof(g_save));
        g_save.music_on = 1u;
        g_save.audio_on = 1u;
        g_cam_mode = FT_CAM_DYNAMIC;
        g_surface  = TENNIS_SURFACE_CEMENT;
        g_format   = FT_FORMAT_1SET;
        g_p1_prof  = TENNIS_PLAYER_MATS;
    }
}

static void play_music_track(uint8_t track_idx) {
    if (g_cur_track == track_idx) return;
    uint32_t bytes = 0UL;
    uint8_t div = 2u;
    if (ft_sd_pack_load_music(track_idx, &bytes, &div)) {
        ft_audio_music_start(bytes, div);
        g_cur_track = track_idx;
    }
}

static void set_active_surface(uint8_t surf) {
    if (surf >= TENNIS_SURFACE_COUNT) surf = 0u;
    g_surface = surf;
    g_pal_surface = surf;
    TennisPhysics_SetSurface((TennisSurfaceId)surf);
}

/* ==================== String Tables ==================== */
static const char *profile_name_p(uint8_t p) {
    if (p == TENNIS_PLAYER_IVAN) return PSTR("IVAN");
    if (p == TENNIS_PLAYER_PETE) return PSTR("PETE");
    return PSTR("MATS");
}

static const char *profile_style_p(uint8_t p) {
    if (p == TENNIS_PLAYER_IVAN) return PSTR("POWER BASELINE");
    if (p == TENNIS_PLAYER_PETE) return PSTR("SERVE & VOLLEY");
    return PSTR("ALL-COURT SPIN");
}

static const char *surface_name_p(uint8_t s) {
    if (s == TENNIS_SURFACE_GRASS) return PSTR("WIMBLEDON GRASS");
    if (s == TENNIS_SURFACE_CLAY)  return PSTR("ROLAND CLAY");
    return PSTR("HARD COURT");
}

static const char *surface_short_p(uint8_t s) {
    if (s == TENNIS_SURFACE_GRASS) return PSTR("GRS");
    if (s == TENNIS_SURFACE_CLAY)  return PSTR("CLY");
    return PSTR("HRD");
}

static const char *format_name_p(uint8_t f) {
    if (f == FT_FORMAT_3SET)     return PSTR("BEST OF 3 SETS");
    if (f == FT_FORMAT_TIEBREAK) return PSTR("7-PT TIEBREAK");
    return PSTR("1-SET PRO MATCH");
}

static const char *cam_name_p(uint8_t c) {
    if (c == FT_CAM_BROADCAST) return PSTR("BROADCAST");
    if (c == FT_CAM_CLOSE)     return PSTR("CLOSE CAM");
    return PSTR("DYNAMIC");
}

static const char *callout_text_p(uint8_t c) {
    switch (c) {
        case FT_CALL_FAULT:  return PSTR("FAULT!");
        case FT_CALL_DOUBLE: return PSTR("DBL FAULT!");
        case FT_CALL_LET:    return PSTR("NET LET");
        case FT_CALL_OUT:    return PSTR("OUT!");
        case FT_CALL_ACE:    return PSTR("ACE!!");
        case FT_CALL_POINT:  return PSTR("WINNER!");
        case FT_CALL_GAME:   return PSTR("GAME!");
        case FT_CALL_SET:    return PSTR("SET!");
        case FT_CALL_MATCH:  return PSTR("MATCH!");
        default:             return PSTR("");
    }
}

/* ==================== Gameplay Start & Audio/VFX Event Pump ==================== */
static void clear_vfx(void) {
    g_cheer_timer = 0u;
    g_bounce_timer = 0u;
    g_callout_timer = 0u;
    g_callout_code = FT_CALL_NONE;
    for (uint8_t i = 0u; i < 3u; i++) g_trail[i].valid = 0u;
}

static void start_match(uint8_t cpu0, uint8_t cpu1, uint8_t surf, uint8_t p0, uint8_t p1, uint8_t fmt) {
    set_active_surface(surf);
    ft_players[0].profile = p0;
    ft_players[1].profile = p1;
    ft_play.cpu_p1 = cpu0;
    ft_play.cpu_p2 = cpu1;
    TennisPlay_SetFormat(&ft_play, fmt);
    TennisAI_Init(&g_ai[0]);
    TennisAI_Init(&g_ai[1]);
    TennisPlay_RestartMatch(&ft_ball, &ft_play, ft_players);
    ft_render3d_reset_cam();
    clear_vfx();
    invalidate_hud();
    g_summary_saved = 0u;
}

static uint8_t  g_fb_dirty_both = 0u;
static uint8_t  g_online_need_render = 0u;

static void enter_title(void) {
    if (ft_online_active) {
        ft_net_close();
        ft_online_active = 0u;
        ft_online_setup_done = 0u;
        /* Restore coprocessor either via warm PA7 online mux or fresh standalone boot */
        if (ft_net_reusable()) {
            if (!ft_online_coproc_up) {
                if (ft_coproc_init_online_mux(ft_net_active_ubrr()) &&
                    ft_coproc_setup_3d_scene()) {
                    ft_online_coproc_up = 1u;
                }
            }
        } else {
            ft_online_coproc_up = 0u;
            if (ft_coproc_init_standalone()) {
                (void)ft_coproc_setup_3d_scene();
            }
        }
    }
    ft_state = ST_TITLE;
    g_online_peer_left = 0u;
    start_match(1u, 1u, g_surface, TENNIS_PLAYER_MATS, TENNIS_PLAYER_PETE, FT_FORMAT_1SET);
    play_music_track(0u);
}

static void process_gameplay_events(uint8_t silent) {
    uint8_t ev = ft_play.events;
    ft_play.events = 0u;
    if (!ev) return;

    if (ev & FT_EVT_BOUNCE) {
        g_bounce_timer = 15u;
        g_bounce_x_cm = (int16_t)(ft_ball.pos.x >> FT_SHIFT);
        g_bounce_z_cm = (int16_t)(ft_ball.pos.z >> FT_SHIFT);
        if (!silent) ft_audio_trigger(FT_SFX_BOUNCE);
    }
    if (ev & FT_EVT_HIT_HARD) {
        if (!silent) ft_audio_trigger(FT_SFX_HIT_HARD);
    } else if (ev & FT_EVT_HIT_NORM) {
        if (!silent) ft_audio_trigger(FT_SFX_HIT_NORM);
    }
    if (ev & FT_EVT_NET) {
        if (!silent) ft_audio_trigger(FT_SFX_NET);
    }
    if (ev & (FT_EVT_FAULT | FT_EVT_DOUBLE_FAULT | FT_EVT_OUT)) {
        if (!silent) ft_audio_trigger(FT_SFX_FAULT);
    }
    if (ev & FT_EVT_POINT_WON) {
        g_cheer_timer = 45u;
        if (!silent) ft_audio_trigger(FT_SFX_CHEER);
    }
    if (ft_play.last_callout != FT_CALL_NONE) {
        g_callout_code = ft_play.last_callout;
        g_callout_timer = 40u;
        ft_play.last_callout = FT_CALL_NONE;
    }
}

static void step_tennis_tick(const uint16_t pads[2], const uint16_t pressed[2], uint8_t silent) {
    uint16_t eff_pad[2], eff_prs[2];
    uint16_t ai_prs0 = 0u, ai_prs1 = 0u;

    if (ft_play.cpu_p1) {
        eff_pad[0] = TennisAI_UpdateP1(&g_ai[0], &ft_ball, &ft_play, ft_players, &ai_prs0);
        eff_prs[0] = ai_prs0;
    } else {
        eff_pad[0] = pads[0];
        eff_prs[0] = pressed[0];
    }
    if (ft_play.cpu_p2) {
        eff_pad[1] = TennisAI_UpdateP2(&g_ai[1], &ft_ball, &ft_play, ft_players, &ai_prs1);
        eff_prs[1] = ai_prs1;
    } else {
        eff_pad[1] = pads[1];
        eff_prs[1] = pressed[1];
    }

    if (TennisPlay_IsMovementEnabled(&ft_play, 0u)) TennisInput_UpdatePlayer(&ft_players[0], eff_pad[0]);
    else TennisInput_StopPlayer(&ft_players[0]);

    if (TennisPlay_IsMovementEnabled(&ft_play, 1u)) TennisInput_UpdatePlayer(&ft_players[1], eff_pad[1]);
    else TennisInput_StopPlayer(&ft_players[1]);

    if (TennisPlay_BeforePhysics(&ft_ball, &ft_play, ft_players, eff_pad, eff_prs)) {
        TennisPhysics_UpdateBall(&ft_ball);
        TennisPlay_AfterPhysics(&ft_ball, &ft_play, ft_players);
    }
    process_gameplay_events(silent);
}

static void record_ball_trail(void) {
    g_trail[2] = g_trail[1];
    g_trail[1] = g_trail[0];
    if (ft_play.phase == TENNIS_PHASE_RALLY && !(ft_ball.flags & TENNIS_BALL_STOPPED)) {
        g_trail[0].x_cm  = (int16_t)(ft_ball.pos.x >> FT_SHIFT);
        g_trail[0].y_cm  = (int16_t)(ft_ball.pos.y >> FT_SHIFT);
        g_trail[0].z_cm  = (int16_t)(ft_ball.pos.z >> FT_SHIFT);
        g_trail[0].valid = 1u;
    } else {
        g_trail[0].valid = 0u;
    }
}

/* Mirror Seat 1's joypad so LEFT/RIGHT/UP/DOWN/SL/SR feel natural from behind P2! */
static uint16_t mirror_seat1_pad(uint16_t pad) {
    uint16_t out = pad & (uint16_t)~(BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN | BTN_SL | BTN_SR);
    if (pad & BTN_LEFT)  out |= BTN_RIGHT;
    if (pad & BTN_RIGHT) out |= BTN_LEFT;
    if (pad & BTN_UP)    out |= BTN_DOWN;
    if (pad & BTN_DOWN)  out |= BTN_UP;
    if (pad & BTN_SL)    out |= BTN_SR;
    if (pad & BTN_SR)    out |= BTN_SL;
    return out;
}

/* ==================== 3D Viewport & HUD Drawing ==================== */
static void render_3d_viewport(uint32_t dst_fb, uint8_t cam_override, uint8_t flip_view) {
    if (ft_online_active) {
        if (!ft_online_coproc_up) {
            if (ft_net_coproc_idle()) {
                ft_net_pause_for_coproc();
                if (ft_coproc_init_online_mux(ft_net_active_ubrr()) &&
                    ft_coproc_setup_3d_scene()) {
                    ft_online_coproc_up = 1u;
                }
            }
            if (!ft_online_coproc_up) return;
        }
        if (!ft_net_coproc_idle()) return;
        ft_net_pause_for_coproc();
    }

    FtRenderScene sc;
    sc.players      = ft_players;
    sc.ball         = &ft_ball;
    sc.play         = &ft_play;
    sc.surface      = g_surface;
    sc.cam_mode     = cam_override;
    sc.flip_view    = flip_view;
    sc.cheer_timer  = g_cheer_timer;
    sc.bounce_timer = g_bounce_timer;
    sc.bounce_x_cm  = g_bounce_x_cm;
    sc.bounce_z_cm  = g_bounce_z_cm;
    sc.frame_num    = ft_frame_count;
    sc.trail[0]     = g_trail[0];
    sc.trail[1]     = g_trail[1];
    sc.trail[2]     = g_trail[2];

    (void)ft_render3d_frame(&sc, dst_fb);
}

static void put_point_str(uint8_t col, uint8_t p_idx, uint8_t fg, uint8_t bg) {
    const TennisScore *s = &ft_play.score;
    if (s->flags & TENNIS_SCORE_TIEBREAK) {
        ft_hud_band_u16(col, s->tie_points[p_idx], 2u, fg, bg);
        return;
    }
    static const char PTS[5][3] PROGMEM = { "00", "15", "30", "40", "AD" };
    uint8_t v = (s->points[p_idx] > 4u) ? 4u : s->points[p_idx];
    ft_hud_band_pstr(col, PTS[v], fg, bg);
}

static void draw_match_hud(uint32_t dst_fb, uint8_t flip_view, const char *override_p) {
    uint8_t fb_idx = (dst_fb == SPIRAM_FB0_BASE) ? 0u : 1u;
    const TennisScore *s = &ft_play.score;
    uint16_t sig = (uint16_t)(
        (uint16_t)s->points[0] | ((uint16_t)s->points[1] << 3) |
        ((uint16_t)s->games[0] << 6) | ((uint16_t)s->games[1] << 9) |
        ((uint16_t)s->sets[0] << 12) | ((uint16_t)s->sets[1] << 14)) ^
        (uint16_t)((uint16_t)s->tie_points[0] * 31u + (uint16_t)s->tie_points[1] * 17u +
                   (uint16_t)s->server * 131u + (uint16_t)g_surface * 53u +
                   (uint16_t)(ft_players[0].sprint_left_cm >> 5) * 7u +
                   (uint16_t)(ft_players[1].sprint_left_cm >> 5) * 11u +
                   (uint16_t)(g_callout_timer > 0u ? (g_callout_code + 1u) : 0u) * 257u +
                   (uint16_t)ft_play.rally_hits * 37u +
                   (uint16_t)ft_play.phase * 19u +
                   (uint16_t)(override_p ? (uint16_t)(uintptr_t)override_p : 0u));
    if (g_hud_sig[fb_idx] == sig) return;
    g_hud_sig[fb_idx] = sig;

    ft_hud_set_target_fb(dst_fb);

    uint8_t p_left  = flip_view ? 1u : 0u;
    uint8_t p_right = flip_view ? 0u : 1u;

    /* Top Scoreboard (y = 0..7, clean 1-col overscan margin):
     * [P1* S-G PP]  HRD  [P2* S-G PP] */
    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(1u, ft_online_active ? PSTR("YOU") : profile_name_p(ft_players[p_left].profile),
                     COL_P1_HI, COL_SKY_TOP);
    if (s->server == p_left) ft_hud_band_char(5u, '*', COL_BALL, COL_SKY_TOP);
    ft_hud_band_u16(7u, s->sets[p_left], 1u, COL_GOLD, COL_SKY_TOP);
    ft_hud_band_char(8u, '-', COL_SKY_HORIZ, COL_SKY_TOP);
    ft_hud_band_u16(9u, s->games[p_left], 1u, COL_WHITE, COL_SKY_TOP);
    put_point_str(11u, p_left, COL_BALL, COL_SKY_TOP);

    if (ft_online_active) {
        ft_hud_band_pstr(16u, PSTR("[NET]"), COL_P1_HI, COL_BLACK);
    } else if (g_game_mode == MODE_TOUR) {
        ft_hud_band_pstr(15u, PSTR("RD"), COL_GOLD, COL_SKY_TOP);
        ft_hud_band_u16(17u, (uint16_t)(g_tour_round + 1u), 1u, COL_WHITE, COL_SKY_TOP);
        ft_hud_band_pstr(19u, surface_short_p(g_surface), COL_SKY_HORIZ, COL_SKY_TOP);
    } else {
        ft_hud_band_pstr(17u, surface_short_p(g_surface), COL_GOLD, COL_BLACK);
    }

    ft_hud_band_pstr(24u, ft_online_active ? PSTR("OPP") : profile_name_p(ft_players[p_right].profile),
                     COL_P2_MAIN, COL_SKY_TOP);
    if (s->server == p_right) ft_hud_band_char(28u, '*', COL_BALL, COL_SKY_TOP);
    ft_hud_band_u16(30u, s->sets[p_right], 1u, COL_GOLD, COL_SKY_TOP);
    ft_hud_band_char(31u, '-', COL_SKY_HORIZ, COL_SKY_TOP);
    ft_hud_band_u16(32u, s->games[p_right], 1u, COL_WHITE, COL_SKY_TOP);
    put_point_str(34u, p_right, COL_BALL, COL_SKY_TOP);
    ft_hud_flush_band(0u);

    /* Bottom Row 1 (y = 152..159): Dual Sprint Stamina Bars + Live Callout/Rally */
    ft_hud_begin_band(COL_SHADE);
    uint8_t s0 = (uint8_t)(((uint32_t)ft_players[p_left].sprint_left_cm * 34UL) / TENNIS_MAX_SPRINT_CM);
    uint8_t s1 = (uint8_t)(((uint32_t)ft_players[p_right].sprint_left_cm * 34UL) / TENNIS_MAX_SPRINT_CM);
    ft_hud_band_pstr(1u, PSTR("S1"), COL_P1_HI, COL_SHADE);
    ft_hud_band_bar(0u, 3u, 9u, s0, COL_P1_HI, COL_BLACK, COL_STADIUM);

    if (g_callout_timer > 0u && g_callout_code != FT_CALL_NONE) {
        ft_hud_band_pstr(15u, callout_text_p(g_callout_code), COL_GOLD, COL_SHADE);
    } else if (ft_play.phase == TENNIS_PHASE_SERVE_READY) {
        if (s->server == p_left && (!ft_play.cpu_p1 || flip_view))
            ft_hud_band_pstr(13u, ft_play.serve_faults ? PSTR("2ND SERVE A/B") : PSTR("SERVE: A OR B"), COL_BALL, COL_SHADE);
        else
            ft_hud_band_pstr(14u, PSTR("READY RECEIVE"), COL_WHITE, COL_SHADE);
    } else if (ft_play.rally_hits > 0u) {
        ft_hud_band_pstr(15u, PSTR("RALLY "), COL_SKY_HORIZ, COL_SHADE);
        ft_hud_band_u16(21u, ft_play.rally_hits, 2u, COL_WHITE, COL_SHADE);
    } else {
        ft_hud_band_pstr(13u, PSTR("FREE TENNIS 3D"), COL_GOLD, COL_SHADE);
    }

    ft_hud_band_bar(1u, 28u, 9u, s1, COL_P2_MAIN, COL_BLACK, COL_STADIUM);
    ft_hud_band_pstr(37u, PSTR("S2"), COL_P2_MAIN, COL_SHADE);
    ft_hud_flush_band(HUD_Y_START);

    /* Bottom Row 2 (y = 160..167): Controls or Pause Prompt */
    ft_hud_begin_band(COL_BLACK);
    if (override_p) {
        ft_hud_band_pstr(1u, override_p, COL_GOLD, COL_BLACK);
    } else if (ft_online_active) {
        ft_hud_band_pstr(1u, PSTR("A:TOP B:SLC Y:LOB X:SPR SE+ST:QUIT"), COL_SKY_HORIZ, COL_BLACK);
    } else {
        ft_hud_band_pstr(1u, PSTR("A:TOP B:SLC Y:LOB X:SPR L/R:AIM ST:MNU"), COL_SKY_HORIZ, COL_BLACK);
    }
    ft_hud_flush_band((uint8_t)(HUD_Y_START + 8u));
}

static void draw_title_hud(uint32_t dst_fb) {
    uint8_t fb_idx = (dst_fb == SPIRAM_FB0_BASE) ? 0u : 1u;
    uint16_t sig = (uint16_t)(0xA000u | ((uint16_t)g_title_sel << 4) |
                              ((uint16_t)g_surface << 1) | ft_audio_music_enabled());
    if (g_hud_sig[fb_idx] == sig) return;
    g_hud_sig[fb_idx] = sig;

    static const char *const MENU_ITEMS[MODE_TITLE_COUNT] = {
        "1P QUICK MATCH",
        "GRAND SLAM TOUR",
        "2P LOCAL VERSUS",
        "ONLINE (UZENET)",
        "CPU EXHIBITION",
        "OPTIONS & HELP"
    };
    ft_hud_set_target_fb(dst_fb);

    /* Top Title Banner */
    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(1u, PSTR("FREETENNIS 3D"), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_pstr(16u, PSTR("16-COLOR COPROC"), COL_P1_HI, COL_SKY_TOP);
    ft_hud_band_pstr(33u, surface_short_p(g_surface), COL_BALL, COL_BLACK);
    ft_hud_flush_band(0u);

    /* Bottom Row 1: Interactive Mode Selector */
    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(1u, PSTR("<<"), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_str(5u, MENU_ITEMS[g_title_sel], COL_WHITE, COL_P1_MAIN);
    ft_hud_band_pstr(23u, PSTR(">>"), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_pstr(27u, PSTR("A/ST: GO!"), COL_BALL, COL_SKY_TOP);
    ft_hud_flush_band(HUD_Y_START);

    /* Bottom Row 2: Quick Shortcuts */
    ft_hud_begin_band(COL_BLACK);
    ft_hud_band_pstr(1u, PSTR("L/R:MODE  SEL:COURT  X:MUS"), COL_SKY_HORIZ, COL_BLACK);
    ft_hud_band_pstr(30u, ft_audio_music_enabled() ? PSTR("MUS:ON") : PSTR("MUS:--"),
                     ft_audio_music_enabled() ? COL_GOLD : COL_STADIUM, COL_BLACK);
    ft_hud_flush_band((uint8_t)(HUD_Y_START + 8u));
}

static void draw_stat_row(uint8_t y, const char *label_p, uint8_t prof, uint8_t selected) {
    uint8_t bg = selected ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg);
    ft_hud_band_pstr(1u, selected ? PSTR(">") : PSTR(" "), COL_GOLD, bg);
    ft_hud_band_pstr(2u, label_p, COL_GOLD, bg);
    ft_hud_band_pstr(11u, profile_name_p(prof), COL_WHITE, bg);
    ft_hud_band_pstr(17u, profile_style_p(prof), COL_P1_HI, bg);
    ft_hud_flush_band(y);

    /* Stat bars on next line (PWR & SPN) */
    ft_hud_begin_band(COL_SHADE);
    uint8_t pwr = (uint8_t)(((uint32_t)TennisProfile_MaxShotPowerCMS(prof) * 32UL) / 2700UL);
    uint8_t spn = (uint8_t)(((uint32_t)TennisProfile_TopSpin(prof) * 32UL) / 760UL);
    ft_hud_band_pstr(3u, PSTR("PWR"), COL_SKY_HORIZ, COL_SHADE);
    ft_hud_band_bar(0u, 7u, 9u, pwr, COL_BALL, COL_BLACK, COL_STADIUM);
    ft_hud_band_pstr(18u, PSTR("SPN"), COL_SKY_HORIZ, COL_SHADE);
    ft_hud_band_bar(1u, 22u, 9u, spn, COL_GOLD, COL_BLACK, COL_STADIUM);
    ft_hud_flush_band((uint8_t)(y + 8u));
}

static void draw_setup_screen(uint32_t dst_fb) {
    ft_hud_set_target_fb(dst_fb);
    ft_hud_fill_lines(0u, VIDEO_H, COL_SKY_TOP);

    ft_hud_begin_band(COL_P1_MAIN);
    ft_hud_band_pstr(2u, g_game_mode == MODE_LOCAL_2P ? PSTR("2P LOCAL VERSUS SETUP")
                       : g_game_mode == MODE_CPU_EXHIB ? PSTR("CPU EXHIBITION SETUP")
                       : PSTR("QUICK MATCH SETUP"), COL_GOLD, COL_P1_MAIN);
    ft_hud_flush_band(2u);

    draw_stat_row(12u, PSTR("P1 PRO:"), g_p1_prof, g_setup_sel == 0u);
    draw_stat_row(30u, PSTR("P2 PRO:"), g_p2_prof, g_setup_sel == 1u);

    uint8_t bg2 = (g_setup_sel == 2u) ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg2);
    ft_hud_band_pstr(1u, g_setup_sel == 2u ? PSTR(">") : PSTR(" "), COL_GOLD, bg2);
    ft_hud_band_pstr(2u, PSTR("COURT:  "), COL_GOLD, bg2);
    ft_hud_band_pstr(11u, surface_name_p(g_surface), COL_WHITE, bg2);
    ft_hud_flush_band(48u);

    uint8_t bg3 = (g_setup_sel == 3u) ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg3);
    ft_hud_band_pstr(1u, g_setup_sel == 3u ? PSTR(">") : PSTR(" "), COL_GOLD, bg3);
    ft_hud_band_pstr(2u, PSTR("FORMAT: "), COL_GOLD, bg3);
    ft_hud_band_pstr(11u, format_name_p(g_format), COL_WHITE, bg3);
    ft_hud_flush_band(58u);

    uint8_t bg4 = (g_setup_sel == 4u) ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg4);
    ft_hud_band_pstr(1u, g_setup_sel == 4u ? PSTR(">") : PSTR(" "), COL_GOLD, bg4);
    ft_hud_band_pstr(2u, PSTR("CAMERA: "), COL_GOLD, bg4);
    ft_hud_band_pstr(11u, cam_name_p(g_cam_mode), COL_WHITE, bg4);
    ft_hud_flush_band(68u);

    uint8_t bg5 = (g_setup_sel == 5u) ? COL_COURT_A : COL_SHADE;
    ft_hud_begin_band(bg5);
    ft_hud_band_pstr(10u, PSTR(">>> START MATCH <<<"), COL_BALL, bg5);
    ft_hud_flush_band(82u);

    ft_hud_begin_band(COL_BLACK);
    ft_hud_band_pstr(1u, PSTR("U/D:ROW  L/R:CHANGE  A/ST:PLAY  B:BACK"), COL_SKY_HORIZ, COL_BLACK);
    ft_hud_flush_band(100u);
}

static void draw_tour_bracket(uint32_t dst_fb) {
    static const uint8_t TOUR_SURF[3] = { TENNIS_SURFACE_CLAY, TENNIS_SURFACE_GRASS, TENNIS_SURFACE_CEMENT };
    static const uint8_t TOUR_OPP[3]  = { TENNIS_PLAYER_MATS, TENNIS_PLAYER_IVAN, TENNIS_PLAYER_PETE };

    ft_hud_set_target_fb(dst_fb);
    ft_hud_fill_lines(0u, VIDEO_H, COL_SKY_TOP);

    ft_hud_begin_band(COL_P2_MAIN);
    ft_hud_band_pstr(3u, PSTR("GRAND SLAM CHAMPIONSHIP TOUR"), COL_GOLD, COL_P2_MAIN);
    ft_hud_flush_band(4u);

    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(2u, PSTR("YOUR PRO: "), COL_SKY_HORIZ, COL_SKY_TOP);
    ft_hud_band_pstr(12u, profile_name_p(g_p1_prof), COL_WHITE, COL_SKY_TOP);
    ft_hud_band_pstr(22u, PSTR("TROPHIES: "), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_u16(32u, g_save.trophies, 2u, COL_BALL, COL_SKY_TOP);
    ft_hud_flush_band(18u);

    for (uint8_t r = 0u; r < 3u; r++) {
        uint8_t bg = (r == g_tour_round) ? COL_P1_MAIN : COL_SHADE;
        ft_hud_begin_band(bg);
        ft_hud_band_pstr(1u, (r == g_tour_round) ? PSTR(">") : (r < g_tour_round ? PSTR("*") : PSTR(" ")),
                         COL_GOLD, bg);
        ft_hud_band_pstr(3u, (r == 0u) ? PSTR("QF:") : (r == 1u ? PSTR("SF:") : PSTR("FN:")), COL_GOLD, bg);
        ft_hud_band_pstr(7u, surface_name_p(TOUR_SURF[r]), COL_WHITE, bg);
        ft_hud_band_pstr(24u, PSTR("VS "), COL_SKY_HORIZ, bg);
        ft_hud_band_pstr(27u, profile_name_p(TOUR_OPP[r]), COL_BALL, bg);
        if (r < g_tour_round) ft_hud_band_pstr(33u, PSTR("WON!"), COL_P1_HI, bg);
        ft_hud_flush_band((uint8_t)(34u + r * 18u));
    }

    ft_hud_begin_band(COL_BLACK);
    ft_hud_band_pstr(1u, PSTR("L/R:PRO  A/ST:PLAY ROUND  B:TITLE"), COL_SKY_HORIZ, COL_BLACK);
    ft_hud_flush_band(100u);
}

static void draw_summary_screen(uint32_t dst_fb) {
    uint8_t winner = (ft_play.score.sets[0] >= ft_play.score.sets[1]) ? 0u : 1u;
    if (g_online_peer_left) winner = ft_net_seat();

    ft_hud_set_target_fb(dst_fb);
    ft_hud_fill_lines(0u, VIDEO_H, COL_SKY_TOP);

    uint8_t hdr_bg = (winner == 0u) ? COL_P1_MAIN : COL_P2_MAIN;
    ft_hud_begin_band(hdr_bg);
    if (g_game_mode == MODE_TOUR && winner == 0u && g_tour_round >= 2u) {
        ft_hud_band_pstr(3u, PSTR("*** GRAND SLAM CHAMPION!! ***"), COL_GOLD, hdr_bg);
    } else if (g_online_peer_left) {
        ft_hud_band_pstr(4u, PSTR("OPPONENT LEFT - YOU WIN!"), COL_GOLD, hdr_bg);
    } else {
        ft_hud_band_pstr(6u, PSTR("MATCH COMPLETE - WINNER: "), COL_GOLD, hdr_bg);
        ft_hud_band_pstr(31u, (winner == 0u) ? PSTR("P1") : PSTR("P2"), COL_WHITE, hdr_bg);
    }
    ft_hud_flush_band(4u);

    /* Scoreboard Summary */
    ft_hud_begin_band(COL_SHADE);
    ft_hud_band_pstr(2u, PSTR("PLAYER     SETS  GAMES  ACES  WIN"), COL_GOLD, COL_SHADE);
    ft_hud_flush_band(22u);

    for (uint8_t i = 0u; i < 2u; i++) {
        uint8_t bg = (i == winner) ? COL_COURT_A : COL_SKY_TOP;
        ft_hud_begin_band(bg);
        ft_hud_band_pstr(2u, (i == 0u) ? PSTR("P1 ") : PSTR("P2 "), COL_GOLD, bg);
        ft_hud_band_pstr(5u, profile_name_p(ft_players[i].profile), COL_WHITE, bg);
        ft_hud_band_u16(14u, ft_play.score.sets[i], 1u, COL_BALL, bg);
        ft_hud_band_u16(20u, ft_play.score.games[i], 1u, COL_WHITE, bg);
        ft_hud_band_u16(27u, ft_play.aces[i], 2u, COL_P1_HI, bg);
        ft_hud_band_u16(33u, ft_play.winners[i], 2u, COL_GOLD, bg);
        ft_hud_flush_band((uint8_t)(34u + i * 14u));
    }

    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(2u, PSTR("CAREER W-L: "), COL_SKY_HORIZ, COL_SKY_TOP);
    ft_hud_band_u16(14u, g_save.wins, 2u, COL_BALL, COL_SKY_TOP);
    ft_hud_band_char(16u, '-', COL_WHITE, COL_SKY_TOP);
    ft_hud_band_u16(17u, g_save.losses, 2u, COL_P2_MAIN, COL_SKY_TOP);
    ft_hud_band_pstr(23u, PSTR("TROPHIES: "), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_u16(33u, g_save.trophies, 2u, COL_WHITE, COL_SKY_TOP);
    ft_hud_flush_band(70u);

    ft_hud_begin_band(COL_BLACK);
    if (g_game_mode == MODE_TOUR && winner == 0u && g_tour_round < 2u) {
        ft_hud_band_pstr(2u, PSTR("A/ST: NEXT TOUR ROUND    B: TITLE"), COL_GOLD, COL_BLACK);
    } else if (ft_online_active) {
        ft_hud_band_pstr(2u, PSTR("B/ST: RETURN TO TITLE"), COL_GOLD, COL_BLACK);
    } else {
        ft_hud_band_pstr(2u, PSTR("A/ST: REMATCH            B: TITLE"), COL_GOLD, COL_BLACK);
    }
    ft_hud_flush_band(100u);
}

static void draw_online_lobby(uint32_t dst_fb) {
    uint8_t fb_idx = (dst_fb == SPIRAM_FB0_BASE) ? 0u : 1u;
    uint8_t ph = ft_net_phase();
    uint16_t u = ft_net_active_ubrr();
    const char *st = ft_net_status_text();
    uint16_t sig = (uint16_t)(0xB000u ^ ((uint16_t)ph << 8) ^ ((uint16_t)ft_net_error() << 3) ^ (u & 0x3Fu));
    if (st) {
        for (uint8_t i = 0u; st[i] && i < 33u; i++) sig = (uint16_t)((sig * 33u) ^ (uint8_t)st[i]);
    }
    if (g_fb_dirty_both == 0u && g_hud_sig[fb_idx] == sig) return;
    g_hud_sig[fb_idx] = sig;

    ft_hud_set_target_fb(dst_fb);
    if (g_fb_dirty_both > 0u) {
        ft_hud_fill_lines(0u, VIDEO_H, COL_SKY_TOP);
        g_fb_dirty_both--;
    }

    uint8_t hdr_bg = (ph == FT_NET_ERROR) ? COL_P2_MAIN : COL_P1_MAIN;
    ft_hud_begin_band(hdr_bg);
    ft_hud_band_pstr(3u, PSTR("UZENET V4 ONLINE TENNIS (FREETEN1)"), COL_GOLD, hdr_bg);
    ft_hud_flush_band(4u);

    ft_hud_begin_band(COL_SKY_TOP);
    if (ph == FT_NET_ENTER) {
        ft_hud_band_pstr(2u, PSTR("CONNECTING PA7 + NEGOTIATING BAUD..."), COL_WHITE, COL_SKY_TOP);
    } else if (ph == FT_NET_MATCH) {
        ft_hud_band_pstr(2u, PSTR("WAITING FOR ONLINE OPPONENT..."), COL_BALL, COL_SKY_TOP);
    } else if (ph == FT_NET_PLAY) {
        ft_hud_band_pstr(2u, PSTR("MATCH FOUND! SYNCING 3D STADIUM..."), COL_P1_HI, COL_SKY_TOP);
    } else if (ph == FT_NET_ERROR) {
        ft_hud_band_pstr(2u, PSTR("ONLINE CONNECTION ENDED (ERR "), COL_WHITE, COL_SKY_TOP);
        ft_hud_band_u16(31u, ft_net_error(), 2u, COL_GOLD, COL_SKY_TOP);
        ft_hud_band_char(33u, ')', COL_WHITE, COL_SKY_TOP);
    }
    ft_hud_flush_band(24u);

    /* Display live UM_STATUS_TEXT v2 up to 2 lines */
    if (st && st[0]) {
        char l1[36], l2[36];
        uint8_t i1 = 0u, i2 = 0u, on2 = 0u;
        for (uint8_t i = 0u; st[i] && i < 33u; i++) {
            if (st[i] == '\n') { on2 = 1u; continue; }
            if (!on2 && i1 < 35u) l1[i1++] = st[i];
            else if (on2 && i2 < 35u) l2[i2++] = st[i];
        }
        l1[i1] = '\0'; l2[i2] = '\0';
        ft_hud_begin_band(COL_SHADE);
        ft_hud_band_str(2u, l1, COL_GOLD, COL_SHADE);
        ft_hud_flush_band(46u);
        ft_hud_begin_band(l2[0] ? COL_SHADE : COL_SKY_TOP);
        if (l2[0]) ft_hud_band_str(2u, l2, COL_P1_HI, COL_SHADE);
        ft_hud_flush_band(56u);
    } else {
        ft_hud_begin_band(COL_SKY_TOP);
        ft_hud_flush_band(46u);
        ft_hud_flush_band(56u);
    }

    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(2u, PSTR("UART LINK: "), COL_SKY_HORIZ, COL_SKY_TOP);
    ft_hud_band_pstr(13u, (u == UBRR_895K) ? PSTR("895K TURBO COPROC")
                        : (u == UBRR_149148) ? PSTR("149K FAST")
                        : (u == UBRR_115200) ? PSTR("115K STD") : PSTR("9600 BOOT"),
                     COL_WHITE, COL_SKY_TOP);
    ft_hud_flush_band(76u);

    ft_hud_begin_band(COL_BLACK);
    ft_hud_band_pstr(2u, PSTR("B: CANCEL & RETURN TO TITLE"), COL_GOLD, COL_BLACK);
    ft_hud_flush_band(100u);
}

static void draw_options_screen(uint32_t dst_fb) {
    ft_hud_set_target_fb(dst_fb);
    ft_hud_fill_lines(0u, VIDEO_H, COL_SKY_TOP);

    ft_hud_begin_band(COL_P1_MAIN);
    ft_hud_band_pstr(3u, PSTR("OPTIONS, CONTROLS & CAREER"), COL_GOLD, COL_P1_MAIN);
    ft_hud_flush_band(2u);

    uint8_t bg0 = (g_opt_sel == 0u) ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg0);
    ft_hud_band_pstr(1u, g_opt_sel == 0u ? PSTR("> MUSIC:  ") : PSTR("  MUSIC:  "), COL_GOLD, bg0);
    ft_hud_band_pstr(12u, ft_audio_music_enabled() ? PSTR("ON") : PSTR("OFF"), COL_WHITE, bg0);
    ft_hud_flush_band(14u);

    uint8_t bg1 = (g_opt_sel == 1u) ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg1);
    ft_hud_band_pstr(1u, g_opt_sel == 1u ? PSTR("> AUDIO:  ") : PSTR("  AUDIO:  "), COL_GOLD, bg1);
    ft_hud_band_pstr(12u, ft_audio_enabled() ? PSTR("ON") : PSTR("OFF"), COL_WHITE, bg1);
    ft_hud_flush_band(24u);

    uint8_t bg2 = (g_opt_sel == 2u) ? COL_P1_MAIN : COL_SKY_TOP;
    ft_hud_begin_band(bg2);
    ft_hud_band_pstr(1u, g_opt_sel == 2u ? PSTR("> CAMERA: ") : PSTR("  CAMERA: "), COL_GOLD, bg2);
    ft_hud_band_pstr(12u, cam_name_p(g_cam_mode), COL_WHITE, bg2);
    ft_hud_flush_band(34u);

    ft_hud_begin_band(COL_SHADE);
    ft_hud_band_pstr(1u, PSTR("CONTROLS: D-PAD MOVE   X SPRINT"), COL_BALL, COL_SHADE);
    ft_hud_flush_band(48u);
    ft_hud_begin_band(COL_SHADE);
    ft_hud_band_pstr(1u, PSTR("A:TOPSPIN/VOLLEY  B:SLICE  Y:LOB"), COL_WHITE, COL_SHADE);
    ft_hud_flush_band(58u);
    ft_hud_begin_band(COL_SHADE);
    ft_hud_band_pstr(1u, PSTR("L/R+SHOT:AIM  L+R+SHOT:DIVE SAVE"), COL_P1_HI, COL_SHADE);
    ft_hud_flush_band(68u);

    ft_hud_begin_band(COL_SKY_TOP);
    ft_hud_band_pstr(1u, PSTR("CAREER W:"), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_u16(10u, g_save.wins, 2u, COL_BALL, COL_SKY_TOP);
    ft_hud_band_pstr(14u, PSTR("L:"), COL_P2_MAIN, COL_SKY_TOP);
    ft_hud_band_u16(16u, g_save.losses, 2u, COL_WHITE, COL_SKY_TOP);
    ft_hud_band_pstr(20u, PSTR("TROPHIES:"), COL_GOLD, COL_SKY_TOP);
    ft_hud_band_u16(29u, g_save.trophies, 2u, COL_BALL, COL_SKY_TOP);
    ft_hud_flush_band(82u);

    ft_hud_begin_band(COL_BLACK);
    ft_hud_band_pstr(1u, PSTR("U/D:SEL  L/R/A:TOGGLE  B/ST:SAVE+EXIT"), COL_SKY_HORIZ, COL_BLACK);
    ft_hud_flush_band(100u);
}

/* ==================== Online Entry & Step Driver ==================== */
static void enter_online_lobby(void) {
    if (!g_coproc_info.online_mux) {
        ft_coproc_exit_standalone();
        ft_online_coproc_up = 0u;
    }
    ft_online_active = 1u;
    ft_online_setup_done = 0u;
    g_online_peer_left = 0u;
    g_online_steps = 0u;
    g_online_prev_pad[0] = g_online_prev_pad[1] = 0u;
    g_fb_dirty_both = 2u;
    invalidate_hud();
    ft_net_begin(FT_COMPAT_VER);
    ft_state = ST_ONLINE_LOBBY;
}

static void launch_tour_round(void) {
    static const uint8_t TOUR_SURF[3] = { TENNIS_SURFACE_CLAY, TENNIS_SURFACE_GRASS, TENNIS_SURFACE_CEMENT };
    static const uint8_t TOUR_OPP[3]  = { TENNIS_PLAYER_MATS, TENNIS_PLAYER_IVAN, TENNIS_PLAYER_PETE };
    uint8_t r = (g_tour_round < 3u) ? g_tour_round : 2u;
    start_match(0u, 1u, TOUR_SURF[r], g_p1_prof, TOUR_OPP[r], FT_FORMAT_1SET);
    play_music_track(1u);
    ft_state = ST_PLAY;
}

/* ==================== Main Per-Frame State Machine ==================== */
static void game_tick_and_render(uint8_t dt_ticks) {
    uint16_t p0 = g_pads.pressed[0];
    uint16_t p1 = g_pads.pressed[1];
    uint16_t h0 = g_pads.held[0];
    uint16_t h1 = g_pads.held[1];

    ft_frame_count++;
    if (g_cheer_timer > 0u)   g_cheer_timer--;
    if (g_bounce_timer > 0u)  g_bounce_timer--;
    if (g_callout_timer > 0u) g_callout_timer--;

    switch (ft_state) {
        case ST_TITLE: {
            if (p0 & BTN_LEFT) {
                g_title_sel = g_title_sel ? (uint8_t)(g_title_sel - 1u) : (uint8_t)(MODE_TITLE_COUNT - 1u);
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & BTN_RIGHT) {
                g_title_sel = (uint8_t)((g_title_sel + 1u) % MODE_TITLE_COUNT);
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & BTN_SELECT) {
                set_active_surface((uint8_t)((g_surface + 1u) % TENNIS_SURFACE_COUNT));
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & BTN_X) {
                (void)ft_audio_music_toggle();
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & (BTN_A | BTN_START)) {
                ft_audio_trigger(FT_SFX_MENU_OK);
                g_game_mode = g_title_sel;
                if (g_title_sel == MODE_QUICK_1P || g_title_sel == MODE_LOCAL_2P || g_title_sel == MODE_CPU_EXHIB) {
                    g_setup_sel = 0u;
                    ft_state = ST_SETUP;
                } else if (g_title_sel == MODE_TOUR) {
                    g_tour_round = 0u;
                    ft_state = ST_TOUR_BRACKET;
                } else if (g_title_sel == MODE_ONLINE) {
                    enter_online_lobby();
                } else {
                    g_opt_sel = 0u;
                    ft_state = ST_OPTIONS;
                }
                break;
            }

            /* Run live 3D AI-vs-AI exhibition behind title screen (2 physics steps/render) */
            uint16_t z[2] = { 0u, 0u };
            for (uint8_t k = 0u; k < 2u; k++) step_tennis_tick(z, z, 1u);
            if (ft_play.phase == TENNIS_PHASE_MATCH_OVER) {
                TennisPlay_RestartMatch(&ft_ball, &ft_play, ft_players);
            }
            record_ball_trail();
            render_3d_viewport(g_back_fb, FT_CAM_ORBIT, 0u);
            draw_title_hud(g_back_fb);
            present_back_buffer();
            break;
        }

        case ST_SETUP: {
            if (p0 & BTN_B) { ft_audio_trigger(FT_SFX_MENU_MOVE); enter_title(); break; }
            if (p0 & BTN_UP) {
                g_setup_sel = g_setup_sel ? (uint8_t)(g_setup_sel - 1u) : 5u;
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & BTN_DOWN) {
                g_setup_sel = (uint8_t)((g_setup_sel + 1u) % 6u);
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            int8_t dir = (p0 & BTN_RIGHT) ? 1 : ((p0 & BTN_LEFT) ? -1 : 0);
            if (dir != 0) {
                ft_audio_trigger(FT_SFX_MENU_MOVE);
                if (g_setup_sel == 0u)      g_p1_prof  = (uint8_t)((g_p1_prof + 3u + dir) % 3u);
                else if (g_setup_sel == 1u) g_p2_prof  = (uint8_t)((g_p2_prof + 3u + dir) % 3u);
                else if (g_setup_sel == 2u) set_active_surface((uint8_t)((g_surface + 3u + dir) % 3u));
                else if (g_setup_sel == 3u) g_format   = (uint8_t)((g_format + 3u + dir) % 3u);
                else if (g_setup_sel == 4u) g_cam_mode = (uint8_t)((g_cam_mode + 3u + dir) % 3u);
            }
            if ((p0 & BTN_START) || ((p0 & BTN_A) && g_setup_sel == 5u)) {
                ft_audio_trigger(FT_SFX_MENU_OK);
                uint8_t c0 = (g_game_mode == MODE_CPU_EXHIB) ? 1u : 0u;
                uint8_t c1 = (g_game_mode == MODE_LOCAL_2P) ? 0u : 1u;
                start_match(c0, c1, g_surface, g_p1_prof, g_p2_prof, g_format);
                play_music_track(1u);
                ft_state = ST_PLAY;
                break;
            }
            draw_setup_screen(g_back_fb);
            present_back_buffer();
            break;
        }

        case ST_TOUR_BRACKET: {
            if (p0 & BTN_B) { ft_audio_trigger(FT_SFX_MENU_MOVE); enter_title(); break; }
            if (p0 & (BTN_LEFT | BTN_RIGHT)) {
                g_p1_prof = (uint8_t)((g_p1_prof + ((p0 & BTN_RIGHT) ? 1u : 2u)) % 3u);
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & (BTN_A | BTN_START)) {
                ft_audio_trigger(FT_SFX_MENU_OK);
                launch_tour_round();
                break;
            }
            draw_tour_bracket(g_back_fb);
            present_back_buffer();
            break;
        }

        case ST_ONLINE_LOBBY: {
            uint8_t ph = ft_net_phase();
            if (p0 & BTN_B) {
                ft_audio_trigger(FT_SFX_MENU_MOVE);
                enter_title();
                break;
            }
            if (ph == FT_NET_PLAY) {
                /* Bring up online 0xA5 coprocessor mux + sprite upload before entering court! */
                if (!ft_online_coproc_up && ft_net_coproc_idle()) {
                    ft_net_pause_for_coproc();
                    if (ft_coproc_init_online_mux(ft_net_active_ubrr()) &&
                        ft_coproc_setup_3d_scene()) {
                        ft_online_coproc_up = 1u;
                    }
                }
                if (ft_online_coproc_up) {
                    /* Submit step-0 setup packet (surface, profiles, format) */
                    uint16_t setup_word = FT_NET_FLAG_SETUP;
                    if (ft_net_seat() == 0u) {
                        setup_word |= (uint16_t)((g_surface & 3u) |
                                                 ((g_p1_prof & 3u) << 2) |
                                                 ((g_format & 3u) << 4));
                    } else {
                        setup_word |= (uint16_t)((g_p1_prof & 3u) << 2);
                    }
                    if (!ft_net_step_pending()) (void)ft_net_submit_pad(setup_word);
                    uint16_t got[2];
                    if (ft_net_take_step(got)) {
                        uint8_t surf = (uint8_t)(got[0] & 3u);
                        uint8_t pr0  = (uint8_t)((got[0] >> 2) & 3u);
                        uint8_t fmt  = (uint8_t)((got[0] >> 4) & 3u);
                        uint8_t pr1  = (uint8_t)((got[1] >> 2) & 3u);
                        if (surf >= TENNIS_SURFACE_COUNT) surf = 0u;
                        if (pr0  >= TENNIS_PLAYER_COUNT)  pr0  = 0u;
                        if (pr1  >= TENNIS_PLAYER_COUNT)  pr1  = 2u;
                        if (fmt  >= FT_FORMAT_COUNT)      fmt  = FT_FORMAT_1SET;
                        start_match(0u, 0u, surf, pr0, pr1, fmt);
                        g_online_prev_pad[0] = g_online_prev_pad[1] = 0u;
                        ft_online_setup_done = 1u;
                        g_online_need_render = 1u;
                        play_music_track(1u);
                        ft_state = ST_PLAY;
                        break;
                    }
                }
            }
            draw_online_lobby(g_back_fb);
            present_back_buffer();
            break;
        }

        case ST_PLAY: {
            uint8_t flip_view = (ft_online_active && ft_net_seat() == 1u) ? 1u : 0u;

            if (ft_online_active) {
                if (ft_net_phase() == FT_NET_ERROR) {
                    g_fb_dirty_both = 2u;
                    invalidate_hud();
                    ft_state = ST_ONLINE_LOBBY;
                    break;
                }
                uint16_t net_pads[2];
                if (ft_net_take_step(net_pads)) {
                    g_online_steps++;
                    if ((net_pads[0] | net_pads[1]) & FT_NET_FLAG_LEAVE) {
                        uint8_t my_left = (net_pads[ft_net_seat()] & FT_NET_FLAG_LEAVE) ? 1u : 0u;
                        if (my_left) {
                            enter_title();
                            break;
                        }
                        g_online_peer_left = 1u;
                        ft_state = ST_SUMMARY;
                        play_music_track(2u);
                        break;
                    }
                    uint16_t step_p[2] = { (uint16_t)(net_pads[0] & 0x0FFFu), (uint16_t)(net_pads[1] & 0x0FFFu) };
                    uint16_t step_e[2] = {
                        (uint16_t)(step_p[0] & ~g_online_prev_pad[0]),
                        (uint16_t)(step_p[1] & ~g_online_prev_pad[1])
                    };
                    g_online_prev_pad[0] = step_p[0];
                    g_online_prev_pad[1] = step_p[1];
                    uint16_t z_prs[2] = { 0u, 0u };
                    step_tennis_tick(step_p, step_e, 0u);
                    step_tennis_tick(step_p, z_prs, 0u);
                    step_tennis_tick(step_p, z_prs, 0u);
                    record_ball_trail();
                    g_online_need_render = 1u;
                }

                if (ft_play.phase == TENNIS_PHASE_MATCH_OVER) {
                    ft_state = ST_SUMMARY;
                    play_music_track(2u);
                    break;
                }

                /* Strict 0xA5 / 0x7E alternation: render 3D ONLY when a new step arrived
                 * and PA7 is completely idle, then submit next lockstep input immediately! */
                if (g_online_need_render && !ft_net_step_pending() && ft_net_coproc_idle()) {
                    render_3d_viewport(g_back_fb, g_cam_mode, flip_view);
                    draw_match_hud(g_back_fb, flip_view, 0);
                    present_back_buffer();
                    g_online_need_render = 0u;
                }

                if (!g_online_need_render && !ft_net_step_pending()) {
                    uint8_t want_leave = ((h0 & (BTN_START | BTN_SELECT)) == (BTN_START | BTN_SELECT)) ? 1u : 0u;
                    uint16_t my_pad = flip_view ? mirror_seat1_pad(h0) : h0;
                    my_pad &= 0x0FFFu;
                    if (want_leave) my_pad |= FT_NET_FLAG_LEAVE;
                    (void)ft_net_submit_pad(my_pad);
                }
                break;
            } else {
                if (p0 & BTN_START) {
                    g_pause_sel = 0u;
                    ft_audio_trigger(FT_SFX_MENU_MOVE);
                    ft_state = ST_PAUSE;
                    break;
                }
                if (p0 & BTN_SELECT) {
                    set_active_surface((uint8_t)((g_surface + 1u) % TENNIS_SURFACE_COUNT));
                }
                uint16_t pads[2] = { h0, h1 };
                uint16_t prs[2]  = { p0, p1 };
                uint16_t z[2]    = { 0u, 0u };
                uint8_t nt = (dt_ticks > 3u) ? 3u : (dt_ticks ? dt_ticks : 1u);
                step_tennis_tick(pads, prs, 0u);
                for (uint8_t t = 1u; t < nt; t++) step_tennis_tick(pads, z, 0u);
                record_ball_trail();
            }

            if (ft_play.phase == TENNIS_PHASE_MATCH_OVER) {
                ft_state = ST_SUMMARY;
                play_music_track(2u);
                break;
            }

            render_3d_viewport(g_back_fb, g_cam_mode, flip_view);
            draw_match_hud(g_back_fb, flip_view, 0);
            present_back_buffer();
            break;
        }

        case ST_PAUSE: {
            if (p0 & (BTN_B | BTN_START)) {
                ft_audio_trigger(FT_SFX_MENU_MOVE);
                ft_state = ST_PLAY;
                break;
            }
            if (p0 & (BTN_LEFT | BTN_UP)) {
                g_pause_sel = g_pause_sel ? (uint8_t)(g_pause_sel - 1u) : 4u;
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & (BTN_RIGHT | BTN_DOWN)) {
                g_pause_sel = (uint8_t)((g_pause_sel + 1u) % 5u);
                ft_audio_trigger(FT_SFX_MENU_MOVE);
            }
            if (p0 & BTN_A) {
                ft_audio_trigger(FT_SFX_MENU_OK);
                if (g_pause_sel == 0u)      ft_state = ST_PLAY;
                else if (g_pause_sel == 1u) g_cam_mode = (uint8_t)((g_cam_mode + 1u) % 3u);
                else if (g_pause_sel == 2u) (void)ft_audio_music_toggle();
                else if (g_pause_sel == 3u) {
                    TennisPlay_RestartMatch(&ft_ball, &ft_play, ft_players);
                    TennisAI_Init(&g_ai[0]); TennisAI_Init(&g_ai[1]);
                    ft_state = ST_PLAY;
                } else {
                    enter_title();
                }
                break;
            }
            const char *ptxt = (g_pause_sel == 0u) ? PSTR("PAUSE: >> RESUME MATCH << [A/B]")
                             : (g_pause_sel == 1u) ? PSTR("PAUSE: >> CYCLE CAMERA << [A]")
                             : (g_pause_sel == 2u) ? PSTR("PAUSE: >> TOGGLE MUSIC << [A]")
                             : (g_pause_sel == 3u) ? PSTR("PAUSE: >> RESTART MATCH << [A]")
                                                   : PSTR("PAUSE: >> QUIT TO TITLE << [A]");
            /* Keep live court frame untouched on pause; only update HUD bar for instant nav! */
            draw_match_hud(SPIRAM_FB0_BASE, 0u, ptxt);
            draw_match_hud(SPIRAM_FB1_BASE, 0u, ptxt);
            break;
        }

        case ST_SUMMARY: {
            if (!g_summary_saved && (g_game_mode == MODE_QUICK_1P || g_game_mode == MODE_TOUR || ft_online_active)) {
                uint8_t my_seat = ft_online_active ? ft_net_seat() : 0u;
                uint8_t won = g_online_peer_left ? 1u
                            : (ft_play.score.sets[my_seat] > ft_play.score.sets[my_seat ^ 1u]);
                if (won) {
                    if (g_save.wins < 999u) g_save.wins++;
                    if (g_game_mode == MODE_TOUR && g_tour_round >= 2u && g_save.trophies < 99u) {
                        g_save.trophies++;
                    }
                } else {
                    if (g_save.losses < 999u) g_save.losses++;
                }
                ft_save_write();
                g_summary_saved = 1u;
            }
            if (p0 & BTN_B) {
                ft_audio_trigger(FT_SFX_MENU_MOVE);
                enter_title();
                break;
            }
            if (p0 & (BTN_A | BTN_START)) {
                ft_audio_trigger(FT_SFX_MENU_OK);
                if (ft_online_active) {
                    enter_title();
                } else if (g_game_mode == MODE_TOUR) {
                    uint8_t won = (ft_play.score.sets[0] >= ft_play.score.sets[1]);
                    if (won && g_tour_round < 2u) {
                        g_tour_round++;
                        ft_state = ST_TOUR_BRACKET;
                    } else {
                        enter_title();
                    }
                } else {
                    TennisPlay_RestartMatch(&ft_ball, &ft_play, ft_players);
                    TennisAI_Init(&g_ai[0]); TennisAI_Init(&g_ai[1]);
                    g_summary_saved = 0u;
                    play_music_track(1u);
                    ft_state = ST_PLAY;
                }
                break;
            }
            draw_summary_screen(g_back_fb);
            present_back_buffer();
            break;
        }

        case ST_OPTIONS: {
            if (p0 & BTN_UP)   { g_opt_sel = g_opt_sel ? (uint8_t)(g_opt_sel - 1u) : 2u; ft_audio_trigger(FT_SFX_MENU_MOVE); }
            if (p0 & BTN_DOWN) { g_opt_sel = (uint8_t)((g_opt_sel + 1u) % 3u); ft_audio_trigger(FT_SFX_MENU_MOVE); }
            if (p0 & (BTN_LEFT | BTN_RIGHT | BTN_A)) {
                ft_audio_trigger(FT_SFX_MENU_OK);
                if (g_opt_sel == 0u)      (void)ft_audio_music_toggle();
                else if (g_opt_sel == 1u) ft_audio_set_enabled(!ft_audio_enabled());
                else                      g_cam_mode = (uint8_t)((g_cam_mode + 1u) % 3u);
            }
            if (p0 & (BTN_B | BTN_START)) {
                ft_save_write();
                ft_audio_trigger(FT_SFX_MENU_OK);
                enter_title();
                break;
            }
            draw_options_screen(g_back_fb);
            present_back_buffer();
            break;
        }
    }
}

/* ==================== Hardware Init & Entry Point ==================== */
static void hardware_init(void) {
    VIDEO_DDR  = 0xFFu;
    VIDEO_PORT = 0x00u;

    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128u;

    spiram_init();
    snes_pad_init();
    ft_audio_init();

    spiram_fill_4bpp(SPIRAM_FB0_BASE, 0u, VIDEO_H, COL_SKY_TOP);
    spiram_fill_4bpp(SPIRAM_FB1_BASE, 0u, VIDEO_H, COL_SKY_TOP);

    g_video_spi_enable = 1u;
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_PER_LINE - 1u;
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

int main(void) {
    hardware_init();
    TennisPhysics_Init();
    TennisPlay_Init(&ft_ball, &ft_play, ft_players);
    ft_save_load();
    set_active_surface(g_surface);

    ft_hud_set_target_fb(0xFFFFFFFFUL);
    ft_hud_draw_banner_screen(PSTR("FREETENNIS 16-COLOR 3D EDITION"),
                              PSTR("LOADING FREETEN.DAT FROM SD..."),
                              PSTR("28 PLAYER POSES + 3 ADPCM TRACKS"),
                              COL_P1_MAIN);

    uint8_t sd_ok = ft_sd_pack_init();

    ft_hud_draw_banner_screen(PSTR("FREETENNIS 16-COLOR 3D EDITION"),
                              sd_ok ? PSTR("INITIALIZING ESP8266 3D COPROC...")
                                    : PSTR("SD CARD / FREETEN.DAT WARNING"),
                              sd_ok ? PSTR("160X112 4BPP RLE + SPRITE ARENA")
                                    : PSTR("CONTINUING WITH GEOMETRIC FALLBACK"),
                              sd_ok ? COL_P1_MAIN : COL_P2_MAIN);

    uint8_t coproc_ok = ft_coproc_init_standalone();
    uint8_t scene_ok  = coproc_ok ? ft_coproc_setup_3d_scene() : 0u;

    if (!scene_ok) {
        ft_hud_draw_banner_screen(PSTR("FREETENNIS STARTUP ERROR"),
                                  PSTR("ESP8266 COPROC NOT DETECTED"),
                                  PSTR("FLASH LATEST UZENET COPROC FW"),
                                  COL_P2_MAIN);
        for (;;) ft_wait_vblank();
    }

    enter_title();

    /* Render as fast as the 3.58 Mbaud coproc allows while pumping audio & UzeNet v4! */
    uint16_t last_frame_vb = ft_vblank_counter();
    for (;;) {
        if (ft_online_active) ft_net_poll();
        ft_audio_music_refill();
        ft_audio_pump();

        uint16_t now_vb = ft_vblank_counter();
        uint16_t dvb = (uint16_t)(now_vb - last_frame_vb);
        if (dvb == 0u) {
            ft_wait_vblank();
            continue;
        }
        last_frame_vb = now_vb;
        uint8_t dt_ticks = (dvb > 4u) ? 4u : (uint8_t)dvb;

        snes_pad_poll(&g_pads);
        game_tick_and_render(dt_ticks);
    }
    return 0;
}
