/*
 * main.c - UzeSoR3 ("Streets of Rage 3" Stage 1 Port for Uzebox)
 *
 * Architecture:
 *   - ATmega644 @ 28.636363 MHz + 128 KiB SPI RAM (PA4) + UzeNet ESP8266 Coprocessor
 *   - Single UZESOR3.UZE with embedded Packrom dependency=SOR3DATA.BIN cached in ESP Flash
 *   - 144x96 (scanline-doubled 144x192) 16-color widescreen SPI-RAM double-buffered video
 *   - Dual SNES Gamepad input (P1 on PA0, P2 on PA1; strictly preserves PA4 & PA7)
 *   - Locked 30.00 FPS gameplay + 15.734 kHz ESP8266 APU (UZM1 music + SoR3 DPCM SFX)
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "coproc_client.h"
#include "uzenet_coop.h"
#include "game.h"

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | UZSOR301 | build=4) */
static const uint8_t k_uzesor3_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','Z','S','O','R','3','0','1',
    0x04u, 0x00u, 0x00u, 0x00u
};

#define SYNC_PORT        PORTB
#define SYNC_DDR         DDRB
#define SYNC_PIN_BIT     0
#define AUDIO_DDR        DDRD
#define AUDIO_PIN_BIT    7
#define AUDIO_PWM_REG    OCR2A
#define NTSC_CYCLES_LINE 1820u
#define TOTAL_LINES      262u

/* Dual SNES Joypad pins on PORTA (PA0=P1 DATA, PA1=P2 DATA, PA2=LATCH, PA3=CLK)
 * Strictly NEVER touch PA4 (SPI RAM CS) or PA7 (ESP8266)! */
#define PAD_PORT         PORTA
#define PAD_DDR          DDRA
#define PAD_PIN          PINA
#define PAD_DATA1_BIT    0
#define PAD_DATA2_BIT    1
#define PAD_LATCH_BIT    2
#define PAD_CLK_BIT      3

static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__ ("1: dec %0\n\t brne 1b\n\t" : "+r" (loops));
}

static inline void vsync_wait_tcnt1_uart(uint16_t target) {
    uint16_t poll_until = (target > 28u) ? (uint16_t)(target - 28u) : 0u;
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
        if (UCSR0A & (1 << RXC0)) {
            uint8_t h = g_uart_rx_head;
            g_uart_rx_buf[h] = UDR0;
            g_uart_rx_head = (uint8_t)(h + 1u);
        }
        if (g_audio_enable) {
            uint16_t rp = g_audio_rpos;
            AUDIO_PWM_REG = g_audio_ring[rp & AUDIO_RING_MASK];
            g_audio_rpos = (rp + 1u) & AUDIO_RING_MASK;
        }
    }

    if (line == 232u) {
        g_vb_start_cnt++;
    }

    if (g_video_enable) {
        /* Enable hardware RX interrupt ONLY during non-VSync VBlank (lines 9..37, 232..260)
         * so full-duplex 0x7E UzeNet frames at 1.79 Mbaud never overrun while keeping
         * VSync (0..8) and active video scanlines (40..231) 100% zero-jitter! */
        if (line == 232u || line == 9u) {
            UCSR0B |= (1 << RXCIE0);
        } else if (line == 261u || line == 38u) {
            UCSR0B &= (uint8_t)~(1 << RXCIE0);
        }
    }

    if (g_sd_pacing && line >= 9u) {
        /* Emulate Uzebox video-kernel ISR duty during boot-time FS_Init() (~25 cyc/line
         * for main -> ~850 ms per BL_SD_Init pass) so Bootloader5 clears 500-1000 ms SD init! */
        while (TCNT1 < 1730u) { }
    }

    line++;
    if (line >= TOTAL_LINES) {
        line = 0;
        g_vblank_flag = 1;
        g_frame_counter++;
    }
    g_scanline = line;
}

/* ---- Dual SNES Pad Polling (P1 + P2 simultaneously!) ---- */
static uint16_t g_p1_held = 0, g_p1_prev = 0, g_p1_press = 0;
static uint16_t g_p2_held = 0, g_p2_prev = 0, g_p2_press = 0;

static void pad_init(void) {
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= ~((1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT));
    /* Uzebox SNES standard: CLK (PA3) idles HIGH, LATCH (PA2) idles LOW so LATCH
     * pulses see PA3:PA2 = 11 (never 01, which is the Uzebox Keyboard dongle trigger!). */
    PAD_PORT |=  (1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT) | (1 << PAD_CLK_BIT);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
}

static void pad_poll_both(void) {
    uint16_t b1 = 0, b2 = 0;
    PAD_PORT |= (1 << PAD_CLK_BIT);
    PAD_PORT |= (1 << PAD_LATCH_BIT);
    delay_loops8(12);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
    delay_loops8(6);
    for (uint8_t i = 0; i < 12u; i++) {
        /* Official Uzebox kernel ReadButtons() sequence: drop CLK LOW, read PINA, raise CLK HIGH */
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        delay_loops8(4);
        uint8_t pin = PAD_PIN;
        if (!(pin & (1 << PAD_DATA1_BIT))) b1 |= (uint16_t)(1u << i);
        if (!(pin & (1 << PAD_DATA2_BIT))) b2 |= (uint16_t)(1u << i);
        PAD_PORT |= (1 << PAD_CLK_BIT);
        delay_loops8(4);
    }
    if (b1 == 0x0FFFu) b1 = 0u;
    if (b2 == 0x0FFFu) b2 = 0u;
    g_p1_press |= (uint16_t)(b1 & ~g_p1_prev);
    g_p1_prev  = b1;
    g_p1_held  = b1;
    g_p2_press |= (uint16_t)(b2 & ~g_p2_prev);
    g_p2_prev  = b2;
    g_p2_held  = b2;
}

static void hw_video_audio_init(void) {
    /* Video RGB332 DAC on PORTC */
    DDRC  = 0xFFu;
    PORTC = 0x00u;

    /* Composite Sync on PB0 */
    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    /* Fast PWM Audio DAC on PD7 (OC2A) */
    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    OCR2A  = 128u;

    /* Timer1 CTC mode: exact 1,820 cycles/scanline (15,734.26 Hz) */
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_LINE - 1u;
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
}

/* Display-list staging buffer (~640 B handles 20+ sprites + parallax + HUD) */
static uint8_t g_draw_buf[640];

int main(void) {
    cli();
    if (pgm_read_byte(&k_uzesor3_rom_id[0]) != 'U') {
        for (;;) { }
    }

    /* 1. Initialize hardware timers, DACs, and dual SNES pads (video disabled during SD/Flash boot!) */
    pad_init();
    hw_video_audio_init();

    /* 2. Init SPI RAM CS HIGH before SD/Coprocessor boot */
    spiram_hw_init();

    /* 3. Keep interrupts disabled during fast SD Packrom -> ESP8266 Flash cache boot
     *    so 3.58 Mbaud replies and SD transfers complete at maximum speed with zero latency! */
    g_video_enable = 0u;
    g_audio_enable = 0u;

    uint8_t boot_ok = 0u;
    for (uint8_t tries = 0u; tries < 4u; tries++) {
        g_boot_err = 0u;
        if (cp_init_and_load_pack()) {
            boot_ok = 1u;
            break;
        }
    }
    if (!boot_ok) {
        /* Solid red error diagnostic tint if ESP8266 Coprocessor or SD asset pack missing */
        for (uint16_t i = 0; i < 256u; i++) g_pal_hi[i] = 0x07u;
        g_video_enable = 1u;
        sei();
        for (;;) { }
    }

    /* 4. Re-ensure SPI RAM is in clean sequential mode after any SD transfer, then enable video! */
    spiram_hw_init();
    pad_poll_both(); /* Prime controller baseline before enabling interrupts */
    g_p1_press = 0u;
    g_p2_press = 0u;
    unet_init();
    game_init();
    g_video_enable = 1u;
    sei();

    /* 5. Align initial kick-off right to scanline 232 (start of 70-line VBlank) */
    uint8_t next_vb = (uint8_t)(g_vb_start_cnt + 1u);
    while ((int8_t)(g_vb_start_cnt - next_vb) < 0) {
        cp_net_poll_rx();
        if (cp_in_safe_vblank()) cp_service_audio();
    }
    next_vb = (uint8_t)(g_vb_start_cnt + 2u);

    /* 6. Main loop with 60 Hz latched edge sampling + auto-recovery on browser Connect/Disconnect */
    uint8_t cp_fail_streak = 0u;
    uint8_t last_pad_vb = g_vb_start_cnt;
    for (;;) {
        cp_net_poll_rx();
        pad_poll_both();
        uint16_t p1p = g_p1_press, p2p = g_p2_press;
        g_p1_press = 0u;
        g_p2_press = 0u;
        game_step(g_p1_held, p1p, g_p2_held, p2p);
        game_sync_hud_text();

        uint16_t dlen = game_build_draw_list(g_draw_buf, sizeof(g_draw_buf));
        if (!cp_draw_and_stream_frame(g_draw_buf, dlen, game_is_playing())) {
            if (++cp_fail_streak >= 2u) {
                cp_fail_streak = 0u;
                (void)cp_reconnect_transport(1u);
                game_restore_after_reconnect();
                next_vb = (uint8_t)(g_vb_start_cnt + 2u);
                continue;
            }
        } else {
            cp_fail_streak = 0u;
        }

        /* Pace cleanly and sample pad edges once per VBlank so brief web key taps never drop! */
        while ((int8_t)(g_vb_start_cnt - next_vb) < 0 || !cp_in_safe_vblank()) {
            cp_net_poll_rx();
            if (g_vb_start_cnt != last_pad_vb) {
                last_pad_vb = g_vb_start_cnt;
                pad_poll_both();
            }
            if (cp_in_safe_vblank()) cp_service_audio();
        }
        g_fb_front_idx ^= 1u;
        cp_net_poll_rx();
        if (cp_in_safe_vblank()) cp_service_audio();

        if ((int8_t)(g_vb_start_cnt - next_vb) >= 2) {
            next_vb = (uint8_t)(g_vb_start_cnt + 2u);
        } else {
            next_vb = (uint8_t)(next_vb + 2u);
        }
    }
    return 0;
}
