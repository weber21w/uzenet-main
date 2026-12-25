/* ============================================================================
 * esp_probe.c — ATmega644 Uzebox ESP8266 Blob Timing & High-Baud UART0 Probe
 *
 * Uses PA7 (directly wired to ESP8266 GPIO0 on UzeNet boards) + Timer1 (/8 =
 * 3.579545 MHz, 0.279 us/tick) inside bounded cli() bursts to profile ESP8266
 * NMI / IRQ-lockout pulse widths with +/-0.3 us accuracy and ZERO scope clips.
 *
 * Optional simultaneous line-rate UART0 TX/RX stress (115.5k / 1.79M / 3.58M)
 * lets you correlate exact PA7 lockout spikes with high-baud UART drops!
 * ============================================================================ */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>

#include "data/font-6x8-full.inc"
#include "pa7_capture.h"

/* Compile-time ABI check against pa7_capture.S byte offsets */
typedef char _chk_tx_seq[(offsetof(pa7_stats_t, tx_seq) == 45) ? 1 : -1];
typedef char _chk_tx_bytes[(offsetof(pa7_stats_t, tx_bytes) == 46) ? 1 : -1];
typedef char _chk_rx_bytes[(offsetof(pa7_stats_t, rx_bytes) == 50) ? 1 : -1];
typedef char _chk_rx_ferr[(offsetof(pa7_stats_t, rx_ferr) == 54) ? 1 : -1];
typedef char _chk_rx_dor[(offsetof(pa7_stats_t, rx_dor) == 56) ? 1 : -1];
typedef char _chk_stuck[(offsetof(pa7_stats_t, stuck_active_wraps) == 58) ? 1 : -1];

/* Baud stress modes (U2X0 = 1 @ F_CPU = 28,636,363 Hz):
 *   baud = 28,636,363 / (8 * (UBRR0 + 1)) */
typedef enum {
    BAUD_OFF = 0,
    BAUD_115K,
    BAUD_1790K,
    BAUD_3580K,
    BAUD_COUNT
} baud_mode_t;

static const uint16_t k_ubrr[BAUD_COUNT] = {
    0u,   /* OFF */
    30u,  /* 115,469 baud (+0.23% vs 115200) */
    1u,   /* 1,789,772 baud */
    0u,   /* 3,579,545 baud */
};

static const char s_baud_0[] PROGMEM = "OFF  ";
static const char s_baud_1[] PROGMEM = "115K ";
static const char s_baud_2[] PROGMEM = "1.79M";
static const char s_baud_3[] PROGMEM = "3.58M";
static PGM_P const k_baud_names[BAUD_COUNT] PROGMEM = {
    s_baud_0, s_baud_1, s_baud_2, s_baud_3
};

static const char s_b0[] PROGMEM = "<10u  ";
static const char s_b1[] PROGMEM = "10-25 ";
static const char s_b2[] PROGMEM = "25-50 ";
static const char s_b3[] PROGMEM = "50-78 ";
static const char s_b4[] PROGMEM = "78-156";
static const char s_b5[] PROGMEM = "156-357";
static const char s_b6[] PROGMEM = "357-1m";
static const char s_b7[] PROGMEM = ">1000u";
static PGM_P const k_bucket_labels[PA7_NUM_BUCKETS] PROGMEM = {
    s_b0, s_b1, s_b2, s_b3, s_b4, s_b5, s_b6, s_b7
};

static pa7_stats_t g_stats;

static void stats_reset(void) {
    memset(&g_stats, 0, sizeof(g_stats));
    g_stats.min_ticks = 0xFFFFu;
}

/* Called from pa7_capture.S on every completed PA7 pulse. */
void pa7_record_pulse(pa7_stats_t *st, uint16_t ticks) {
    st->total_pulses++;
    st->sum_ticks += ticks;
    if (ticks < st->min_ticks) st->min_ticks = ticks;
    if (ticks > st->max_ticks) st->max_ticks = ticks;

    uint8_t b;
    if      (ticks <   36u) b = 0u; /* <   10 us */
    else if (ticks <   90u) b = 1u; /* 10..25 us */
    else if (ticks <  179u) b = 2u; /* 25..50 us */
    else if (ticks <  280u) b = 3u; /* 50..78 us (3.58M cliff!) */
    else if (ticks <  559u) b = 4u; /* 78..156 us (1.79M cliff!) */
    else if (ticks < 1278u) b = 5u; /* 156..357 us */
    else if (ticks < 3580u) b = 6u; /* 357..1000 us */
    else                    b = 7u; /* >= 1000 us */

    if (st->buckets[b] != 0xFFFFu) {
        st->buckets[b]++;
    }
    if (ticks >= PA7_SPIKE_THRESH_TICKS) {
        st->recent_spikes[st->spike_idx & (PA7_NUM_RECENT_SPIKES - 1u)] = ticks;
        st->spike_idx++;
    }
}

static void uart0_configure(baud_mode_t mode) {
    if (mode == BAUD_OFF) {
        UCSR0B = 0;
        return;
    }
    uint16_t ubrr = k_ubrr[mode];
    UCSR0B = 0;
    UCSR0A = _BV(U2X0);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); /* 8N1 */
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}

static void uart0_send_at_ping(void) {
    static const char cmd[] PROGMEM = "AT\r\n";
    for (uint8_t i = 0; i < 4u; i++) {
        while (!(UCSR0A & _BV(UDRE0))) {}
        UDR0 = pgm_read_byte(&cmd[i]);
    }
}

/* Convert Timer1 (/8) ticks to tenths of a microsecond:
 *   us_x10 = (ticks * 1000) / 358  (accurate to <0.02% up to 18.3 ms!) */
static uint32_t ticks_to_us10(uint32_t ticks) {
    return (ticks * 1000UL + 179UL) / 358UL;
}

static void print_u32_pad(uint8_t x, uint8_t y, uint32_t v, uint8_t width) {
    char buf[12];
    uint8_t pos = width;
    buf[pos] = '\0';
    do {
        if (pos == 0u) break;
        buf[--pos] = (char)('0' + (v % 10UL));
        v /= 10UL;
    } while (v != 0UL);
    while (pos > 0u) {
        buf[--pos] = ' ';
    }
    PrintRam(x, y, (unsigned char *)buf);
}

static void print_us10(uint8_t x, uint8_t y, uint32_t us10) {
    uint32_t whole = us10 / 10UL;
    uint8_t frac = (uint8_t)(us10 % 10UL);
    print_u32_pad(x, y, whole, 5u);
    PrintChar(x + 5u, y, '.');
    PrintChar(x + 6u, y, (char)('0' + frac));
}

static void draw_static_ui(void) {
    ClearVram();
    Print(1,  0, PSTR("ESP8266 BLOB PA7/GPIO0 TIMING PROBE"));
    Print(0,  1, PSTR("========================================"));
    Print(1,  2, PSTR("POL:         UART:      AUTO:    PA7:"));
    Print(1,  4, PSTR("PULSES:"));
    Print(21, 4, PSTR("STUCK:"));
    Print(1,  5, PSTR("MIN us:"));
    Print(21, 5, PSTR("MAX us:"));
    Print(1,  6, PSTR("AVG us:"));
    Print(1,  8, PSTR("HISTOGRAM (CLIFF: 78u@3.58M 156u@1.79M)"));
    for (uint8_t i = 0; i < PA7_NUM_BUCKETS; i++) {
        PGM_P lbl = (PGM_P)pgm_read_word(&k_bucket_labels[i]);
        Print(1, 9u + i, lbl);
    }
    Print(1, 18, PSTR("RECENT >=50us SPIKES (us):"));
    Print(1, 21, PSTR("UART TX:         RX:"));
    Print(1, 22, PSTR("     FE:        DOR:"));
    Print(0, 24, PSTR("----------------------------------------"));
    Print(1, 25, PSTR("A:1s BURST  B:AUTO  START:RESET  Y:AT"));
    Print(1, 26, PSTR("UP/DN:BAUD  L/R:POLARITY (PA7=HI-Z)"));
}

static void draw_dynamic_ui(baud_mode_t baud, bool active_high, bool auto_run) {
    /* Header status */
    Print(5, 2, active_high ? PSTR("ACT-HI ") : PSTR("ACT-LO "));
    Print(19, 2, (PGM_P)pgm_read_word(&k_baud_names[baud]));
    Print(30, 2, auto_run ? PSTR("ON ") : PSTR("OFF"));
    PrintChar(38, 2, (PINA & _BV(PA7)) ? '1' : '0');

    /* Pulse summary */
    print_u32_pad(9, 4, g_stats.total_pulses, 10u);
    print_u32_pad(28, 4, g_stats.stuck_active_wraps, 6u);

    if (g_stats.total_pulses > 0UL) {
        print_us10(9, 5, ticks_to_us10(g_stats.min_ticks));
        print_us10(29, 5, ticks_to_us10(g_stats.max_ticks));
        uint32_t avg_ticks = g_stats.sum_ticks / g_stats.total_pulses;
        print_us10(9, 6, ticks_to_us10(avg_ticks));
    } else {
        Print(9,  5, PSTR("   ---.-"));
        Print(29, 5, PSTR("   ---.-"));
        Print(9,  6, PSTR("   ---.-"));
    }

    /* 8-bucket histogram + proportional ASCII bar */
    uint16_t max_b = 1u;
    for (uint8_t i = 0; i < PA7_NUM_BUCKETS; i++) {
        if (g_stats.buckets[i] > max_b) max_b = g_stats.buckets[i];
    }
    for (uint8_t i = 0; i < PA7_NUM_BUCKETS; i++) {
        uint16_t cnt = g_stats.buckets[i];
        uint8_t y = 9u + i;
        print_u32_pad(9, y, cnt, 6u);
        uint8_t bar = (uint8_t)(((uint32_t)cnt * 20UL) / max_b);
        if (cnt > 0u && bar == 0u) bar = 1u;
        for (uint8_t c = 0; c < 20u; c++) {
            PrintChar(17u + c, y, (c < bar) ? '#' : '.');
        }
    }

    /* Last 8 spikes >= 50 us (2 rows of 4) */
    for (uint8_t i = 0; i < PA7_NUM_RECENT_SPIKES; i++) {
        uint8_t row = (i < 4u) ? 19u : 20u;
        uint8_t col = 1u + (uint8_t)((i & 3u) * 9u);
        uint16_t t = g_stats.recent_spikes[i];
        if (t != 0u) {
            print_us10(col, row, ticks_to_us10(t));
        } else {
            Print(col, row, PSTR("  ---.- "));
        }
    }

    /* UART counters */
    print_u32_pad(9,  21, g_stats.tx_bytes, 9u);
    print_u32_pad(22, 21, g_stats.rx_bytes, 9u);
    print_u32_pad(9,  22, g_stats.rx_ferr,  6u);
    print_u32_pad(22, 22, g_stats.rx_dor,   6u);
}

int main(void) {
    /* Never drive PA7 — pure high-Z input (3.3 V safe!) */
    DDRA  &= (uint8_t)~_BV(PA7);
    PORTA &= (uint8_t)~_BV(PA7);

    SetFontTable(font);
    draw_static_ui();

    stats_reset();
    baud_mode_t baud = BAUD_OFF;
    bool active_high = false; /* default: active-LOW open-drain GPIO0 */
    bool auto_run = false;
    uint16_t prev_btn = 0u;
    uint8_t auto_div = 0u;

    uart0_configure(baud);
    draw_dynamic_ui(baud, active_high, auto_run);

    while (1) {
        WaitVsync(1);
        uint16_t btn = ReadJoypad(0);
        uint16_t edge = btn & (uint16_t)~prev_btn;
        prev_btn = btn;

        bool do_burst = false;
        uint8_t wraps = 14u; /* ~256 ms */

        if (edge & BTN_START) {
            stats_reset();
        }
        if (edge & BTN_B) {
            auto_run = !auto_run;
            auto_div = 0u;
        }
        if (edge & BTN_UP) {
            baud = (baud_mode_t)((baud + 1u) % BAUD_COUNT);
            uart0_configure(baud);
        }
        if (edge & BTN_DOWN) {
            baud = (baud_mode_t)((baud + BAUD_COUNT - 1u) % BAUD_COUNT);
            uart0_configure(baud);
        }
        if (edge & (BTN_LEFT | BTN_RIGHT)) {
            active_high = !active_high;
        }
        if ((edge & BTN_Y) && baud != BAUD_OFF) {
            uart0_send_at_ping();
        }
        if (edge & BTN_A) {
            do_burst = true;
            wraps = 55u; /* ~1.007 s continuous capture */
        } else if (auto_run) {
            if (++auto_div >= 12u) { /* let screen display cleanly ~200 ms between bursts */
                auto_div = 0u;
                do_burst = true;
                wraps = 14u; /* ~256 ms capture */
            }
        }

        if (do_burst) {
            uint8_t flags = 0u;
            if (active_high) flags |= PA7_FLAG_ACTIVE_HIGH;
            if (baud != BAUD_OFF) flags |= PA7_FLAG_TX_STRESS | PA7_FLAG_RX_DRAIN;
            pa7_capture_burst(&g_stats, wraps, flags);
            WaitVsync(1);
        }

        draw_dynamic_ui(baud, active_high, auto_run);
    }
    return 0;
}
