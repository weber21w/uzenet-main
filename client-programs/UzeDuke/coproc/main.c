/*
 * main.c - UzeDuke (Turbo 160x112 2bpp Bayer-Dithered Grayscale Coprocessor
 *          Portal 3D + 4-Player UzeNet v4 Edition).
 *
 * ATmega644 owns:
 *   - Cycle-exact 160x112 pixel-exact 2bpp direct SPI-RAM NTSC kernel (video_ccc.S)
 *     with 0-cost scanline palette bands (Grayscale 3D, Tactical Amber HUD,
 *     Night-Vision Camera Green, Crimson Pain, Gold Pickup)
 *   - 128 KiB SPI RAM true double-buffered scanout + SD/UZFILES1 UZEDUKE.DAT loader
 *   - 15,734 Hz 2-voice 4-bit IMA ADPCM SFX + looping SPI RAM ADPCM music
 *   - SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard input
 *   - Deterministic 30 Hz 4-player simulation (O(log N) X-sorted SPI-RAM collision,
 *     E1L1 doors, elevators, SE7 shaft transporter, mirrors, 7 cameras, jetpack, medipack)
 *   - UzeNet v4 4-player lockstep + drop-in late-join snapshots + display names
 *
 * ESP8266 Coprocessor owns:
 *   - Full 2.5D BSP + frustum + portal-aperture HLR, 16x16 2bpp Bayer-dithered
 *     textures, 8x8 flats, 32x32 L.A. Night skyline, depth-clipped & mirror-reflected
 *     billboards (COPROC_CMD_PORTAL_RENDER)
 *   - First-person Duke weapons, muzzle flash, rail beam, crosshair (COPROC_CMD_FB_DRAW)
 *   - Stateless 2bpp RLE line streaming (COPROC_FB_PACK_RLE, ~700-1,300 B/frame!)
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "uzeduke_config.h"
#include "spiram.h"
#include "sd_pack.h"
#include "snes_pad.h"
#include "duke_coproc.h"
#include "duke_audio.h"
#include "duke_hud.h"
#include "duke_game.h"
#include "../network/DukeNet.h"

/* Shared globals with video_ccc.S (0 B scanline SRAM buffer!) */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_spi_enable = 0;
volatile uint8_t  g_in_stream_mode = 1;
volatile uint8_t  g_vp_palette = PAL_GRAY;
volatile uint8_t  g_menu_mode = 1u;
uint8_t           g_jitter_base = 255u;

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
static volatile uint16_t g_vblank_counter  = 0;
static volatile uint8_t  g_vblank_flag     = 0;

static SnesPadState g_pad;
static DukeHudState g_hud;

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
        if (g_video_spi_enable && line == PREFETCH_LINE) {
            /* Atomically latch pending double-buffer flip right before active scanout! */
            g_fb_display_base = g_fb_pending_base;
            spiram_seq_read_begin(g_fb_display_base);
        }
    }

    if (line == VBLANK_LINE) {
        g_vblank_counter++;
        g_vblank_flag = 1u;
    }

    line++;
    if (line >= TOTAL_LINES) line = 0u;
    g_scanline = line;
}

uint16_t duke_vblank_counter(void) {
    uint16_t v;
    uint8_t s = SREG; cli();
    v = g_vblank_counter;
    SREG = s;
    return v;
}

static void set_display_base_atomic(uint32_t base) {
    uint8_t s = SREG; cli();
    g_fb_pending_base = base;
    SREG = s;
}

void duke_wait_vblank(void) {
    while (!g_vblank_flag) {
        duke_coproc_uart_pump();
    }
    g_vblank_flag = 0u;
    duke_audio_pump();
    duke_audio_music_refill();
}

static void hw_init(void) {
    cli();
    VIDEO_DDR = 0xFFu;
    VIDEO_PORT = 0x00u;
    SYNC_DDR |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    /* Timer2 Fast PWM 8-bit on PD7 (OC2A) */
    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128u;

    spiram_init();
    duke_audio_init();
    snes_pad_init();

    /* Clear both SPI RAM framebuffers before enabling scanout */
    for (uint8_t i = 0; i < 160u; i++) g_shared_scratch[i] = 0u;
    for (uint16_t off = 0u; off < FRAME_BYTES; off += 160u) {
        uint16_t n = ((uint16_t)(FRAME_BYTES - off) > 160u) ? 160u : (uint16_t)(FRAME_BYTES - off);
        spiram_write_block(SPIRAM_FB0_BASE + off, g_shared_scratch, n);
        spiram_write_block(SPIRAM_FB1_BASE + off, g_shared_scratch, n);
    }

    /* Timer1 CTC mode: exact 1820 cycles/NTSC scanline */
    g_video_spi_enable = 1u;
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = (uint16_t)(NTSC_CYCLES_PER_LINE - 1u);
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

static void load_title_music(void) {
    uint32_t mlen = 0UL;
    uint8_t mdiv = 3u;
    if (sd_pack_load_music(0u, &mlen, &mdiv)) {
        duke_audio_music_start(mlen, mdiv);
    }
}

static char g_status_buf[32];
static const char *set_msg_P(const char *ps) {
    uint8_t i = 0u;
    while (i < 31u) {
        char c = (char)pgm_read_byte(ps + i);
        g_status_buf[i++] = c;
        if (!c) break;
    }
    g_status_buf[31] = '\0';
    return g_status_buf;
}

static void refresh_title_entry(DukeTitleState *ts) {
    DukePackEntry ent;
    if (ts->map_count > 0u && sd_pack_get_entry(ts->map_idx, &ent)) {
        for (uint8_t i = 0; i < 8u; i++)  ts->map_code[i]  = ent.code[i];
        for (uint8_t i = 0; i < 16u; i++) ts->map_title[i] = ent.title[i];
    } else {
        ts->map_code[0] = '\0';
        ts->map_title[0] = '\0';
    }
}

int main(void) {
    hw_init();

    uint8_t map_count = sd_pack_init();
    uint8_t coproc_ok = duke_coproc_init_standalone();
    load_title_music();

    static const uint8_t frag_choices[4] PROGMEM = { 10u, 20u, 0u, 5u };
    uint8_t frag_idx = 0u;

    DukeTitleState ts;
    ts.sel_row    = 0u;
    ts.mode       = 1u; /* Default BOT DEATHMATCH (instant E1L1 play; Left/Right for UZENET 4P!) */
    ts.map_idx    = 0u; /* Default E1L1 HOLLYWOOD */
    ts.map_count  = map_count;
    ts.frag_limit = pgm_read_byte(&frag_choices[frag_idx]);
    ts.bot_count  = 3u;
    ts.music_on   = 1u;
    ts.coproc_ok  = coproc_ok;
    ts.baud_tier  = g_coproc_info.baud_tier;
    ts.has_portal = g_coproc_info.has_portal_3d;
    ts.arena_cap  = g_coproc_info.arena_cap;
    ts.status_line = 0;
    refresh_title_entry(&ts);

    enum { APP_TITLE = 0, APP_NET_CONNECT, APP_PLAY, APP_PAUSE };
    uint8_t app_state = APP_TITLE;
    uint8_t pause_sel = 0u;
    uint8_t title_dirty = 1u;

    uint8_t  net_seat = 0u;
    uint16_t net_seed = 0x1337u;
    uint8_t  back_buf_idx = 1u;
    uint8_t  render_in_flight = 0u;
    uint8_t  fps_now = 0u, fps_frames = 0u;
    uint16_t fps_vb0 = 0u, last_sim_vb = 0u;

    for (;;) {
        duke_wait_vblank();
        snes_pad_poll(&g_pad);
        uint16_t rising = g_pad.pressed;
        uint8_t k = g_pad.key;

        /* ==================== TITLE / SETUP MENU ==================== */
        if (app_state == APP_TITLE) {
            g_menu_mode = 1u;
            if (title_dirty) {
                set_display_base_atomic(SPIRAM_FB0_BASE);
                duke_hud_set_single_fb(0u);
                duke_hud_draw_title(&ts);
                title_dirty = 0u;
            }
            if ((rising & BTN_UP) || k == KEY_UP) {
                ts.sel_row = (ts.sel_row == 0u) ? 3u : (uint8_t)(ts.sel_row - 1u);
                duke_audio_trigger(SFX_CAMERA);
                title_dirty = 1u;
            } else if ((rising & BTN_DOWN) || k == KEY_DOWN) {
                ts.sel_row = (uint8_t)((ts.sel_row + 1u) & 3u);
                duke_audio_trigger(SFX_CAMERA);
                title_dirty = 1u;
            } else if ((rising & (BTN_LEFT | BTN_RIGHT)) || k == KEY_LEFT || k == KEY_RIGHT) {
                int8_t dir = ((rising & BTN_RIGHT) || k == KEY_RIGHT) ? 1 : -1;
                if (ts.sel_row == 0u) {
                    ts.mode = (uint8_t)((ts.mode + 3u + dir) % 3u);
                } else if (ts.sel_row == 1u && ts.map_count > 0u) {
                    ts.map_idx = (uint8_t)((ts.map_idx + ts.map_count + dir) % ts.map_count);
                    refresh_title_entry(&ts);
                } else if (ts.sel_row == 2u) {
                    frag_idx = (uint8_t)((frag_idx + 4u + dir) & 3u);
                    ts.frag_limit = pgm_read_byte(&frag_choices[frag_idx]);
                } else if (ts.sel_row == 3u) {
                    if (dir < 0) ts.bot_count = (uint8_t)((ts.bot_count % 3u) + 1u);
                    else         ts.music_on = duke_audio_music_toggle();
                }
                duke_audio_trigger(SFX_CAMERA);
                title_dirty = 1u;
            } else if ((rising & (BTN_START | BTN_A)) || k == KEY_ENTER) {
                if (ts.map_count == 0u) {
                    ts.status_line = set_msg_P(PSTR("INSERT SD WITH UZEDUKE.DAT"));
                    title_dirty = 1u;
                } else if (ts.mode == 0u) {
                    /* Start UzeNet v4 4-Player Online Connection! */
                    DukeNetBegin(ts.map_idx, ts.frag_limit);
                    ts.status_line = DukeNetStatusText();
                    title_dirty = 1u;
                    app_state = APP_NET_CONNECT;
                } else {
                    /* Offline Solo / Bot Deathmatch */
                    if (!g_coproc_info.ready || g_coproc_info.online_mux) {
                        ts.coproc_ok = duke_coproc_init_standalone();
                        ts.baud_tier = g_coproc_info.baud_tier;
                        ts.has_portal = g_coproc_info.has_portal_3d;
                        ts.arena_cap = g_coproc_info.arena_cap;
                    }
                    if (!g_coproc_info.ready || !g_coproc_info.has_portal_3d) {
                        ts.status_line = set_msg_P(PSTR("COPROC PORTAL3D NOT FOUND!"));
                        title_dirty = 1u;
                    } else if (!duke_game_load_map(ts.map_idx) || !duke_game_upload_scene()) {
                        ts.status_line = set_msg_P(PSTR("MAP LOAD / UPLOAD FAILED!"));
                        title_dirty = 1u;
                    } else {
                        uint16_t seed = duke_coproc_trng16();
                        duke_game_init(ts.mode, 0u, 1u, ts.bot_count, ts.frag_limit, seed);
                        duke_hud_set_single_fb(0u);
                        g_menu_mode = 0u;
                        set_display_base_atomic(SPIRAM_FB0_BASE);
                        back_buf_idx = 1u;
                        render_in_flight = 0u;
                        fps_frames = 0u; fps_now = 0u;
                        fps_vb0 = duke_vblank_counter();
                        last_sim_vb = fps_vb0;
                        if (duke_game_render_frame(0u)) {
                            duke_coproc_stream_2bpp_rle(SPIRAM_FB0_BASE, VIEW_Y_START, 0u, VIEW_H);
                        }
                        app_state = APP_PLAY;
                    }
                }
            }
            continue;
        }

        /* ==================== UZENET 4P CONNECTING ==================== */
        if (app_state == APP_NET_CONNECT) {
            g_menu_mode = 1u;
            if ((rising & (BTN_SELECT | BTN_B)) || k == KEY_ESC) {
                DukeNetStop();
                ts.status_line = set_msg_P(PSTR("CONNECTION CANCELLED"));
                title_dirty = 1u;
                app_state = APP_TITLE;
                continue;
            }
            uint8_t st = DukeNetConnect(&net_seat, &net_seed);
            if (st == 2u) {
                ts.status_line = DukeNetStatusText();
                DukeNetStop();
                title_dirty = 1u;
                app_state = APP_TITLE;
                continue;
            }
            if ((duke_vblank_counter() & 15u) == 0u) {
                ts.status_line = DukeNetStatusText();
                duke_hud_draw_title(&ts);
            }
            if (st == 1u) {
                /* Connected! Activate online PA7 idle-boundary 0x7E/0xA5 coproc mux! */
                DukeNetPauseForCoproc();
                if (!duke_coproc_init_online_mux(DukeNetActiveUbrr()) ||
                    !g_coproc_info.has_portal_3d ||
                    !duke_game_load_map(ts.map_idx) ||
                    !duke_game_upload_scene()) {
                    ts.status_line = set_msg_P(PSTR("ONLINE COPROC MUX FAILED!"));
                    DukeNetStop();
                    title_dirty = 1u;
                    app_state = APP_TITLE;
                    continue;
                }
                ts.coproc_ok = 1u;
                ts.baud_tier = g_coproc_info.baud_tier;
                ts.has_portal = g_coproc_info.has_portal_3d;
                ts.arena_cap = g_coproc_info.arena_cap;

                duke_game_init(0u, net_seat, DukeNetMask(), 0u, ts.frag_limit, net_seed);
                duke_hud_set_single_fb(0u);
                g_menu_mode = 0u;
                set_display_base_atomic(SPIRAM_FB0_BASE);
                back_buf_idx = 1u;
                render_in_flight = 0u;
                fps_frames = 0u; fps_now = 0u;
                fps_vb0 = duke_vblank_counter();
                last_sim_vb = fps_vb0;

                DukeNetPauseForCoproc();
                if (duke_game_render_frame(0u)) {
                    duke_coproc_stream_2bpp_rle(SPIRAM_FB0_BASE, VIEW_Y_START, 0u, VIEW_H);
                }
                app_state = APP_PLAY;
            }
            continue;
        }

        /* ==================== PAUSE / SCOREBOARD OVERLAY ==================== */
        if (app_state == APP_PAUSE) {
            g_menu_mode = 1u;
            if (ts.mode == 0u) {
                const uint8_t *frame_in = DukeNetExchange(0u, 0u, 0);
                if (DukeNetFailed()) {
                    ts.status_line = DukeNetStatusText();
                    DukeNetStop();
                    load_title_music();
                    title_dirty = 1u;
                    app_state = APP_TITLE;
                    continue;
                }
                if (frame_in) {
                    duke_game_sync_online_mask(DukeNetMask());
                    duke_game_step_30hz(frame_in, 0);
                }
            }
            if (rising & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)) {
                pause_sel ^= 1u;
                duke_audio_trigger(SFX_CAMERA);
                uint8_t mask, frags[4], over, win;
                duke_game_get_scores(&mask, frags, &over, &win);
                duke_hud_draw_scoreboard(over ? PSTR("MATCH COMPLETE") : PSTR("SCOREBOARD / PAUSE"),
                                         mask, frags, net_seat, (ts.mode == 0u), pause_sel);
            } else if ((rising & (BTN_START | BTN_A | BTN_B)) || k == KEY_ENTER || k == KEY_ESC) {
                if ((rising & BTN_B) || k == KEY_ESC || pause_sel == 0u) {
                    g_menu_mode = 0u;
                    app_state = APP_PLAY;
                    if (ts.mode == 0u) DukeNetPauseForCoproc();
                    if (duke_game_render_frame(fps_now)) {
                        uint32_t dst = back_buf_idx ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
                        duke_coproc_stream_2bpp_rle(dst, VIEW_Y_START, 0u, VIEW_H);
                        set_display_base_atomic(dst);
                        back_buf_idx ^= 1u;
                    }
                } else {
                    if (ts.mode == 0u) DukeNetStop();
                    load_title_music();
                    ts.status_line = 0;
                    title_dirty = 1u;
                    app_state = APP_TITLE;
                }
            }
            continue;
        }

        /* ==================== ACTIVE 3D GAMEPLAY ==================== */
        g_menu_mode = 0u;
        if ((rising & BTN_START) || k == KEY_ESC) {
            if (render_in_flight) {
                (void)duke_coproc_fb_draw_wait();
                render_in_flight = 0u;
            }
            pause_sel = 0u;
            g_menu_mode = 1u;
            uint8_t mask, frags[4], over, win;
            duke_game_get_scores(&mask, frags, &over, &win);
            duke_hud_draw_scoreboard(over ? PSTR("MATCH COMPLETE") : PSTR("SCOREBOARD / PAUSE"),
                                     mask, frags, net_seat, (ts.mode == 0u), pause_sel);
            app_state = APP_PAUSE;
            continue;
        }
        if ((rising & BTN_SELECT) || k == 'm' || k == 'M') {
            duke_game_cycle_render_mode();
        }
        if (k == 'n' || k == 'N') {
            ts.music_on = duke_audio_music_toggle();
        }

        /* 1. Stream any completed pipelined offline frame FIRST right at VBLANK line 174
         *    (before sim SPI RAM reads burn bottom VBLANK lines!) -> max 30-45 FPS! */
        if (ts.mode != 0u && render_in_flight) {
            if (duke_coproc_fb_draw_wait()) {
                uint32_t dst = back_buf_idx ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
                if (duke_coproc_stream_2bpp_rle(dst, VIEW_Y_START, 0u, VIEW_H)) {
                    set_display_base_atomic(dst);
                    back_buf_idx ^= 1u;
                    fps_frames++;
                }
            }
            render_in_flight = 0u;
        }

        /* 2. Advance 30 Hz deterministic simulation */
        if (ts.mode == 0u) {
            uint8_t li, la;
            int8_t lp;
            duke_game_sample_local(&g_pad, &li, &la, &lp);
            const uint8_t *frame_in = DukeNetExchange(li, la, lp);
            if (DukeNetFailed()) {
                ts.status_line = DukeNetStatusText();
                DukeNetStop();
                load_title_music();
                title_dirty = 1u;
                app_state = APP_TITLE;
                continue;
            }
            if (frame_in) {
                duke_game_sync_online_mask(DukeNetMask());
                duke_game_step_30hz(frame_in, 0);
            }
        } else {
            uint16_t now_vb = duke_vblank_counter();
            uint16_t elapsed = (uint16_t)(now_vb - last_sim_vb);
            if (elapsed >= 2u) {
                uint8_t steps = (elapsed > 4u) ? 2u : (uint8_t)(elapsed >> 1);
                last_sim_vb = (elapsed > 4u) ? now_vb : (uint16_t)(last_sim_vb + (uint16_t)steps * 2u);
                while (steps--) duke_game_step_30hz(0, &g_pad);
            }
        }

        /* Check match-over scoreboard trigger */
        {
            uint8_t mask, frags[4], over, win;
            duke_game_get_scores(&mask, frags, &over, &win);
            if (over) {
                if (render_in_flight) {
                    (void)duke_coproc_fb_draw_wait();
                    render_in_flight = 0u;
                }
                pause_sel = 1u;
                g_menu_mode = 1u;
                duke_hud_draw_scoreboard(PSTR("MATCH COMPLETE!"), mask, frags, net_seat, (ts.mode == 0u), pause_sel);
                app_state = APP_PAUSE;
                continue;
            }
        }

        /* 3. Kick next ESP8266 2bpp Portal 3D render (overlapped offline, atomic burst online) */
        if (ts.mode == 0u) {
            if (DukeNetCoprocSafe() && !DukeNetJoining()) {
                DukeNetPauseForCoproc();
                if (duke_game_render_frame(fps_now)) {
                    uint32_t dst = back_buf_idx ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
                    if (duke_coproc_stream_2bpp_rle(dst, VIEW_Y_START, 0u, VIEW_H)) {
                        set_display_base_atomic(dst);
                        back_buf_idx ^= 1u;
                        fps_frames++;
                    }
                }
            }
        } else {
            duke_game_render_kick(fps_now);
            render_in_flight = 1u;
        }

        /* 3. Update dirty HUD bands cleanly on both buffers */
        uint8_t top_d = 0u, bar_d = 0u;
        if (duke_game_poll_hud(&g_hud, &top_d, &bar_d)) {
            if (top_d) duke_hud_draw_top_bar(&g_hud);
            if (bar_d) duke_hud_draw_status_bar(&g_hud);
        }

        /* 4. Update completed-render FPS once per second */
        uint16_t now_vb = duke_vblank_counter();
        if ((uint16_t)(now_vb - fps_vb0) >= 60u) {
            fps_now = fps_frames;
            fps_frames = 0u;
            fps_vb0 = now_vb;
        }
    }
}
