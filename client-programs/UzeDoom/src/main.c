/*
 * main.c - UzeDoom (256-Color ESP8266 Coprocessor Portal 3D Doom for Uzebox).
 *
 * ATmega644 owns:
 *   - Cycle-exact 192x144 256-color RGB332 4x4 CCC display (video_ccc.S)
 *   - Zero-tear double-buffered 128 KiB SPI RAM scanout (FB0 @ 0x00000, FB1 @ 0x02000)
 *   - 15,734 Hz 8-bit PWM procedural Doom SFX mixer
 *   - SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard input
 *   - Deterministic Doom gameplay (physics, collision, doors, lifts, pickups, 5 weapons, 3 bots)
 *
 * ESP8266 Coprocessor (AT+COPROC=1 @ 3.58/1.79 Mbaud) owns:
 *   - Full 2.5D BSP traversal, frustum clipping, portal-aperture HLR (COPROC_CMD_PORTAL_RENDER)
 *   - 16x16 4bpp perspective-correct textured walls + 8-band distance fog + N/S contrast
 *   - 16x16 4bpp perspective-correct textured floors & ceilings + 64x32 Phobos parallax skybox
 *   - Depth-clipped 3D billboard sprites + 256-color weapon/muzzle/crosshair/tint overlays
 *   - On-ESP 4x4 CCC block encoding (COPROC_FB_PACK_CCC) streamed straight to SPI RAM!
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "uzedoom_config.h"
#include "spiram.h"
#include "sd_pack.h"
#include "snes_pad.h"
#include "coproc_link.h"
#include "doom_audio.h"
#include "doom_hud.h"
#include "doom_game.h"

/* Official UzeNet ROM release identity marker (20 bytes in Flash) */
typedef struct __attribute__((packed)) {
    char     magic[8];
    char     rom_id[8];
    uint32_t build;
} UzenetRomIdentityMarker;

static const UzenetRomIdentityMarker g_uzenet_rom_id PROGMEM __attribute__((used)) = {
    { 'U','Z','R','O','M','I','D','1' },
    { 'U','Z','E','D','O','O','M','1' },
    UZEDOOM_BUILD_NUM
};

/* Shared globals with video_ccc.S */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_spi_enable = 0;
volatile uint8_t  g_video_mode = 0;       /* Always Mode 0: 192x144 4x4 256-color CCC */
volatile uint8_t  g_in_stream_mode = 1;   /* Enable 15.7 kHz audio PWM ring in video_ccc.S */
uint8_t           g_jitter_base = 255;
uint8_t           g_spi_trash[48];
uint8_t           ccc_row_buf[2][ROW_BYTES];

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
static volatile uint16_t g_vblank_counter  = 0;
static volatile uint8_t  g_vblank_flag     = 0;

static SnesPadState g_pad;
static DoomHudState g_hud;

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
        /* Atomically latch any pending double-buffer page flip right before frame scanout! */
        g_fb_display_base = g_fb_pending_base;
        spiram_seq_read_begin(g_fb_display_base);
    }
    uint8_t *dst = &ccc_row_buf[0][(uint8_t)(chunk << 5)];
    for (uint8_t i = 0; i < 32u; i++) {
        *dst++ = spiram_read_byte_fast();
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
        if (g_video_spi_enable && line >= PREFETCH_ROW0_START && line < ACTIVE_START_LINE) {
            isr_prefetch_row0((uint8_t)(line - PREFETCH_ROW0_START));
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

static uint16_t read_vblank_counter(void) {
    uint16_t a, b;
    do { a = g_vblank_counter; b = g_vblank_counter; } while (a != b);
    return a;
}

static void wait_vblank(void) {
    while (!g_vblank_flag) {
        coproc_link_uart_pump();
    }
    g_vblank_flag = 0u;
}

static void set_display_base_atomic(uint32_t base) {
    uint8_t sreg = SREG;
    cli();
    g_fb_pending_base = base;
    SREG = sreg;
}

static void hardware_init(void) {
    volatile uint8_t keep = pgm_read_byte(&g_uzenet_rom_id.magic[0]);
    (void)keep;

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
    doom_audio_init();

    spiram_fill_ccc_color(SPIRAM_FB0_BASE, 0u, BLOCKS_Y, 0x00u);
    spiram_fill_ccc_color(SPIRAM_FB1_BASE, 0u, BLOCKS_Y, 0x00u);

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

    /* 1. Mount SD card & embedded UZFILES1 pack inside UZEDOOM.UZE first */
    doom_hud_draw_title(0u, 0u, 0u, 0u, 0u, 0u, 0, 0, "SCANNING SD UZEDOOM.UZE...");
    uint8_t map_count = sd_pack_init();
    UzPackEntry ent0;
    const char *mcode = 0, *mtitle = 0;
    if (map_count > 0u && sd_pack_get_entry(0u, &ent0)) {
        mcode = ent0.code;
        mtitle = ent0.title;
    }

    /* 2. Probe ESP8266 coprocessor via pure non-AT PA7 binary protocol (matches UNOS) */
    doom_hud_draw_title(0u, 0u, 0u, 0u, map_count, 0u, mcode, mtitle,
                        "PROBING ESP8266 COPROC (PA7)...");
    uint8_t coproc_ok = coproc_link_init();

    if (!coproc_ok || !g_coproc_info.has_portal_3d || map_count == 0u) {
        char msg[26];
        const char *pmsg = !coproc_ok
                             ? ((g_coproc_info.init_err == 1u) ? PSTR("ERR 1: NO PA7 ACK")
                              : (g_coproc_info.init_err == 2u) ? PSTR("ERR 2: NO 0xA5 PONG")
                              : (g_coproc_info.init_err == 3u) ? PSTR("ERR 3: BAUD SWITCH")
                                                               : PSTR("ESP8266 NOT FOUND!"))
                         : !g_coproc_info.has_portal_3d ? PSTR("UPDATE COPROC FIRMWARE!")
                         : PSTR("NO SD / UZEDOOM.UZE!");
        for (uint8_t i = 0; i < 25u; i++) {
            msg[i] = (char)pgm_read_byte(pmsg + i);
            if (!msg[i]) break;
        }
        msg[25] = '\0';
        doom_hud_draw_title(coproc_ok, g_coproc_info.baud_mode,
                            g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                            map_count, 0u, mcode, mtitle, msg);
        for (;;) {
            wait_vblank();
            doom_audio_pump();
        }
    }

    uint8_t sel_map = 0u;
    UzPackEntry ent;

    for (;;) {
        /* ==================== Title & Interactive SD Map Selector ==================== */
        doom_audio_music_stop();
        doom_hud_set_single_fb(0u);
        set_display_base_atomic(SPIRAM_FB0_BASE);
        sd_pack_get_entry(sel_map, &ent);
        doom_hud_draw_title(coproc_ok, g_coproc_info.baud_mode,
                            g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                            map_count, sel_map, ent.code, ent.title,
                            "PRESS START / A / ENTER TO PLAY");
        {
            uint32_t tlen = 0UL;
            uint8_t  tdiv = 2u;
            if (sd_pack_load_music(0u, &tlen, &tdiv)) {
                doom_audio_music_start(tlen, tdiv);
            }
        }

        /* Debounce any held buttons before listening for map picker input */
        for (uint8_t d = 0; d < 10u; d++) {
            wait_vblank();
            doom_audio_music_refill();
            doom_audio_pump();
            snes_pad_poll(&g_pad);
        }

        for (;;) {
            wait_vblank();
            doom_audio_music_refill();
            doom_audio_pump();
            snes_pad_poll(&g_pad);
            uint16_t p = g_pad.pressed;
            uint8_t  k = g_pad.key;
            uint8_t changed = 0u;

            if ((p & BTN_X) || k == 'N') {
                doom_audio_music_toggle();
            }
            if ((p & (BTN_RIGHT | BTN_DOWN)) || k == KEY_RIGHT || k == KEY_DOWN || k == 'D') {
                sel_map = (uint8_t)((sel_map + 1u) % map_count);
                changed = 1u;
            } else if ((p & (BTN_LEFT | BTN_UP)) || k == KEY_LEFT || k == KEY_UP || k == 'A') {
                sel_map = (sel_map == 0u) ? (uint8_t)(map_count - 1u) : (uint8_t)(sel_map - 1u);
                changed = 1u;
            }
            if (changed) {
                doom_audio_trigger(SFX_PICKUP);
                sd_pack_get_entry(sel_map, &ent);
                doom_hud_draw_title(coproc_ok, g_coproc_info.baud_mode,
                                    g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                                    map_count, sel_map, ent.code, ent.title,
                                    "PRESS START / A / ENTER TO PLAY");
            }
            if ((p & (BTN_START | BTN_A | BTN_B)) ||
                k == KEY_ENTER || k == ' ' ||
                (g_pad.mouse_btn_pressed & MOUSE_BTN_LEFT)) {
                break;
            }
        }

        /* Load selected map from SD -> SPI RAM -> ESP8266 Coprocessor Arena */
        doom_hud_draw_title(coproc_ok, g_coproc_info.baud_mode,
                            g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                            map_count, sel_map, ent.code, ent.title,
                            "LOADING MAP FROM SD CARD...");
        if (!doom_game_load_map(sel_map)) {
            char fmsg[26] = "MAP FAIL S00 E00";
            uint8_t stp = doom_game_last_fail_step();
            uint8_t err = g_coproc_info.last_err_code;
            fmsg[10] = (char)('0' + (stp / 10u));
            fmsg[11] = (char)('0' + (stp % 10u));
            static const char hx[16] PROGMEM = "0123456789ABCDEF";
            fmsg[14] = (char)pgm_read_byte(hx + (err >> 4));
            fmsg[15] = (char)pgm_read_byte(hx + (err & 0x0Fu));
            doom_hud_draw_title(coproc_ok, g_coproc_info.baud_mode,
                                g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                                map_count, sel_map, ent.code, ent.title, fmsg);
            for (uint8_t w = 0; w < 120u; w++) { wait_vblank(); doom_audio_pump(); }
            continue;
        }

        /* Clear viewport band on both buffers before drawing compact HUD */
        spiram_fill_ccc_color(SPIRAM_FB0_BASE, VIEW_ROW_START, VIEW_ROW_COUNT, 0x00u);
        spiram_fill_ccc_color(SPIRAM_FB1_BASE, VIEW_ROW_START, VIEW_ROW_COUNT, 0x00u);
        uint8_t td = 1u, bd = 1u;
        if (doom_game_poll_hud(&g_hud, &td, &bd)) {
            doom_hud_draw_top_bar(&g_hud);
            doom_hud_draw_status_bar(&g_hud);
        }

        uint8_t  back_idx    = 1u;
        uint16_t last_vb     = read_vblank_counter();
        uint16_t fps_vb0     = last_vb;
        uint8_t  fps_frames  = 0u;
        uint8_t  fps_display = 0u;

        uint8_t view_rows = g_coproc_info.fb_h ? (uint8_t)(g_coproc_info.fb_h >> 2) : VIEW_ROW_COUNT;
        uint8_t view_row0 = g_coproc_info.fb_h ? g_coproc_info.fb_row_start : VIEW_ROW_START;

        /* Only enable COPROC_FB_READ_DELTA when plenty of DRAM exists (>=24 KiB arena):
         * on real ESP8266, delta lazily mallocs a second fb_prev shadow buffer and would OOM! */
        if (g_coproc_info.has_ccc_delta && g_coproc_info.arena_cap >= 24576UL) {
            doom_hud_set_single_fb(1u);
            set_display_base_atomic(SPIRAM_FB0_BASE);
            snes_pad_poll(&g_pad);
            doom_game_render_kick(0u);
            uint16_t stream_vb = read_vblank_counter();

            for (;;) {
                while (read_vblank_counter() == stream_vb) {
                    coproc_link_uart_pump();
                }
                stream_vb = read_vblank_counter();

                /* Start delta stream immediately at VBLANK line 174 (don't spend VBLANK
                 * scanlines decoding audio before streaming — pump audio right after!). */
                if (coproc_link_fb_draw_wait()) {
                    if (coproc_link_stream_ccc_delta(SPIRAM_FB0_BASE, view_row0, 0u, view_rows)) {
                        fps_frames++;
                    }
                }
                doom_audio_pump();

                uint16_t now_vb = read_vblank_counter();
                uint16_t delta_vb = (uint16_t)(now_vb - last_vb);
                if (delta_vb == 0u) delta_vb = 1u;
                last_vb = now_vb;

                snes_pad_poll(&g_pad);
                /* Press START / ESC / TAB in-game to return to SD Map Selector! */
                if ((g_pad.pressed & BTN_START) || g_pad.key == KEY_ESC || g_pad.key == KEY_TAB) {
                    break;
                }

                uint8_t dt = (delta_vb > 4u) ? 4u : (uint8_t)delta_vb;
                doom_game_tick(&g_pad, dt);

                if ((uint16_t)(now_vb - fps_vb0) >= 60u) {
                    fps_display = fps_frames;
                    fps_frames = 0u;
                    fps_vb0 = now_vb;
                }

                doom_game_render_kick(fps_display);

                if (doom_game_poll_hud(&g_hud, &td, &bd)) {
                    if (td) doom_hud_draw_top_bar(&g_hud);
                    if (bd) doom_hud_draw_status_bar(&g_hud);
                }
                doom_audio_music_refill();
                doom_audio_pump();
            }
            continue;
        }

        for (;;) {
            uint16_t now_vb = read_vblank_counter();
            uint16_t delta_vb = (uint16_t)(now_vb - last_vb);
            if (delta_vb == 0u) {
                wait_vblank();
                now_vb = read_vblank_counter();
                delta_vb = (uint16_t)(now_vb - last_vb);
            }
            last_vb = now_vb;

            snes_pad_poll(&g_pad);
            doom_audio_music_refill();
            doom_audio_pump();
            if ((g_pad.pressed & BTN_START) || g_pad.key == KEY_ESC || g_pad.key == KEY_TAB) {
                break;
            }

            uint8_t dt = (delta_vb > 4u) ? 4u : (uint8_t)delta_vb;
            doom_game_tick(&g_pad, dt);

            if (doom_game_render_frame(fps_display)) {
                doom_audio_pump();
                uint32_t back_base = back_idx ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
                if (coproc_link_stream_ccc_rows(back_base, view_row0, 0u, view_rows)) {
                    set_display_base_atomic(back_base);
                    back_idx ^= 1u;
                    fps_frames++;
                }
            }
            doom_audio_pump();

            if (doom_game_poll_hud(&g_hud, &td, &bd)) {
                if (td) doom_hud_draw_top_bar(&g_hud);
                if (bd) doom_hud_draw_status_bar(&g_hud);
            }

            if ((uint16_t)(now_vb - fps_vb0) >= 60u) {
                fps_display = fps_frames;
                fps_frames = 0u;
                fps_vb0 = now_vb;
            }
        }
    }
}
