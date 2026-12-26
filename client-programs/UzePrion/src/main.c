/*
 * main.c - UzePrion (3D Zarch/Virus Hovercraft Shooter on ESP8266 Coprocessor VM + UzeNet).
 *
 * ATmega644 (28.64 MHz):
 *   - Cycle-exact 192x112 256-color RGB332 4x4 CCC display (video_ccc.S)
 *   - Zero-tear double-buffered 128 KiB SPI RAM scanout
 *   - 15,734 Hz 8-bit PWM procedural Zarch/PRION SFX engine (prion_audio.c)
 *   - SNES Joypad + SNES Mouse (classic Zarch tilt flight!) + PS/2 Keyboard
 *   - Crisp 4x8 CCC instrument HUD & title/matchmaking menu (prion_hud.c)
 *   - 2-Player UzeNet Co-op & Dogfight lockstep sync via COPROC_CMD_UMX_IO (prion_net.c)
 *
 * ESP8266 Coprocessor (AT+COPROC=1 @ 3.58/1.79 Mbaud, vmcc bytecode VM):
 *   - Deterministic 3D heightmap terrain + 22 PRION 3D polygon models + shadows
 *   - Hovercraft flight physics, 7 alien archetypes across 10 waves, virus infection
 *   - Direct __fb_draw() flat-shaded 3D rendering into 192x84 RGB332 framebuffer
 *   - Hardware-matched COPROC_FB_PACK_CCC delta stream straight to SPI RAM
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "uzeprion_config.h"
#include "spiram.h"
#include "snes_pad.h"
#include "coproc_link.h"
#include "prion_audio.h"
#include "prion_hud.h"
#include "prion_net.h"
#include "../../../uzenet-uzebox-client/uzenet_rom_identity.h"

/* Official UzeNet ROM release identity marker (20 bytes in Flash) */
UZENET_ROM_IDENTITY_DEFINE(g_uzenet_rom_id, "UZPRION1", UZEPRION_BUILD_NUM);

/* Shared globals with video_4bpp.S */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_spi_enable = 0;
volatile uint8_t  g_video_double_3d = 0;
volatile uint8_t  g_in_stream_mode = 1;
uint8_t           g_jitter_base = 255;
extern uint8_t    g_pal_hi[256];
extern uint8_t    g_pal_lo[256];

/* Authentic 16-color PICO-8 PRION palette in Uzebox RGB332 (BBGGGRRR) */
static const uint8_t PRION_PAL16[16] PROGMEM = {
    RGB332(0, 0, 0), /*  0 PAL_BLACK  */
    RGB332(0, 1, 2), /*  1 PAL_NAVY   (deep ocean / HUD bg) */
    RGB332(0, 3, 3), /*  2 PAL_BLUE   (mid sky / water ripple) */
    RGB332(0, 3, 0), /*  3 PAL_DGREEN (shaded grass / trees) */
    RGB332(5, 2, 0), /*  4 PAL_BROWN  (hills / cliffs) */
    RGB332(2, 2, 1), /*  5 PAL_DGRAY  (dark launchpad / gauge track) */
    RGB332(5, 5, 2), /*  6 PAL_LGRAY  (light launchpad / labels) */
    RGB332(7, 7, 3), /*  7 PAL_WHITE  (crisp white / lasers) */
    RGB332(7, 0, 0), /*  8 PAL_RED    (virus / danger) */
    RGB332(7, 4, 0), /*  9 PAL_ORANGE (explosions / enemy fire) */
    RGB332(7, 7, 0), /* 10 PAL_YELLOW (P2 craft / sand / fuel) */
    RGB332(1, 7, 0), /* 11 PAL_LIME   (sunlit grass / foliage) */
    RGB332(1, 6, 3), /* 12 PAL_CYAN   (P1 wings / sky horizon) */
    RGB332(4, 1, 2), /* 13 PAL_PURPLE (virus terrain / mutant) */
    RGB332(7, 2, 2), /* 14 PAL_PINK   (pest / infected highlight) */
    RGB332(0, 5, 1), /* 15 PAL_GREEN  (mid emerald grass) */
};

static void palette_init(void) {
    for (uint16_t b = 0; b < 256u; b++) {
        g_pal_hi[b] = pgm_read_byte(&PRION_PAL16[(b >> 4) & 0x0Fu]);
        g_pal_lo[b] = pgm_read_byte(&PRION_PAL16[b & 0x0Fu]);
    }
}

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
static volatile uint16_t g_vblank_counter  = 0;
static volatile uint8_t  g_vblank_flag     = 0;

static SnesPadState g_pad;
static PrionVmIn    g_vm_in;
static PrionVmOut   g_vm_out;

static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__("1: dec %0\n\tbrne 1b\n\t" : "+r" (loops));
}

static inline void delay_loops16(uint16_t loops) {
    __asm__ __volatile__("1: sbiw %0, 1\n\tbrne 1b\n\t" : "+w" (loops));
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
        if (g_video_spi_enable && line == PREFETCH_ROW0_START) {
            g_fb_display_base = g_fb_pending_base;
            spiram_seq_read_begin(g_fb_display_base);
        }
    }
    if (line == VBLANK_LINE) {
        g_vblank_flag = 1u;
        g_vblank_counter++;
    }
    if (++line >= TOTAL_LINES) line = 0u;
    g_scanline = line;
}

static uint16_t read_vb(void) {
    uint16_t a, b;
    do { a = g_vblank_counter; b = g_vblank_counter; } while (a != b);
    return a;
}

static void wait_vblank(void) {
    while (!g_vblank_flag) coproc_link_uart_pump();
    g_vblank_flag = 0u;
}

static void set_fb_base(uint32_t base) {
    uint8_t sreg = SREG;
    cli();
    g_fb_pending_base = base;
    SREG = sreg;
}

/* Pack SNES joypad + SNES mouse + PS/2 keyboard into 16-bit VM input mask */
static uint16_t pack_local_input(const SnesPadState *pad) {
    uint16_t bits = 0u;
    uint16_t h = pad->held;
    uint8_t  k = pad->key;

    if ((h & BTN_LEFT)  || k == KEY_LEFT  || k == 'A') bits |= 0x0001u;
    if ((h & BTN_RIGHT) || k == KEY_RIGHT || k == 'D') bits |= 0x0002u;
    if ((h & BTN_UP)    || k == KEY_UP    || k == 'W') bits |= 0x0004u;
    if ((h & BTN_DOWN)  || k == KEY_DOWN  || k == 'S') bits |= 0x0008u;

    if ((h & (BTN_B | BTN_L)) || k == ' ' || (pad->mouse_btn_held & MOUSE_BTN_RIGHT)) bits |= 0x0010u;
    if ((h & (BTN_A | BTN_Y)) || k == 'J' || (pad->mouse_btn_held & MOUSE_BTN_LEFT))  bits |= 0x0020u;
    if ((h & (BTN_X | BTN_R)) || k == 'K' || k == 'M')                                bits |= 0x0040u;

    /* Quantize SNES mouse delta into signed 4-bit nibbles (-7..+7) for Zarch mouse flight */
    if (pad->mouse_present) {
        int8_t dx = (int8_t)(pad->mouse_dx >> 1);
        int8_t dy = (int8_t)(pad->mouse_dy >> 1);
        if (dx > 7) dx = 7; else if (dx < -7) dx = -7;
        if (dy > 7) dy = 7; else if (dy < -7) dy = -7;
        bits |= (uint16_t)((((uint16_t)(dx & 0x0Fu)) << 8) | (((uint16_t)(dy & 0x0Fu)) << 12));
    }
    return bits;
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

    palette_init();
    spiram_init();
    snes_pad_init();
    prion_audio_init();

    spiram_fill_4bpp(SPIRAM_FB0_BASE, 0u, VIDEO_H, PAL_BLACK);
    spiram_fill_4bpp(SPIRAM_FB1_BASE, 0u, VIDEO_H, PAL_BLACK);

    g_video_spi_enable = 1u;
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_PER_LINE - 1u;
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

int main(void) {
    UZENET_ROM_IDENTITY_KEEP(g_uzenet_rom_id);
    hardware_init();

    prion_hud_set_single_fb(0u);
    set_fb_base(SPIRAM_FB0_BASE);
    prion_hud_draw_title(0u, 0u, 0u, 0u, 0u, "PROBING ESP8266 COPROCESSOR...");

    uint8_t coproc_ok = coproc_link_init();
    uint8_t vm_ok = 0u;
    if (coproc_ok && g_coproc_info.has_vm) {
        prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                             g_coproc_info.arena_cap, 0u, "LOADING PRION 3D VM TO ESP8266...");
        vm_ok = coproc_link_load_vm();
    }

    if (!coproc_ok || !vm_ok) {
        static const char e0[] PROGMEM = "ESP8266 COPROC NOT FOUND!";
        static const char e1[] PROGMEM = "ERR1: NO COPROC RESPONSE";
        static const char e2[] PROGMEM = "ERR2: NO BINARY PONG REPLY";
        static const char e3[] PROGMEM = "ERR3: FW MISSING BYTECODE VM";
        static const char e4[] PROGMEM = "ERR4: ARENA RESET FAILED";
        static const char e5[] PROGMEM = "ERR5: FB_CONFIG OOM";
        static const char e6[] PROGMEM = "ERR6: VM_CODE UPLOAD FAILED";
        static const char e7[] PROGMEM = "ERR7: VM_DATA UPLOAD FAILED";
        static const char e8[] PROGMEM = "ERR8: VM_CONFIG FAILED";
        static const char *const errs[9] PROGMEM = { e0, e1, e2, e3, e4, e5, e6, e7, e8 };
        uint8_t ec = g_coproc_info.init_err;
        if (ec > 8u) ec = 0u;
        char ebuf[34];
        const char *ep = (const char *)pgm_read_word(&errs[ec]);
        uint8_t ei = 0u;
        for (; ei < sizeof(ebuf) - 1u; ei++) {
            char c = (char)pgm_read_byte(ep + ei);
            ebuf[ei] = c;
            if (!c) break;
        }
        ebuf[ei] = '\0';
        prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                             g_coproc_info.arena_cap, 0u, ebuf);
        for (;;) { wait_vblank(); prion_audio_pump(); }
    }

    uint8_t sel_mode = 0u;

    for (;;) {
        prion_net_leave();
        g_video_double_3d = 0u;
        prion_hud_set_single_fb(0u);
        set_fb_base(SPIRAM_FB0_BASE);
        prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                             g_coproc_info.arena_cap, sel_mode,
                             "UP/DN:SELECT  START/A/ENTER:LAUNCH");

        for (uint8_t d = 0; d < 10u; d++) {
            wait_vblank(); prion_audio_pump(); snes_pad_poll(&g_pad);
        }

        /* Title menu loop */
        for (;;) {
            wait_vblank();
            prion_audio_pump();
            snes_pad_poll(&g_pad);
            uint16_t p = g_pad.pressed;
            uint8_t  k = g_pad.key;
            uint8_t chg = 0u;
            if ((p & BTN_DOWN) || k == KEY_DOWN || k == 'S') {
                sel_mode = (uint8_t)((sel_mode + 1u) % 3u); chg = 1u;
            } else if ((p & BTN_UP) || k == KEY_UP || k == 'W') {
                sel_mode = (sel_mode == 0u) ? 2u : (uint8_t)(sel_mode - 1u); chg = 1u;
            }
            if (chg) {
                prion_audio_trigger_mask(PRION_SFX_HIT);
                prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                                     g_coproc_info.arena_cap, sel_mode,
                                     "UP/DN:SELECT  START/A/ENTER:LAUNCH");
            }
            if ((p & (BTN_START | BTN_A | BTN_B)) || k == KEY_ENTER || k == ' ') break;
        }

        /* Optional UzeNet 2P Matchmaking */
        uint8_t net_active = 0u;
        uint8_t local_seat = 0u;
        uint32_t match_seed = 0x5A415243UL ^ ((uint32_t)read_vb() << 8);

        if (sel_mode != 0u) {
            prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                                 g_coproc_info.arena_cap, sel_mode,
                                 "CONNECTING TO UZENET HUB (UMX1)...");
            if (prion_net_matchmake(sel_mode)) {
                prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                                     g_coproc_info.arena_cap, sel_mode,
                                     "WAITING FOR PLAYER 2... (B:CANCEL)");
                uint8_t cancelled = 0u;
                for (uint16_t w = 0; w < 900u; w++) {
                    wait_vblank(); prion_audio_pump(); snes_pad_poll(&g_pad);
                    if ((g_pad.pressed & (BTN_B | BTN_SELECT)) || g_pad.key == KEY_ESC) {
                        cancelled = 1u; break;
                    }
                    if (prion_net_poll_lobby()) {
                        net_active = 1u;
                        local_seat = g_net.seat;
                        match_seed = g_net.seed;
                        break;
                    }
                }
                if (cancelled) continue;
            }
            if (!net_active) {
                /* Graceful offline fallback: play with local AI / practice target */
                prion_hud_draw_title(coproc_ok, g_coproc_info.baud_mode, g_coproc_info.has_umx,
                                     g_coproc_info.arena_cap, sel_mode,
                                     "HUB OFFLINE - LAUNCHING LOCAL MODE!");
                for (uint8_t w = 0; w < 40u; w++) { wait_vblank(); prion_audio_pump(); }
            }
        }

        /* Prepare crisp 160x64 (2x line-doubled -> 160x128) 1-band 16-color 4bpp viewport & HUD */
        uint8_t band_h = g_coproc_info.fb_band_h ? g_coproc_info.fb_band_h : VIEW_H;
        prion_hud_set_single_fb(0u);
        set_fb_base(SPIRAM_FB0_BASE);
        spiram_fill_4bpp(SPIRAM_FB0_BASE, 0u, (uint8_t)(HUD_BOT_Y0 + 22u), PAL_BLACK);
        spiram_fill_4bpp(SPIRAM_FB1_BASE, 0u, (uint8_t)(HUD_BOT_Y0 + 22u), PAL_BLACK);
        g_video_double_3d = 1u;

        g_vm_in.p1_in      = 0u;
        g_vm_in.p2_in      = 0u;
        g_vm_in.mode       = sel_mode;
        g_vm_in.local_seat = (uint8_t)((local_seat & 1u) | ((band_h >> 2) << 2));
        g_vm_in.cmd        = 1u; /* reset game */
        g_vm_in.flags      = 0u;
        g_vm_in.seed       = match_seed;

        uint8_t  first_frame = 1u;
        uint8_t  back_idx    = 1u;
        uint16_t fps_vb0     = read_vb();
        uint8_t  fps_cnt     = 0u;
        uint8_t  fps_disp    = 0u;
        uint8_t  hud_dirty   = 1u;
        PrionVmOut prev_out  = {0};

        /* ==================== Main 3D Gameplay Loop ==================== */
        for (;;) {
            prion_audio_pump();
            snes_pad_poll(&g_pad);

            if ((g_pad.pressed & BTN_START) || g_pad.key == KEY_ESC) {
                if (g_vm_out.game_state >= 2u) {
                    g_vm_in.cmd = 1u;
                } else {
                    break;
                }
            } else if (!first_frame) {
                g_vm_in.cmd = 0u;
            }

            uint16_t loc = pack_local_input(&g_pad);
            if (net_active && g_net.state == NET_PLAYING) {
                uint16_t p1 = 0u, p2 = 0u;
                (void)prion_net_exchange_input(loc, &p1, &p2);
                g_vm_in.p1_in = p1;
                g_vm_in.p2_in = p2;
            } else {
                g_vm_in.p1_in = loc;
                g_vm_in.p2_in = 0u;
            }

            /* Double-buffered crisp 16-color 4bpp RLE streaming (1-band on Web/ESP32; 2/3-band on ESP8266!) */
            uint8_t step_ok = 0u;
            uint32_t bb = back_idx ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
            uint8_t all_ok = 1u;
            for (uint8_t by = 0u; by < VIEW_H; by = (uint8_t)(by + band_h)) {
                uint8_t lh = (uint8_t)(VIEW_H - by);
                if (lh > band_h) lh = band_h;
                g_vm_in.flags = by;
                uint8_t bok;
                if (by == 0u && (first_frame || g_vm_in.cmd == 1u)) {
                    bok = coproc_link_vm_step(&g_vm_in, &g_vm_out, first_frame);
                } else {
                    coproc_link_vm_step_begin(&g_vm_in, 0u);
                    bok = coproc_link_vm_step_wait(by == 0u ? &g_vm_out : 0);
                }
                if (!bok) { all_ok = 0u; break; }
                if (by == 0u) {
                    if (first_frame) {
                        first_frame = 0u;
                        fps_vb0 = read_vb();
                        fps_cnt = 0u;
                    }
                    g_vm_in.cmd = 0u;
                    if (g_vm_out.sfx_mask) prion_audio_trigger_mask(g_vm_out.sfx_mask);
                }
                prion_audio_pump();
                if (!coproc_link_stream_4bpp_rle(bb, (uint8_t)(VIEW_Y0 + by), 0u, lh)) {
                    all_ok = 0u;
                    break;
                }
            }
            if (all_ok) {
                set_fb_base(bb);
                back_idx ^= 1u;
                fps_cnt++;
                step_ok = 1u;
            }
            if (step_ok) {
                prion_audio_pump();

                uint16_t now_vb = read_vb();
                if ((uint16_t)(now_vb - fps_vb0) >= 60u) {
                    if (fps_disp != fps_cnt) hud_dirty = 1u;
                    fps_disp = fps_cnt;
                    fps_cnt  = 0u;
                    fps_vb0  = now_vb;
                }

                if (hud_dirty ||
                    prev_out.score != g_vm_out.score || prev_out.p2_score != g_vm_out.p2_score ||
                    prev_out.wave != g_vm_out.wave || prev_out.lives != g_vm_out.lives ||
                    prev_out.missiles != g_vm_out.missiles || prev_out.game_state != g_vm_out.game_state) {
                    prion_hud_draw_top(&g_vm_out, sel_mode, fps_disp, net_active, local_seat);
                }
                if (hud_dirty ||
                    prev_out.infected_pct != g_vm_out.infected_pct || prev_out.enemies_left != g_vm_out.enemies_left ||
                    prev_out.p2_lives != g_vm_out.p2_lives ||
                    (((g_vm_out.tick_cnt & 7u) == 0u) &&
                     (prev_out.fuel != g_vm_out.fuel || prev_out.altitude != g_vm_out.altitude ||
                      prev_out.p2_fuel != g_vm_out.p2_fuel))) {
                    prion_hud_draw_bottom(&g_vm_out, sel_mode, local_seat, hud_dirty);
                }
                prev_out  = g_vm_out;
                hud_dirty = 0u;
            }
        }
    }
}
