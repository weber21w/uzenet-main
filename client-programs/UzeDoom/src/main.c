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

    /* Boot splash while probing ESP8266 coprocessor */
    doom_hud_draw_title(0u, 0u, 0u, 0u, "PROBING ESP8266 COPROC...");
    uint8_t coproc_ok = coproc_link_init();

    doom_hud_draw_title(coproc_ok, g_coproc_info.turbo_358,
                        g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                        (coproc_ok && g_coproc_info.has_portal_3d)
                            ? "UPLOADING E1M1 256C ASSETS..."
                            : "NEED COPROC PORTAL_3D FW");

    /* Upload E1M1 scene + 256-color textures/flats/skybox/weapons to ESP8266 arena */
    uint8_t scene_ok = 0u;
    if (coproc_ok && g_coproc_info.has_portal_3d) {
        scene_ok = doom_game_upload_scene();
    }

    if (!scene_ok) {
        doom_hud_draw_title(coproc_ok, g_coproc_info.turbo_358,
                            g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                            coproc_ok ? "ARENA UPLOAD FAILED!" : "ESP8266 NOT FOUND!");
        for (;;) {
            wait_vblank();
            doom_audio_pump();
        }
    }

    /* Brief title screen: press START / A / B / ENTER, or auto-launch after ~1.5s if idle */
    doom_hud_draw_title(coproc_ok, g_coproc_info.turbo_358,
                        g_coproc_info.has_portal_3d, g_coproc_info.arena_cap,
                        "READY! PRESS START / ENTER");
    snes_pad_poll(&g_pad);
    g_pad.pressed = 0u;
    for (uint8_t wait_f = 0u; wait_f < 90u; wait_f++) {
        wait_vblank();
        doom_audio_pump();
        snes_pad_poll(&g_pad);
        if ((g_pad.pressed & (BTN_START | BTN_A | BTN_B)) ||
            g_pad.key == KEY_ENTER || g_pad.key == ' ' ||
            (g_pad.mouse_btn_pressed & MOUSE_BTN_LEFT)) {
            break;
        }
    }

    /* Enter E1M1 Hangar! Clear viewport band on both buffers before drawing HUD */
    spiram_fill_ccc_color(SPIRAM_FB0_BASE, VIEW_ROW_START, VIEW_ROW_COUNT, 0x00u);
    spiram_fill_ccc_color(SPIRAM_FB1_BASE, VIEW_ROW_START, VIEW_ROW_COUNT, 0x00u);
    doom_game_init();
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

    if (g_coproc_info.has_ccc_delta) {
        /* Tight VBLANK-pipelined CCC delta loop (single FB0, zero stale blocks):
         * ESP8266 renders frame N+1 in parallel during active NTSC scanlines 62..173
         * while ATmega644 scans out frame N; at VBLANK line 174 ACK is already ready
         * so CCC delta patches stream immediately across the 88-line bottom VBLANK! */
        doom_hud_set_single_fb(1u);
        set_display_base_atomic(SPIRAM_FB0_BASE);
        snes_pad_poll(&g_pad);
        doom_game_render_kick(0u);
        uint16_t stream_vb = read_vblank_counter();

        for (;;) {
            /* 1. Wait for a fresh VBLANK only if we are still in the same frame;
             *    never discard a fresh VBLANK that just started! */
            while (read_vblank_counter() == stream_vb) {
                coproc_link_uart_pump();
            }
            stream_vb = read_vblank_counter();
            doom_audio_pump();

            /* 2. Collect tiny 6-byte FB_DRAW ACK and stream changed CCC blocks
             *    straight into FB0 inside blanking (0xFF rows overlapped UART->SPI!). */
            if (coproc_link_fb_draw_wait()) {
                if (coproc_link_stream_ccc_delta(SPIRAM_FB0_BASE, VIEW_ROW_START, 0u, VIEW_ROW_COUNT)) {
                    fps_frames++;
                }
            }

            doom_audio_pump();

            /* 3. Advance gameplay with fresh input and IMMEDIATELY kick frame N+1
             *    so ESP8266 renders in parallel across active NTSC lines 62..173! */
            uint16_t now_vb = read_vblank_counter();
            uint16_t delta_vb = (uint16_t)(now_vb - last_vb);
            if (delta_vb == 0u) delta_vb = 1u;
            last_vb = now_vb;

            snes_pad_poll(&g_pad);
            uint8_t dt = (delta_vb > 4u) ? 4u : (uint8_t)delta_vb;
            doom_game_tick(&g_pad, dt);

            /* Update live FPS once per ~1 second (60 VBLANKs) before kicking render */
            if ((uint16_t)(now_vb - fps_vb0) >= 60u) {
                fps_display = fps_frames;
                fps_frames = 0u;
                fps_vb0 = now_vb;
            }

            doom_game_render_kick(fps_display);

            /* 4. Refresh compact HUD / top banner only when changed (single FB0!) */
            if (doom_game_poll_hud(&g_hud, &td, &bd)) {
                if (td) doom_hud_draw_top_bar(&g_hud);
                if (bd) doom_hud_draw_status_bar(&g_hud);
            }
            doom_audio_pump();
        }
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
        doom_audio_pump();

        uint8_t dt = (delta_vb > 4u) ? 4u : (uint8_t)delta_vb;
        doom_game_tick(&g_pad, dt);

        /* 1. Ask ESP8266 to render full 192x84 256-color 3D frame + weapon + crosshair + tint */
        if (doom_game_render_frame(fps_display)) {
            doom_audio_pump();

            /* 2. Stream 21 CCC block rows (4,032 B) directly into SPI RAM back buffer */
            uint32_t back_base = back_idx ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
            if (coproc_link_stream_ccc_rows(back_base, VIEW_ROW_START, 0u, VIEW_ROW_COUNT)) {
                /* 3. Atomic tear-free page flip on next VSYNC! */
                set_display_base_atomic(back_base);
                back_idx ^= 1u;
                fps_frames++;
            }
        }

        doom_audio_pump();

        /* 4. Refresh HUD / top banner only when health, ammo, weapon, face, toast, or FPS changes */
        if (doom_game_poll_hud(&g_hud, &td, &bd)) {
            if (td) doom_hud_draw_top_bar(&g_hud);
            if (bd) doom_hud_draw_status_bar(&g_hud);
        }

        /* 5. Update live FPS once per ~1 second (60 VBLANKs) */
        if ((uint16_t)(now_vb - fps_vb0) >= 60u) {
            fps_display = fps_frames;
            fps_frames = 0u;
            fps_vb0 = now_vb;
        }
    }
}
