#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "uos_input.h"
#if UOS_COPROC
#include "uos_ps2.h"
#endif

extern u8 joypadsConnectionStatus;
#ifdef __AVR__
extern volatile uint8_t sync_pulse;
#endif

/* Hyperkin Optical SNES Mouse & Nintendo OEM SNES Mouse safe minimum timings
 * paced by lock-free 8-bit (TCNT1 >> 4) ticks (16 AVR cycles = 0.559 us/tick at
 * 28.636360 MHz, 0..113 per HSync line, zero cli()). Arming (N + 1) ticks and
 * ignoring the partial wrap remainder guarantees strictly >= N * 0.559 us:
 *   - LATCH HIGH:        30 ticks -> >= 16.2 us (spec >= 12 us)
 *   - LATCH LOW -> CLK0: 30 ticks -> >= 16.2 us (spec >= 12 us)
 *   - CLK LOW width:     12 ticks -> >=  6.1 us (spec >= 4..6 us)
 *   - CLK HIGH width:    13 ticks -> >=  6.7 us (>= 12.8 us/bit, >1.6x Hyperkin 7.92 us min)
 *   - Byte 0 -> Byte 1:  30 ticks -> >= 16.2 us
 *   - Word 0 -> Word 1:  58 ticks -> >= 31.8 us (>2.0x Hyperkin 15.64 us motion-prep min)
 *   - Byte 2 -> Byte 3:  44 ticks -> >= 24.0 us (dy -> dx Hyperkin settle)
 * Total 32-bit span ~520 us (finishes inside VSync so Top+Bottom Border stay free!). */
#define IN_TK_LATCH_HI   28u
#define IN_TK_LATCH_LO   28u
#define IN_TK_CLK_LO     13u
#define IN_TK_CLK_HI     14u
#define IN_TK_BYTE01     28u
#define IN_TK_WORD01     50u
#define IN_TK_BYTE23     44u

enum {
    IN_IDLE     = 0u,
    IN_LATCH_HI = 1u,
    IN_LATCH_LO = 2u,
    IN_CLK_LO   = 3u,
    IN_CLK_HI   = 4u,
    IN_DONE     = 5u
};

static uint16_t raw_word[2];
static uint8_t  raw_xy[4]; /* [0]=dy0, [1]=dx0, [2]=dy1, [3]=dx1 */
static uint8_t  in_phase;
static uint8_t  in_bit;

#ifdef __AVR__
static uint8_t in_last_tk;
static uint8_t in_ticks;

/* Lock-free atomic read of (TCNT1 >> 4) (retries if HSync ISR fires mid-read; zero cli()).
 * Reading TCNT1L latches TCNT1H into hardware TEMP; swap+mask compiles to 5 insns. */
static uint8_t in_read_tk(void) __attribute__((noinline));
static uint8_t in_read_tk(void) {
    uint8_t p, lo, hi;
    do {
        p  = sync_pulse;
        lo = TCNT1L;
        hi = TCNT1H;
    } while (p != sync_pulse);
    return (uint8_t)((lo >> 4) | (uint8_t)(hi << 4));
}

static void in_arm(uint8_t ticks) {
    in_last_tk = in_read_tk();
    in_ticks   = ticks;
}
#else
static void in_arm(uint8_t ticks) { (void)ticks; }
#endif

static uint8_t  joy_hold;
static uint8_t  old_buttons;
static uint16_t old_raw;
static uint8_t  startup_guard;
static uint8_t  system_armed;
static uint8_t  mouse_seen_mask;
static uint8_t  mouse_miss_cnt[2];

#if UOS_COPROC
static int8_t decode_mouse_axis(uint8_t raw_byte) {
    int8_t mag = (int8_t)(raw_byte & 0x7Fu);
    return (raw_byte & 0x80u) ? (int8_t)(-mag) : mag;
}

static uint8_t mouse_sig_kind(uint16_t w) __attribute__((noinline));
static uint8_t mouse_sig_kind(uint16_t w) {
    if (w == 0xFFFFu) return 0u;
    if ((w & 0xF000u) == 0x8000u) return 1u;
    if ((w & 0xC000u) == 0xC000u) return 2u;
    return 0u;
}
#endif

void UosInputBegin(void) __attribute__((noinline));
void UosInputBegin(void) {
    if (in_phase != IN_IDLE) return;
    uint8_t pin = JOYPAD_IN_PORT;
    uint8_t conn = 0u;
    if (!(pin & _BV(JOYPAD_DATA1_PIN))) conn |= 1u;
    if (!(pin & _BV(JOYPAD_DATA2_PIN))) conn |= 2u;
    joypadsConnectionStatus = conn;

    raw_word[0] = raw_word[1] = 0u;
    in_bit = 0u;

    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    in_phase = IN_LATCH_HI;
    in_arm(IN_TK_LATCH_HI);
}

void UosInputStep(void) __attribute__((noinline));
void UosInputStep(void) {
    if (in_phase == IN_IDLE || in_phase == IN_DONE) return;
#ifdef __AVR__
    if (in_ticks) {
        uint8_t tk = in_read_tk();
        uint8_t d = (tk >= in_last_tk) ? (uint8_t)(tk - in_last_tk) : tk;
        in_last_tk = tk;
        in_ticks = (d >= in_ticks) ? 0u : (uint8_t)(in_ticks - d);
        if (in_ticks) return;
    }
#endif
    uint8_t tk;
    if (in_phase == IN_LATCH_HI) {
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        in_phase = IN_LATCH_LO;
        tk = IN_TK_LATCH_LO;
    } else if (in_phase != IN_CLK_LO) {
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        in_phase = IN_CLK_LO;
        tk = IN_TK_CLK_LO;
    } else {
        uint8_t pin = JOYPAD_IN_PORT;
        if (in_bit < 16u) {
            raw_word[0] >>= 1;
            raw_word[1] >>= 1;
            if (!(pin & _BV(JOYPAD_DATA1_PIN))) raw_word[0] |= 0x8000u;
            if (!(pin & _BV(JOYPAD_DATA2_PIN))) raw_word[1] |= 0x8000u;
        } else {
            uint8_t b = (uint8_t)(in_bit >= 24u);
            raw_xy[b] <<= 1;
            raw_xy[2u + b] <<= 1;
            if (!(pin & _BV(JOYPAD_DATA1_PIN))) raw_xy[b] |= 1u;
            if (!(pin & _BV(JOYPAD_DATA2_PIN))) raw_xy[2u + b] |= 1u;
        }
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        in_bit++;

        if (in_bit == 32u) { in_phase = IN_DONE; return; }
        tk = IN_TK_CLK_HI;
        if (in_bit == 16u) {
#if UOS_COPROC
            if (!mouse_sig_kind(raw_word[0]) && !mouse_sig_kind(raw_word[1])) {
                in_phase = IN_DONE; return;
            }
            tk = IN_TK_WORD01;
#else
            in_phase = IN_DONE; return;
#endif
        } else if (in_bit == 8u)  tk = IN_TK_BYTE01;
        else if (in_bit == 24u)   tk = IN_TK_BYTE23;
        in_phase = IN_CLK_HI;
    }
    in_arm(tk);
}

void UosInputInit(void) {
    startup_guard = 2u;
#if UOS_COPROC
    (void)UosPs2Init();
#endif
}

static void add_joypad(uint16_t pad, UosPointerInput *out, uint8_t allow_system) {
    uint16_t dirs = (uint16_t)(pad & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN));
    int16_t step;
    if (dirs) { if (joy_hold < 255u) ++joy_hold; }
    else joy_hold = 0u;
    step = (joy_hold < 12u) ? 1 : ((joy_hold < 30u) ? 2 : 4);

    if (pad & BTN_LEFT)  out->dx = (int16_t)(out->dx - step);
    if (pad & BTN_RIGHT) out->dx = (int16_t)(out->dx + step);
    if (pad & BTN_UP)    out->dy = (int16_t)(out->dy - step);
    if (pad & BTN_DOWN)  out->dy = (int16_t)(out->dy + step);

    if (pad & BTN_A) out->buttons |= UOS_POINTER_PRIMARY;
    if (pad & BTN_B) out->buttons |= UOS_POINTER_SECONDARY;
    if (allow_system && (pad & (BTN_START | BTN_SELECT)) == (BTN_START | BTN_SELECT))
        out->buttons |= UOS_POINTER_SYSTEM;
    if (pad) out->source = UOS_INPUT_JOYPAD;
}

uint8_t UosInputReady(void) {
    UosInputStep();
    return (uint8_t)(in_phase == IN_DONE);
}

void UosInputPoll(UosPointerInput *out) __attribute__((noinline, noclone));
void UosInputPoll(UosPointerInput *out) {
    uint16_t pad = 0u;
    if (!out) return;
    memset(out, 0, sizeof(*out));

    if (in_phase == IN_IDLE) UosInputBegin();
    while (in_phase != IN_DONE) UosInputStep();
    in_phase = IN_IDLE;

#if UOS_COPROC
    if (UosPs2Present() && !mouse_sig_kind(raw_word[1])) {
        raw_word[1] = 0u;
    }
    for (uint8_t p = 0u; p < 2u; p++) {
        uint16_t w = raw_word[p];
        uint8_t m = mouse_sig_kind(w);
        uint8_t bit = (uint8_t)(1u << p);
        if (m) {
            mouse_seen_mask |= bit;
            mouse_miss_cnt[p] = 0u;
            out->dx = (int16_t)(out->dx + decode_mouse_axis(raw_xy[(p << 1) + 1u]));
            out->dy = (int16_t)(out->dy + decode_mouse_axis(raw_xy[p << 1]));
            if (w & (m == 1u ? BTN_MOUSE_LEFT : 0x1000u))  out->buttons |= UOS_POINTER_PRIMARY;
            if (w & (m == 1u ? BTN_MOUSE_RIGHT : 0x2000u)) out->buttons |= UOS_POINTER_SECONDARY;
            out->source = 2u;
            pad |= (uint16_t)(w & (m == 1u ? 0x00FFu : 0x0FFFu));
        } else {
            if (mouse_seen_mask & bit) {
                if (++mouse_miss_cnt[p] < 4u) continue;
                mouse_seen_mask &= (uint8_t)~bit;
                mouse_miss_cnt[p] = 0u;
            }
            if (w != 0xFFFFu) pad |= (uint16_t)(w & 0x0FFFu);
        }
    }
    {
        uint8_t prev_src = out->source;
        out->raw = pad;
        add_joypad(pad, out, 1u);
        if (prev_src == 2u) out->source = 2u;
    }
    if (UosPs2Present() && !(out->source == 2u && (out->dx != 0 || out->dy != 0))
#ifdef __AVR__
        && (sync_pulse <= 12u || sync_pulse >= 234u)
#endif
    ) {
        out->key = UosPs2PollKey();
    }
#else
    pad = raw_word[0] ? raw_word[0] : raw_word[1];
    out->raw = pad;
    add_joypad(pad, out, 1u);
#endif

    if (startup_guard) {
        --startup_guard;
        out->dx = out->dy = 0;
        out->buttons = 0u;
        out->raw = 0u;
    } else {
        if (!(out->buttons & UOS_POINTER_SYSTEM)) system_armed = 1u;
        else if (!system_armed) out->buttons &= (uint8_t)~UOS_POINTER_SYSTEM;
    }

    out->pressed = (uint8_t)(out->buttons & (uint8_t)~old_buttons);
    out->raw_pressed = (uint16_t)(out->raw & (uint16_t)~old_raw);
    old_buttons = out->buttons;
    old_raw = out->raw;
}
