/*
 * swos_main.c - UzeSWOS Coprocessor Edition v2 (VM Zoom + Action Replay + UzeNet 2P).
 *
 * ATmega644 owns:
 *   - Cycle-exact 160x112 16-color 4bpp direct SPI-RAM video kernel (video_4bpp.S)
 *   - Zero-tear double-buffered 128 KiB SPI RAM scanout + 16 KiB Goal Replay ring
 *   - 15,734 Hz 8-bit PWM SWOS SFX synth + 40x2 16-color Broadcast HUD
 *   - Deterministic 30 Hz SWOS match simulation (1P vs CPU and 2P UzeNet lockstep)
 *
 * ESP8266 / WASM Coprocessor owns (all inside 12,288 B online arena):
 *   - Bytecode VM (swos_vm.c) driving smooth continuous zoom (0.60x..1.65x),
 *     Auto-Cinema camera, 100% vector procedural stadium & pitch, Y-sorted
 *     4bpp->8bpp kit-recolored ROTOZOOM/SPRITE entities, 3D ball + shot streaks,
 *     weather particles, goal confetti, FOV radar, and broadcast overlays
 *   - Stateless 4bpp RLE scanline streaming into SPI RAM (1.79 Mbps solo / 895 kbps 2P)
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>

#include "swos_config.h"
#include "spiram.h"
#include "snes_pad.h"
#include "swos_audio.h"
#include "swos_sd.h"
#include "swos_coproc.h"
#include "swos_hud.h"
#include "swos_render.h"
#include "swos_replay.h"
#include "uzenet_rom_identity.h"
#include "../network/swos_net.h"
#include "../swos.h"
#include "../teamdb.h"

UZENET_ROM_IDENTITY_DEFINE(swos_rom_identity, "UZESWOS1", SWOS_ROM_BUILD);

/* ==================== Shared Globals with video_4bpp.S ==================== */
volatile uint16_t g_scanline = 0u;
volatile uint8_t  g_video_spi_enable = 0u;
extern uint8_t    g_pal_hi[256];
extern uint8_t    g_pal_lo[256];

/* 7 distinct SWOS pitch weather palettes (BBGGGRRR hardware RGB332) */
static const uint8_t SWOS_PAL_VAR[7][9] PROGMEM = {
    /* 0: FROZEN */ {0xA3,0xB4,0xFF,0x4A,0x62,0x17,0x4C,0x5F,0x50},
    /* 1: MUDDY  */ {0x1A,0x22,0xAD,0x0A,0x11,0x16,0x0B,0x1E,0x08},
    /* 2: WET    */ {0x19,0x21,0xE5,0x0A,0x10,0x16,0x0B,0x1E,0x08},
    /* 3: SOFT   */ {0x20,0x29,0xF6,0x0B,0x18,0x17,0x0C,0x1F,0x10},
    /* 4: NORMAL */ {0x21,0x2A,0xF6,0x0B,0x19,0x17,0x0C,0x1F,0x10},
    /* 5: DRY    */ {0x22,0x2C,0xF6,0x0B,0x1B,0x17,0x14,0x27,0x10},
    /* 6: HARD   */ {0x23,0x2D,0xF6,0x0B,0x1B,0x17,0x14,0x27,0x10},
};
static const uint8_t SWOS_PAL_FIXED[6] PROGMEM = { 0xF4, 0xFF, 0xD1, 0x0F, 0x3F, 0x6F };

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
volatile uint16_t g_vblank_counter  = 0u;
volatile uint8_t  g_vblank_flag     = 0u;

static uint32_t g_back_fb = SPIRAM_FB1_BASE;

/* Telemetry / UI state (visible in ELF symbols for headless verification) */
enum {
    APP_TITLE        = 0u,
    APP_TEAM_SELECT  = 1u,
    APP_MATCH        = 2u,
    APP_NO_COPROC    = 3u,
    APP_ONLINE_LOBBY = 4u
};

volatile uint8_t  g_app_state       = APP_TITLE;
volatile uint8_t  g_measured_fps    = 0u;
volatile uint16_t g_frames_rendered = 0u;
volatile uint8_t  g_zoom_mode       = SWOS_ZOOM_AUTO;
volatile uint8_t  g_online_active   = 0u;
volatile uint8_t  g_replay_count    = 0u;

static uint8_t  g_fps_accum = 0u;
static uint16_t g_fps_vblank_base = 0u;
static uint8_t  g_show_radar = 1u;
static uint8_t  g_menu_row = 0u;
static uint8_t  g_pitch_type = SWOS_PITCH_NORMAL;
static uint16_t g_home_team = 0u;
static uint16_t g_away_team = 1u;
static uint8_t  g_sel_stage = 0u;
static uint16_t g_sel_pick = 0u;
static uint8_t  g_snap_cam = 1u;
static uint8_t  g_goal_replay_done = 0u;

/* Online 2P lockstep state */
static uint8_t  g_net_cfg_done = 0u;
static uint8_t  g_net_tick_seq = 0u;
static uint8_t  g_net_tx_sent  = 0u;
static uint8_t  g_net_rx_got   = 0u;
static uint16_t g_net_loc_held = 0u, g_net_loc_press = 0u;
static uint16_t g_net_rem_held = 0u, g_net_rem_press = 0u;
static uint16_t g_net_wait_vb  = 0u;

static SwosPadState g_pad;
static SwosVmFrame  g_vm_frame;

/* ==================== NTSC Timing & Video Blank ISR ==================== */
static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__ ("1: dec %0\n\tbrne 1b\n\t" : "+r" (loops));
}

static inline void delay_loops16(uint16_t loops) {
    __asm__ __volatile__ ("1: sbiw %0, 1\n\tbrne 1b\n\t" : "+w" (loops));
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
        if (line == 44u) {
            /* Hardware safety net: release PA7 HIGH 17 lines before active video */
            swos_net_isr_pause_if_active();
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

uint16_t swos_vblank_counter(void) {
    uint16_t a, b;
    do { a = g_vblank_counter; b = g_vblank_counter; } while (a != b);
    return a;
}

void swos_wait_vblank(void) {
    while (!g_vblank_flag) {
        swos_coproc_uart_pump();
        swos_audio_pump();
    }
    g_vblank_flag = 0u;
    swos_audio_pump();
}

static void present_back_buffer(void) {
    uint8_t sreg = SREG;
    cli();
    g_fb_pending_base = g_back_fb;
    SREG = sreg;
    g_back_fb = (g_back_fb == SPIRAM_FB0_BASE) ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;

    g_frames_rendered++;
    g_fps_accum++;
    uint16_t vb = swos_vblank_counter();
    if ((uint16_t)(vb - g_fps_vblank_base) >= 60u) {
        g_measured_fps = g_fps_accum;
        g_fps_accum = 0u;
        g_fps_vblank_base = vb;
    }
}

static __attribute__((noinline)) void apply_pitch_palette(uint8_t pt) {
    if (pt > 6u) pt = SWOS_PITCH_NORMAL;
    SWOS_SetPitchType(pt);
    uint8_t p[16];
    p[0] = 0x00u;
    for (uint8_t i = 0u; i < 8u; i++) p[i + 1u] = pgm_read_byte(&SWOS_PAL_VAR[pt][i]);
    p[9]  = pgm_read_byte(&SWOS_PAL_FIXED[0]);
    p[10] = pgm_read_byte(&SWOS_PAL_VAR[pt][8]);
    for (uint8_t i = 0u; i < 5u; i++) p[i + 11u] = pgm_read_byte(&SWOS_PAL_FIXED[i + 1u]);
    for (uint8_t hi = 0u; hi < 16u; hi++) {
        uint8_t ch = p[hi];
        uint8_t base = (uint8_t)(hi << 4);
        for (uint8_t lo = 0u; lo < 16u; lo++) {
            g_pal_hi[base | lo] = ch;
            g_pal_lo[base | lo] = p[lo];
        }
    }
}

static void video_hw_init(void) {
    VIDEO_DDR  = 0xFFu;
    VIDEO_PORT = 0x00u;
    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    g_scanline = 0u;
    g_video_spi_enable = 0u;
    g_fb_display_base = SPIRAM_FB0_BASE;
    g_fb_pending_base = SPIRAM_FB0_BASE;
    g_back_fb = SPIRAM_FB1_BASE;

    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = (uint16_t)(NTSC_CYCLES_PER_LINE - 1u);
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
}

static void start_match(uint8_t online_2p) {
    if (TeamDb_Count() >= 2u) {
        if (g_away_team == g_home_team) g_away_team = (g_home_team == 0u) ? 1u : 0u;
        (void)TeamDb_LoadSelected(g_home_team, g_away_team);
    }
    g_online_active = online_2p ? 1u : 0u;
    SWOS_Set2PMode(g_online_active);
    SWOS_Init();
    apply_pitch_palette(g_pitch_type);
    swos_replay_reset();
    swos_audio_reset_observer();
    swos_audio_trigger(SWOS_SFX_WHISTLE);
    swos_hud_invalidate();
    g_snap_cam = 1u;
    g_goal_replay_done = 0u;
    g_net_tick_seq = 0u;
    g_net_tx_sent = 0u;
    g_net_rx_got = 0u;
    g_net_wait_vb = swos_vblank_counter();
    g_app_state = APP_MATCH;
}

static void leave_online_to_title(void) {
    swos_net_close();
    g_online_active = 0u;
    SWOS_Set2PMode(0u);
    if (!g_coproc_info.ready || !g_coproc_info.assets_loaded) {
        if (swos_coproc_init_online_mux(swos_net_active_ubrr())) {
            (void)swos_coproc_upload_assets();
        } else if (swos_coproc_init()) {
            (void)swos_coproc_upload_assets();
        }
    }
    swos_hud_invalidate();
    g_app_state = APP_TITLE;
}

static __attribute__((noinline)) void draw_banner_both(const char *l0, const char *l1, uint8_t bg0, uint8_t bg1) {
    swos_hud_invalidate();
    swos_hud_draw_banner(SPIRAM_FB0_BASE, l0, l1, COL_YELLOW, bg0, COL_WHITE, bg1);
    swos_hud_draw_banner(SPIRAM_FB1_BASE, l0, l1, COL_YELLOW, bg0, COL_WHITE, bg1);
}

/* ==================== Main Loop ==================== */
int main(void) {
    UZENET_ROM_IDENTITY_KEEP(swos_rom_identity);
    cli();
    spiram_init();
    swos_audio_init();
    swos_pad_init(&g_pad);
    video_hw_init();
    apply_pitch_palette(g_pitch_type);

    spiram_fill_4bpp(SPIRAM_FB0_BASE, 0u, VIDEO_H, COL_DEEP_SHADOW);
    spiram_fill_4bpp(SPIRAM_FB1_BASE, 0u, VIDEO_H, COL_DEEP_SHADOW);
    draw_banner_both(PSTR("UZE SENSIBLE SOCCER V2  VM+ZOOM+2P"),
                     PSTR("LOADING SWOSCP.DAT & ESP8266 VM..."),
                     COL_HOME_BLUE, COL_DEEP_SHADOW);

    g_video_spi_enable = 1u;
    sei();
    swos_wait_vblank();

    uint8_t sd_ok = swos_sd_init();
    uint8_t cp_ok = swos_coproc_init();
    uint8_t as_ok = (sd_ok && cp_ok) ? swos_coproc_upload_assets() : 0u;

    if (!cp_ok || !as_ok) {
        g_app_state = APP_NO_COPROC;
        const char *err = !sd_ok ? PSTR("SD / SWOSCP.DAT V2 NOT FOUND")
                        : !cp_ok ? PSTR("ESP8266 COPROCESSOR NOT FOUND")
                                 : PSTR("COPROC VM ARENA UPLOAD FAILED");
        draw_banner_both(PSTR("UZE SENSIBLE SOCCER  BOOT ERROR"), err, COL_AWAY_RED, COL_BLACK);
        for (;;) swos_wait_vblank();
    }

    SWOS_Init();
    apply_pitch_palette(g_pitch_type);
    g_fps_vblank_base = swos_vblank_counter();
    uint16_t last_sim_vb = g_fps_vblank_base;
    uint8_t anim_tick = 0u;
    g_app_state = APP_TITLE;
    swos_hud_invalidate();

    for (;;) {
        if (g_app_state != APP_MATCH) {
            swos_wait_vblank();
        } else if (!g_online_active) {
            while ((uint16_t)(swos_vblank_counter() - last_sim_vb) < 2u) {
                swos_coproc_uart_pump();
                swos_audio_pump();
            }
        } else {
            swos_wait_vblank();
        }
        swos_pad_poll(&g_pad);
        anim_tick++;

        if (g_app_state == APP_TITLE) {
            if (g_pad.pressed & SWIN_UP) {
                g_menu_row = (g_menu_row == 0u) ? 5u : (uint8_t)(g_menu_row - 1u);
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (g_pad.pressed & SWIN_DOWN) {
                g_menu_row = (uint8_t)((g_menu_row + 1u) % 6u);
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (g_menu_row == 3u && (g_pad.pressed & (SWIN_LEFT | SWIN_RIGHT | SWIN_A))) {
                if (g_pad.pressed & SWIN_LEFT) g_pitch_type = (g_pitch_type == 0u) ? 6u : (uint8_t)(g_pitch_type - 1u);
                else g_pitch_type = (uint8_t)((g_pitch_type + 1u) % 7u);
                apply_pitch_palette(g_pitch_type);
                swos_audio_trigger(SWOS_SFX_MENU);
            } else if (g_menu_row == 4u && (g_pad.pressed & (SWIN_LEFT | SWIN_RIGHT | SWIN_A))) {
                if (g_pad.pressed & SWIN_LEFT) g_zoom_mode = (uint8_t)((g_zoom_mode + 3u) & 3u);
                else g_zoom_mode = (uint8_t)((g_zoom_mode + 1u) & 3u);
                swos_audio_trigger(SWOS_SFX_MENU);
            } else if (g_menu_row == 5u && (g_pad.pressed & (SWIN_LEFT | SWIN_RIGHT | SWIN_A))) {
                swos_audio_set_mute(!swos_audio_is_muted());
                swos_audio_trigger(SWOS_SFX_MENU);
            } else if (g_pad.pressed & (SWIN_A | SWIN_START)) {
                swos_audio_trigger(SWOS_SFX_MENU);
                if (g_menu_row == 1u && TeamDb_Count() >= 2u) {
                    g_sel_stage = 0u; g_sel_pick = g_home_team;
                    swos_hud_invalidate();
                    g_app_state = APP_TEAM_SELECT;
                } else if (g_menu_row == 2u) {
                    /* Enter UzeNet v4 2P Online Matchmaking */
                    if (!g_coproc_info.online_mux) {
                        swos_coproc_exit_standalone();
                    }
                    spiram_fill_4bpp(SPIRAM_FB0_BASE, VIEW_Y_START, VIEW_H, COL_DEEP_SHADOW);
                    spiram_fill_4bpp(SPIRAM_FB1_BASE, VIEW_Y_START, VIEW_H, COL_DEEP_SHADOW);
                    draw_banner_both(PSTR("UZENET V4  2P ONLINE MATCHMAKING"),
                                     PSTR("B:CANCEL TO TITLE  PA7 895K MUX"),
                                     COL_HOME_BLUE, COL_DEEP_SHADOW);
                    g_net_cfg_done = 0u;
                    swos_net_begin(SWOS_NET_COMPAT);
                    g_app_state = APP_ONLINE_LOBBY;
                } else {
                    start_match(0u);
                    last_sim_vb = swos_vblank_counter();
                }
            }
            swos_pad_consume(&g_pad);

            if (g_app_state == APP_TITLE) {
                swos_hud_draw_banner(g_back_fb,
                                     PSTR("UZE SENSIBLE SOCCER V2  VM COPROC"),
                                     PSTR("UP/DN:MENU  A/START:PLAY  L:ZOOM"),
                                     COL_YELLOW, COL_HOME_BLUE, COL_WHITE, COL_DEEP_SHADOW);
                (void)swos_render_title(g_back_fb, g_menu_row, g_pitch_type,
                                        g_zoom_mode, swos_audio_is_muted(), anim_tick);
                present_back_buffer();
            }
        } else if (g_app_state == APP_TEAM_SELECT) {
            uint16_t cnt = TeamDb_Count();
            if (cnt < 2u) {
                start_match(0u); last_sim_vb = swos_vblank_counter();
                swos_pad_consume(&g_pad); continue;
            }
            if (g_pad.pressed & SWIN_UP) {
                g_sel_pick = (g_sel_pick == 0u) ? (uint16_t)(cnt - 1u) : (uint16_t)(g_sel_pick - 1u);
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (g_pad.pressed & SWIN_DOWN) {
                g_sel_pick = (uint16_t)(g_sel_pick + 1u);
                if (g_sel_pick >= cnt) g_sel_pick = 0u;
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (g_pad.pressed & SWIN_B) {
                swos_audio_trigger(SWOS_SFX_MENU);
                if (g_sel_stage == 1u) { g_sel_stage = 0u; g_sel_pick = g_home_team; }
                else { swos_hud_invalidate(); g_app_state = APP_TITLE; }
            } else if (g_pad.pressed & (SWIN_A | SWIN_START)) {
                swos_audio_trigger(SWOS_SFX_MENU);
                if (g_sel_stage == 0u) {
                    g_home_team = g_sel_pick; g_sel_stage = 1u;
                    g_sel_pick = (g_home_team == 0u) ? 1u : 0u;
                } else if (g_sel_pick != g_home_team) {
                    g_away_team = g_sel_pick;
                    start_match(0u); last_sim_vb = swos_vblank_counter();
                }
            }
            swos_pad_consume(&g_pad);

            if (g_app_state == APP_TEAM_SELECT) {
                char pick_name[18], home_name[18];
                if (!TeamDb_ReadName(g_sel_pick, pick_name, sizeof(pick_name))) pick_name[0] = '\0';
                if (!TeamDb_ReadName(g_home_team, home_name, sizeof(home_name))) home_name[0] = '\0';
                swos_hud_draw_banner(g_back_fb,
                                     PSTR("TEAM SELECTION  (SWOS DATABASE)"),
                                     PSTR("UP/DN:BROWSE  A:CONFIRM  B:BACK"),
                                     COL_YELLOW, COL_HOME_BLUE, COL_WHITE, COL_DEEP_SHADOW);
                (void)swos_render_team_select(g_back_fb, g_sel_stage, pick_name, home_name, anim_tick);
                present_back_buffer();
            }
        } else if (g_app_state == APP_ONLINE_LOBBY) {
            if (g_pad.pressed & SWIN_B) {
                swos_audio_trigger(SWOS_SFX_MENU);
                swos_pad_consume(&g_pad);
                leave_online_to_title();
                continue;
            }
            swos_pad_consume(&g_pad);
            swos_net_poll();

            /* Bring up online-muxed 12 KiB VM coprocessor once PA7 link is idle */
            if (!g_coproc_info.assets_loaded && swos_net_coproc_idle()) {
                swos_net_pause_for_coproc();
                if (swos_coproc_init_online_mux(swos_net_active_ubrr())) {
                    (void)swos_coproc_upload_assets();
                }
            }

            uint8_t np = swos_net_phase();
            if (np == SWOS_NET_PLAY) {
                /* Exchange 8-byte match config packet (Seat 0 -> Seat 1) */
                if (!g_net_cfg_done) {
                    if (swos_net_seat() == 0u) {
                        uint8_t cfg[SWOS_NET_PKT_LEN] = {
                            SWOS_PKT_CONFIG, g_pitch_type,
                            (uint8_t)(g_home_team & 0xFFu), (uint8_t)(g_home_team >> 8),
                            (uint8_t)(g_away_team & 0xFFu), (uint8_t)(g_away_team >> 8), 0u, 0u
                        };
                        if (swos_net_send(cfg)) g_net_cfg_done = 1u;
                    } else {
                        uint8_t rx[SWOS_NET_PKT_LEN];
                        if (swos_net_receive(rx) && rx[0] == SWOS_PKT_CONFIG) {
                            g_pitch_type = rx[1] < 7u ? rx[1] : SWOS_PITCH_NORMAL;
                            g_home_team  = (uint16_t)rx[2] | ((uint16_t)rx[3] << 8);
                            g_away_team  = (uint16_t)rx[4] | ((uint16_t)rx[5] << 8);
                            g_net_cfg_done = 1u;
                        }
                    }
                }
                if (g_net_cfg_done && !swos_net_busy() && g_coproc_info.assets_loaded) {
                    start_match(1u);
                    last_sim_vb = swos_vblank_counter();
                    continue;
                }
            }

            char l0[22], l1[22];
            l0[0] = '\0'; l1[0] = '\0';
            const char *st = swos_net_status_text();
            if (st && st[0]) {
                uint8_t i = 0u, j = 0u;
                while (st[i] && st[i] != '\n' && i < 20u) { l0[i] = st[i]; i++; }
                l0[i] = '\0';
                if (st[i] == '\n') {
                    i++;
                    while (st[i] && j < 20u) { l1[j++] = st[i++]; }
                    l1[j] = '\0';
                }
            } else if (np == SWOS_NET_ERROR) {
                strcpy_P(l0, PSTR("UZENET ERROR"));
                strcpy_P(l1, PSTR("CODE: "));
                uint8_t e = swos_net_error();
                l1[6] = (char)('0' + ((e / 10u) % 10u));
                l1[7] = (char)('0' + (e % 10u));
                l1[8] = '\0';
            } else if (np == SWOS_NET_PLAY) {
                strcpy_P(l0, PSTR("OPPONENT JOINED!"));
                strcpy_P(l1, PSTR("SYNCING TEAMS..."));
            } else if (np == SWOS_NET_MATCH) {
                strcpy_P(l0, PSTR("WAITING FOR P2..."));
                strcpy_P(l1, PSTR("ROOM: UZESWOS1"));
            } else {
                strcpy_P(l0, PSTR("CONNECTING UZENET"));
                strcpy_P(l1, PSTR("NEGOTIATING PA7..."));
            }

            if (np != SWOS_NET_PLAY && g_coproc_info.assets_loaded &&
                swos_net_coproc_idle() && (anim_tick & 7u) == 0u) {
                swos_net_pause_for_coproc();
                (void)swos_render_online_lobby(g_back_fb, l0, l1, anim_tick);
                present_back_buffer();
            }
        } else {
            /* ---- APP_MATCH: 1P Solo (with Zoom + Action Replay) or 2P Online Lockstep ---- */
            if (g_pad.pressed & SWIN_R) {
                g_show_radar ^= 1u;
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (g_pad.pressed & SWIN_L) {
                g_zoom_mode = (uint8_t)((g_zoom_mode + 1u) & 3u);
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (!g_online_active && !(swosMatch.showStats & 0x80u) && (g_pad.pressed & SWIN_Y)) {
                g_pitch_type = (uint8_t)((g_pitch_type + 1u) % 7u);
                apply_pitch_palette(g_pitch_type);
                swos_audio_trigger(SWOS_SFX_MENU);
            }
            if (swosMatch.matchPhase == SWOS_MATCH_FULLTIME && (g_pad.pressed & SWIN_START)) {
                swos_audio_trigger(SWOS_SFX_MENU);
                swos_pad_consume(&g_pad);
                if (g_online_active) leave_online_to_title();
                else { swos_hud_invalidate(); g_app_state = APP_TITLE; }
                continue;
            }

            if (g_online_active) {
                /* ---- UzeNet v4 2P Online Lockstep (2 ticks per 8-byte packet) ---- */
                if ((g_pad.held & SWIN_SELECT) && (g_pad.pressed & SWIN_B)) {
                    swos_pad_consume(&g_pad);
                    leave_online_to_title();
                    continue;
                }
                swos_net_poll();
                if (swos_net_phase() == SWOS_NET_ERROR) {
                    leave_online_to_title();
                    continue;
                }

                if (!g_net_tx_sent) {
                    g_net_loc_held  = (uint16_t)(g_pad.held & (SWIN_LEFT | SWIN_RIGHT | SWIN_UP | SWIN_DOWN | SWIN_A | SWIN_B));
                    g_net_loc_press = (uint16_t)(g_pad.pressed & (SWIN_A | SWIN_B));
                    swos_pad_consume(&g_pad);
                    uint8_t pkt[SWOS_NET_PKT_LEN] = {
                        SWOS_PKT_INPUT, g_net_tick_seq,
                        (uint8_t)(g_net_loc_held & 0xFFu), (uint8_t)(g_net_loc_held >> 8),
                        (uint8_t)(g_net_loc_press & 0xFFu), (uint8_t)(g_net_loc_press >> 8),
                        0u, 0u
                    };
                    if (swos_net_send(pkt)) {
                        g_net_tx_sent = 1u;
                        g_net_wait_vb = swos_vblank_counter();
                    }
                }
                if (g_net_tx_sent && !swos_net_busy() && !g_net_rx_got) {
                    uint8_t rx[SWOS_NET_PKT_LEN];
                    if (swos_net_receive(rx) && rx[0] == SWOS_PKT_INPUT) {
                        g_net_rem_held  = (uint16_t)rx[2] | ((uint16_t)rx[3] << 8);
                        g_net_rem_press = (uint16_t)rx[4] | ((uint16_t)rx[5] << 8);
                        g_net_rx_got = 1u;
                    }
                }

                if (g_net_tx_sent && g_net_rx_got && !swos_net_busy()) {
                    uint8_t seat = swos_net_seat();
                    uint16_t h0 = seat ? g_net_rem_held  : g_net_loc_held;
                    uint16_t p0 = seat ? g_net_rem_press : g_net_loc_press;
                    uint16_t h1 = seat ? g_net_loc_held  : g_net_rem_held;
                    uint16_t p1 = seat ? g_net_loc_press : g_net_rem_press;
                    for (uint8_t s = 0u; s < 2u; s++) {
                        TeamDb_PrepareLogicCache();
                        SWOS_Tick30_2P(h0, s == 0u ? p0 : 0u, h1, s == 0u ? p1 : 0u);
                        swos_audio_observe_match();
                    }
                    g_net_tick_seq++;
                    g_net_tx_sent = 0u;
                    g_net_rx_got  = 0u;

                    swos_pack_match_frame(&g_vm_frame, g_show_radar, g_zoom_mode, 1u, seat, g_snap_cam);
                    g_snap_cam = 0u;
                    if (g_coproc_info.assets_loaded && swos_net_coproc_idle()) {
                        swos_net_pause_for_coproc();
                        if (swos_render_vm_frame(g_back_fb, &g_vm_frame)) {
                            swos_hud_draw_match(g_back_fb, g_measured_fps, g_zoom_mode, 0u, 1u);
                            present_back_buffer();
                        }
                    }
                } else if ((uint16_t)(swos_vblank_counter() - g_net_wait_vb) > 1200u) {
                    /* Peer timed out for 20 seconds -> return cleanly to title */
                    leave_online_to_title();
                }
            } else if (swos_replay_active()) {
                /* ---- Instant Zoomed Slow-Motion Goal Action Replay ---- */
                uint16_t now_vb = swos_vblank_counter();
                if ((uint16_t)(now_vb - last_sim_vb) >= 2u) {
                    last_sim_vb = now_vb;
                    if (g_pad.pressed & (SWIN_A | SWIN_B | SWIN_START)) {
                        swos_replay_stop();
                    }
                    swos_pad_consume(&g_pad);
                    if (swos_replay_step(&g_vm_frame)) {
                        (void)swos_render_vm_frame(g_back_fb, &g_vm_frame);
                        swos_hud_draw_match(g_back_fb, g_measured_fps, g_zoom_mode, 1u, 0u);
                        present_back_buffer();
                    } else {
                        g_snap_cam = 1u;
                    }
                }
            } else {
                /* ---- 1P Match Loop: Exact 30 Hz Sim + SPI-RAM Replay Recorder + VM Render ---- */
                uint16_t now_vb = swos_vblank_counter();
                uint16_t elapsed = (uint16_t)(now_vb - last_sim_vb);
                if (elapsed >= 2u) {
                    uint8_t steps = (elapsed >= 4u) ? 2u : 1u;
                    last_sim_vb = (uint16_t)(last_sim_vb + (uint16_t)(steps * 2u));
                    if ((uint16_t)(now_vb - last_sim_vb) > 6u) last_sim_vb = now_vb;

                    uint16_t pressed = g_pad.pressed;
                    swos_pad_consume(&g_pad);
                    for (uint8_t s = 0u; s < steps; s++) {
                        TeamDb_PrepareLogicCache();
                        SWOS_Tick30(g_pad.held, (s == 0u) ? pressed : 0u);
                        swos_audio_observe_match();

                        swos_pack_match_frame(&g_vm_frame, g_show_radar, g_zoom_mode, 0u, 0u, g_snap_cam);
                        g_snap_cam = 0u;

                        if (swosMatch.goalNetEnd & SWOS_GOAL_SEQUENCE_FLAG) {
                            /* Record initial net-wobble frames, then trigger zoomed slow-mo replay! */
                            if (swosMatch.goalNetTimer > 38u) {
                                swos_replay_record(&g_vm_frame);
                            } else if (!g_goal_replay_done) {
                                g_goal_replay_done = 1u;
                                if (swos_replay_start(64u)) {
                                    g_replay_count++;
                                    break;
                                }
                            }
                        } else {
                            g_goal_replay_done = 0u;
                            if (!swosMatch.paused && swosMatch.matchPhase == SWOS_MATCH_PLAY) {
                                swos_replay_record(&g_vm_frame);
                            }
                        }
                    }

                    (void)swos_render_vm_frame(g_back_fb, &g_vm_frame);
                    swos_hud_draw_match(g_back_fb, g_measured_fps, g_zoom_mode, 0u, 0u);
                    present_back_buffer();
                }
            }
        }
    }
}
