/*
 * main.c - Alchemist's Folly (ALCHEMST.UZE)
 *
 * Grounded, 100% non-magical Diablo 2-inspired Alchemy & Iron ARPG for Uzebox +
 * UzeNet ESP8266 Coprocessor (128x96 16-color 4bpp SPI-RAM double-buffered +
 * 8-voice UZM1 dark-medieval soundtrack & SFX + SNES Joypad/Mouse/PS2 Keyboard +
 * 2P UzeNet UMX1 Co-op Dungeon & PvP Crucible Duel Arena).
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "alch_config.h"
#include "coproc_client.h"
#include "snes_pad.h"
#include "alch_net.h"
#include "alch_game.h"
#include "assets_data.h"

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32) */
static const uint8_t k_alch_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'A','L','C','H','E','M','S','T',
    (uint8_t)(ALCH_BUILD_NUM & 0xFFu), 0x00u, 0x00u, 0x00u
};

#define SYNC_PORT        PORTB
#define SYNC_DDR         DDRB
#define SYNC_PIN_BIT     0
#define AUDIO_DDR        DDRD
#define AUDIO_PIN_BIT    7
#define AUDIO_PWM_REG    OCR2A
#define NTSC_CYCLES_LINE 1820u
#define TOTAL_LINES      262u

/* ---- Exact NTSC VSYNC & blank-line handler called by video_4bpp.S ---- */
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

static void video_audio_hw_init(void) {
    cli();
    /* RGB332 DAC output on PORTC */
    DDRC = 0xFFu;
    PORTC = 0x00u;

    /* NTSC HSYNC/VSYNC on PB0 */
    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    /* Fast PWM 8-bit Audio on PD7 (OC2A) */
    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128u;

    /* Timer1 CTC mode: exact 1820 cycles/scanline (15,734.26 Hz) */
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = (uint16_t)(NTSC_CYCLES_LINE - 1u);
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

int main(void) {
    spiram_hw_init();
    snes_pad_init();
    cp_set_palette_P(g_pal_alch);

    /* Start NTSC video ISR & inline UART RX catcher first (matches UzeMario16!) */
    g_video_enable = 1u;
    video_audio_hw_init();

    if (pgm_read_byte(&k_alch_rom_id[0]) != 'U') {
        for (;;) { }
    }

    if (!cp_init_and_upload()) {
        /* Diagnostic red screen if ESP8266 coprocessor didn't respond */
        for (uint16_t i = 0; i < 256u; i++) g_pal_hi[i] = 0x07u;
        for (;;) { }
    }

    game_init();
    SnesPadState pad;
    memset(&pad, 0, sizeof(pad));

    /* Align initial kick-off right to scanline 232 (start of VBlank) */
    uint8_t target_vb = (uint8_t)(g_vb_start_cnt + 1u);
    while ((int8_t)(g_vb_start_cnt - target_vb) < 0) {
        if (cp_in_safe_vblank()) cp_service_audio();
    }
    snes_pad_poll(&pad);
    uint8_t stream_h = render_frame();

    for (;;) {
        /* PHASE 1 (Even VBlank, scanline 232):
         * Stream the pre-rendered frame IMMEDIATELY at the start of the 63-line VBlank
         * window (gets full 16.6 ms budget without ever stalling for an extra frame!). */
        target_vb = (uint8_t)(g_vb_start_cnt + 1u);
        while ((int8_t)(g_vb_start_cnt - target_vb) < 0) {
            if (cp_in_safe_vblank()) cp_service_audio();
        }
        (void)cp_stream_frame_to_back_rows(stream_h);

        /* PHASE 2 (Odd VBlank, scanline 232, +16.7 ms):
         * Tear-free flip to display the new frame, top off audio & poll inputs in VBlank,
         * then run game logic + UzeNet sync + submit next FB_DRAW while ESP8266 renders
         * in parallel before the next Phase 1! -> ROCK-SOLID LOCKED 30.00 FPS! */
        target_vb = (uint8_t)(target_vb + 1u);
        if ((int8_t)(g_vb_start_cnt - target_vb) >= 0 && !cp_in_safe_vblank()) {
            target_vb = (uint8_t)(g_vb_start_cnt + 1u);
        }
        while ((int8_t)(g_vb_start_cnt - target_vb) < 0 || !cp_in_safe_vblank()) {
            if (cp_in_safe_vblank()) cp_service_audio();
        }
        g_fb_front_idx ^= 1u;
        if (cp_in_safe_vblank()) cp_service_audio();
        if (cp_in_safe_vblank()) cp_service_audio();
        snes_pad_poll(&pad);
        if (g_game.screen != SCR_TITLE) {
            uint8_t ptt = (((pad.held & (BTN_L | BTN_R)) == (BTN_L | BTN_R)) ||
                           (pad.kbd_act_held & (1u << 2))) ? 1u : 0u;
            alch_net_service_voice(ptt);
        }

        if (g_game.screen == SCR_TITLE) {
            game_tick_title(&pad);
        } else if (g_game.screen == SCR_LOBBY) {
            game_tick_lobby(&pad);
        } else {
            uint16_t local_in = game_build_local_net_input(&pad);
            uint16_t ins[MAX_PLAYERS];
            memset(ins, 0, sizeof(ins));
            ins[g_game.local_seat] = local_in;
            if (g_game.mode != MODE_SOLO && g_net.state == NET_PLAYING) {
                (void)alch_net_exchange_input(local_in, ins);
            }
            game_tick_play(&pad, ins);
        }
        stream_h = render_frame();
    }
    return 0;
}
