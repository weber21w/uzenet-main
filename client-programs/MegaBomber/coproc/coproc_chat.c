/* MegaBomber Coprocessor Port 2 PS/2 Keyboard + 1-Line Bottom Chat Bar.
 *
 * - Auto-probes Port 2 Uzebus PS/2 Keyboard (0x02 -> 0xCC) at startup.
 * - Any printable key immediately starts/appends a draft on the 38-col bottom
 *   chat bar (`> ..._`). Backspace edits, Esc cancels, Enter submits.
 * - Submits locally as "<TAG>: <MSG>" (white, 6 s timeout, replaced by newer
 *   messages) and queues for UzeNet v4 OOB room chat when online.
 * - Static AVR SRAM cost: 13 bytes (draft, TX/RX buffers, and 4-char seat tags
 *   live in SPI RAM Bank 1 at 0x1D030..0x1D09F).
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "coproc_chat.h"
#include "coproc_link.h"
#include "coproc_voice.h"
#include "../kernel/defines.h"
#include "../kernel/spiram.h"

extern void MbAdpcmSuspendForSpi(void);
extern void MbAdpcmResumeAfterSpi(void);
extern uint8_t uzenet_active;
extern uint8_t uzenet_network_mask;
extern uint8_t uzenet_local_mask;

#define PS2_CMD_SEND_KEY  0x00u
#define PS2_CMD_SEND_END  0x01u
#define PS2_CMD_DEVICE_ID 0x02u
#define PS2_WAIT_200NS()  __asm__ __volatile__("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS()  __asm__ __volatile__("lpm\n\t")

#define KB_FL_SHIFT  (1u << 0)
#define KB_FL_UP     (1u << 1)
#define KB_FL_EXT    (1u << 2)

#define KEY_ENTER    0x0Du
#define KEY_BKSP     0x08u
#define KEY_ESC      0x1Bu

uint8_t mb_chat_kb_present;
#define kb_present mb_chat_kb_present
static uint8_t kb_flags;
static uint8_t kb_pause;
static uint8_t chat_compose_len; /* 0 = not typing; 1..32 = draft_len + 1 */
static uint16_t chat_timer;
static uint8_t chat_blink;
static uint8_t chat_my_seat;
uint8_t mb_chat_tx_state;    /* 0=idle, 1=need BEGIN, 2=need WRITE */
uint8_t mb_chat_tx_len;
uint8_t mb_chat_tx_off;
static uint8_t chat_rx_len;
static uint8_t chat_prev_dpad;
uint8_t mb_chat_rx_pending;

static const char k_emotes_packed[] PROGMEM = "GG!\0NICE!\0WATCH OUT!\0REMATCH?";

/* Compact uppercase PS/2 Set-2 scancode map (0x0E..0x5D, 80 B PROGMEM). */
static const uint8_t ps2_map[0x50u] PROGMEM = {
    /* 0x0E..0x0F */
    '`', 0,
    /* 0x10..0x1F */
    0, 0, 0, 0, 0, 'Q', '1', 0,  0, 0, 'Z', 'S', 'A', 'W', '2', 0,
    /* 0x20..0x2F */
    0, 'C', 'X', 'D', 'E', '4', '3', 0,  0, ' ', 'V', 'F', 'T', 'R', '5', 0,
    /* 0x30..0x3F */
    0, 'N', 'B', 'H', 'G', 'Y', '6', 0,  0, 0, 'M', 'J', 'U', '7', '8', 0,
    /* 0x40..0x4F */
    0, ',', 'K', 'I', 'O', '0', '9', 0,  0, '.', '/', 'L', ';', 'P', '-', 0,
    /* 0x50..0x5D */
    0, 0, '\'', 0, '[', '=', 0, 0,  0, 0, KEY_ENTER, ']', 0, '\\'
};

static const char ps2_shift_pairs[] PROGMEM =
    "1!2@3#4$5%6^7&8*9(0)-_=+;:'\",<.>/?";

#define chat_spi_read(a, d, n)  MbCoprocSpiXfer((a), (d), (n), 2u)
#define chat_spi_write(a, s, n) MbCoprocSpiXfer((a), (void *)(s), (n), 3u)

static void __attribute__((noinline)) ps2_wait5(void) {
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
}

static void __attribute__((noinline)) ps2_start(void) {
    /* Atomic sbi/cbi on JOYPAD_OUT_PORT: never clobbers PA4 (SPI) or PA7 (NET). */
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    ps2_wait5();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    ps2_wait5();
}

static uint8_t __attribute__((noinline)) ps2_xfer(uint8_t cmd) {
    uint8_t data = 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
        data <<= 1;
        if (cmd & 0x80u) JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
        else             JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        cmd <<= 1;
        PS2_WAIT_100NS();
        if (JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) data |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    }
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    return data;
}

static uint8_t __attribute__((noinline)) to_glyph(uint8_t c) {
    if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
    if (c >= 32u && c <= 95u) return (uint8_t)(c - 32u);
    return 0u;
}

static void chat_clear_line(void) {
    memset(mb_chat_line, 0, MB_CHAT_COLS);
}

static void __attribute__((noinline)) chat_load_glyphs(uint16_t spi_addr, uint8_t pos, uint8_t len) {
    if (!len) return;
    chat_spi_read(spi_addr, mb_chat_line + pos, len);
    for (uint8_t i = 0u; i < len; i++) {
        mb_chat_line[pos + i] = to_glyph(mb_chat_line[pos + i]);
    }
}

static void __attribute__((noinline)) chat_render_compose(void) {
    uint8_t len = (uint8_t)(chat_compose_len - 1u);
    chat_clear_line();
    mb_chat_line[0] = (uint8_t)('>' - 32u);
    chat_load_glyphs(MB_CHAT_SPI_DRAFT, 2u, len);
    mb_chat_line[2u + len] = (uint8_t)('_' - 32u);
    mb_chat_color = MB_CHAT_COLOR_TYPE;
}

static void __attribute__((noinline)) chat_show_from_spi(uint8_t seat, uint16_t spi_addr, uint8_t msg_len) {
    uint8_t tag[4];
    uint8_t pos = 0u;
    if (seat >= 4u) seat = 0u;
    chat_spi_read((uint16_t)(MB_CHAT_SPI_NAMES + (uint16_t)seat * 4u), tag, 4u);
    if (tag[0] < 33u) {
        tag[0] = 'P';
        tag[1] = (uint8_t)('1' + seat);
        tag[2] = 0u;
    }

    chat_clear_line();
    for (uint8_t i = 0u; i < 4u && tag[i]; i++) {
        mb_chat_line[pos++] = to_glyph(tag[i]);
    }
    mb_chat_line[pos++] = (uint8_t)(':' - 32u);
    pos++; /* space */
    if (msg_len > (uint8_t)(MB_CHAT_COLS - pos)) msg_len = (uint8_t)(MB_CHAT_COLS - pos);
    chat_load_glyphs(spi_addr, pos, msg_len);
    mb_chat_color = MB_CHAT_COLOR_MSG;
    chat_timer = MB_CHAT_DISPLAY_FR;
}

static uint8_t is_vowel_or_digit(uint8_t up) {
    return (up >= '0' && up <= '9') ||
           up == 'A' || up == 'E' || up == 'I' || up == 'O' || up == 'U';
}

void MbChatSetSeatName(uint8_t seat, const char *raw_name, uint8_t raw_len) {
    if (seat >= 4u) return;
    uint8_t clean[16];
    uint8_t clen = 0u;
    uint8_t has_up = 0u, has_lo = 0u;
    for (uint8_t i = 0u; i < raw_len && clen < 16u; i++) {
        uint8_t c = (uint8_t)raw_name[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (c >= 'A' && c <= 'Z') has_up = 1u;
            if (c >= 'a' && c <= 'z') has_lo = 1u;
            clean[clen++] = c;
        }
    }
    uint8_t out[4] = {0u, 0u, 0u, 0u};
    uint8_t n = 0u;
    if (clen == 0u) {
        out[0] = 'P'; out[1] = (uint8_t)('1' + seat);
    } else if (clen <= 4u || !(has_up && has_lo)) {
        for (uint8_t i = 0u; i < clen && n < 4u; i++) {
            uint8_t c = clean[i];
            if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
            out[n++] = c;
        }
    } else {
        /* Mixed-case compression (e.g. "D3thAdd3r" -> "DADR"):
         * Take char 0 + internal uppercase word starts, then fill remaining
         * slots with non-duplicate consonants starting after the last capital. */
        uint8_t last_cap = 0u;
        uint8_t used_mask = 0u;
        for (uint8_t i = 0u; i < clen && n < 4u; i++) {
            if (i == 0u || (clean[i] >= 'A' && clean[i] <= 'Z')) {
                uint8_t c = clean[i];
                if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
                out[n++] = c;
                if (i < 8u) used_mask |= (uint8_t)(1u << i);
                last_cap = i;
            }
        }
        /* Fill from last word's consonants first, then earlier consonants. */
        for (uint8_t pass = 0u; pass < 2u && n < 4u; pass++) {
            uint8_t start = (pass == 0u) ? (uint8_t)(last_cap + 1u) : 1u;
            uint8_t end = (pass == 0u) ? clen : last_cap;
            for (uint8_t i = start; i < end && n < 4u; i++) {
                if (i < 8u && (used_mask & (1u << i))) continue;
                uint8_t c = clean[i];
                if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
                if (is_vowel_or_digit(c)) continue;
                if (n && out[n - 1u] == c) continue;
                out[n++] = c;
            }
        }
        /* Final fallback if still < 4 chars: append any remaining letters/digits. */
        for (uint8_t i = 1u; i < clen && n < 4u; i++) {
            if (i < 8u && (used_mask & (1u << i))) continue;
            uint8_t c = clean[i];
            if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
            if (n && out[n - 1u] == c) continue;
            out[n++] = c;
        }
    }
    chat_spi_write((uint16_t)(MB_CHAT_SPI_NAMES + (uint16_t)seat * 4u), out, 4u);
}

void MbChatSetLocalSeat(uint8_t seat) {
    chat_my_seat = (seat < 4u) ? seat : 0u;
}

static void __attribute__((noinline)) ps2_idle(void) {
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
}

void MbChatInit(void) {
    /* Module .bss vars are zeroed by CRT0; only resident NOLOAD mb_chat_color
     * needs an explicit reset across map swaps. */
    mb_chat_color = 0u;
    chat_clear_line();

    ps2_idle();
    ps2_start();
    (void)ps2_xfer(PS2_CMD_DEVICE_ID);
    ps2_wait5();
    uint8_t id = ps2_xfer(PS2_CMD_SEND_END);
    ps2_idle();

    if (id == 0xCCu) {
        kb_present = 1u;
    }

    if (!uzenet_active) {
        uint8_t z = 0u;
        chat_spi_write(MB_CHAT_SPI_NAMES, &z, 1u);
    } else {
        uint8_t seat = 0u, lm = uzenet_local_mask;
        while (lm > 1u) { lm >>= 1; seat++; }
        chat_my_seat = (seat < 4u) ? seat : 0u;
    }
}

static uint8_t ps2_decode(uint8_t sc) {
    if (!sc) return 0u;
    if (kb_pause) { kb_pause--; return 0u; }
    if (sc == 0xE0u) { kb_flags |= KB_FL_EXT; return 0u; }
    if (sc == 0xE1u) { kb_pause = 7u; return 0u; }
    if (sc == 0xF0u) { kb_flags |= KB_FL_UP; return 0u; }

    uint8_t is_up = (uint8_t)(kb_flags & KB_FL_UP);
    uint8_t is_ext = (uint8_t)(kb_flags & KB_FL_EXT);
    kb_flags &= (uint8_t)~(KB_FL_UP | KB_FL_EXT);

    if (!is_ext && (sc == 0x12u || sc == 0x59u)) {
        if (is_up) kb_flags &= (uint8_t)~KB_FL_SHIFT;
        else       kb_flags |= KB_FL_SHIFT;
        return 0u;
    }
    if (is_up) return 0u;
    if (is_ext) {
        if (sc == 0x5Au) return KEY_ENTER;
        if (sc == 0x4Au) return '/';
        return 0u;
    }
    if (sc == 0x66u) return KEY_BKSP;
    if (sc == 0x76u) return KEY_ESC;
    if (sc < 0x0Eu || sc > 0x5Du) return 0u;
    uint8_t ch = pgm_read_byte(&ps2_map[sc - 0x0Eu]);
    if (!ch) return 0u;
    if (kb_flags & KB_FL_SHIFT) {
        for (uint8_t i = 0u; ; i += 2u) {
            uint8_t u = pgm_read_byte(&ps2_shift_pairs[i]);
            if (!u) break;
            if (u == ch) {
                ch = pgm_read_byte(&ps2_shift_pairs[i + 1u]);
                break;
            }
        }
    }
    return ch;
}

static void __attribute__((noinline)) chat_cancel(void) {
    chat_compose_len = 0u;
    chat_timer = 0u;
    mb_chat_color = 0u;
}

static void __attribute__((noinline)) chat_submit_draft(uint8_t len) {
    chat_compose_len = 0u;
    chat_show_from_spi(chat_my_seat, MB_CHAT_SPI_DRAFT, len);
    if (uzenet_active && (uzenet_network_mask & (uint8_t)~uzenet_local_mask) &&
        mb_chat_tx_state == 0u) {
        uint8_t tmp[MB_CHAT_MAX_MSG];
        chat_spi_read(MB_CHAT_SPI_DRAFT, tmp, len);
        chat_spi_write(MB_CHAT_SPI_TXBUF, tmp, len);
        mb_chat_tx_len = len;
        mb_chat_tx_off = 0u;
        mb_chat_tx_state = 1u;
    }
}

static void __attribute__((noinline)) chat_handle_key(uint8_t ch) {
    if (!ch) return;
    if (ch == KEY_ESC) {
        if (chat_compose_len) chat_cancel();
        return;
    }
    if (ch == KEY_ENTER) {
        if (chat_compose_len > 1u) {
            uint8_t len = (uint8_t)(chat_compose_len - 1u);
            while (len) {
                uint8_t last = 0u;
                chat_spi_read((uint16_t)(MB_CHAT_SPI_DRAFT + len - 1u), &last, 1u);
                if (last != ' ') break;
                len--;
            }
            if (len) chat_submit_draft(len);
            else     chat_cancel();
        }
        return;
    }
    if (ch == KEY_BKSP) {
        if (chat_compose_len > 1u) {
            if (--chat_compose_len == 1u) {
                chat_cancel();
            } else {
                goto redraw_compose;
            }
        }
        return;
    }
    /* Printable key (0x20..0x5F; require non-space to open compose) */
    if (ch >= 32u && ch <= 95u) {
        if (chat_compose_len == 0u) {
            if (ch == ' ') return;
            chat_compose_len = 1u;
        }
        uint8_t len = (uint8_t)(chat_compose_len - 1u);
        if (len < MB_CHAT_MAX_MSG) {
            chat_spi_write((uint16_t)(MB_CHAT_SPI_DRAFT + len), &ch, 1u);
            chat_compose_len++;
redraw_compose:
            chat_timer = MB_CHAT_COMPOSE_FR;
            chat_blink = 0u;
            chat_render_compose();
        }
    }
}

static const char *__attribute__((noinline)) chat_pick_packed(const char *p, uint8_t idx) {
    while (idx--) { while (pgm_read_byte(p++)) { } }
    return p;
}

void __attribute__((noinline)) MbChatShowBanner(const char *pstr) {
    if (chat_compose_len) return;
    chat_clear_line();
    uint8_t i = 0u, c;
    while (i < MB_CHAT_COLS && (c = pgm_read_byte(pstr++)) != 0u) {
        mb_chat_line[i++] = to_glyph(c);
    }
    mb_chat_color = MB_CHAT_COLOR_TYPE;
    chat_timer = 180u;
}

void MbChatShowBannerIdx(const char *packed, uint8_t idx) {
    MbChatShowBanner(chat_pick_packed(packed, idx));
}

void __attribute__((noinline)) MbChatQuickSend(uint8_t emote_idx) {
    if (emote_idx >= 4u) return;
    const char *p = chat_pick_packed(k_emotes_packed, emote_idx);
    uint8_t buf[12], len = 0u, c;
    while (len < 12u && (c = pgm_read_byte(p++)) != 0u) buf[len++] = c;
    if (!len) return;
    chat_spi_write(MB_CHAT_SPI_DRAFT, buf, len);
    chat_submit_draft(len);
}

void __attribute__((noinline)) MbChatService(void) {
    /* Quick-chat emotes: hold SELECT + tap D-pad (UP=GG!, DOWN=NICE!,
     * LEFT=WATCH OUT!, RIGHT=REMATCH?). Works without a PS/2 keyboard! */
    uint8_t dp = (uint8_t)(mb_p1_extra & 0xF0u);
    if (mb_p1_extra & MB_P1_EXTRA_SELECT) {
        uint8_t edge = (uint8_t)(dp & (uint8_t)~chat_prev_dpad);
        if (edge) {
            uint8_t em = (edge & 0x10u) ? 0u : (edge & 0x20u) ? 1u : (edge & 0x40u) ? 2u : 3u;
            MbChatQuickSend(em);
            mb_select_emote_used = 1u;
        }
    }
    chat_prev_dpad = dp;

    if (kb_present) {
        /* Poll up to 4 scancodes per frame from Port 2 Uzebus PS/2 dongle.
         * Matches UNOS uos_ps2.c & cuzebox-ex: first byte after start clocks out
         * the next scancode while sending KBD_SEND_END (0x01) to end session. */
        for (uint8_t i = 0u; i < 4u; i++) {
            ps2_start();
            uint8_t sc = ps2_xfer(PS2_CMD_SEND_END);
            ps2_idle();
            if (sc == 0u || sc == 0xFFu) break;
            uint8_t ch = ps2_decode(sc);
            if (ch) chat_handle_key(ch);
        }
    }

    if (chat_timer) {
        if (--chat_timer == 0u) {
            chat_compose_len = 0u;
            mb_chat_color = 0u;
        } else if (chat_compose_len) {
            mb_chat_line[1u + chat_compose_len] = (++chat_blink & 16u) ? 0u : (uint8_t)('_' - 32u);
        }
    }
}

void MbChatRxChunk(uint8_t src_mask, uint8_t total, uint8_t offset,
                   const uint8_t *data, uint8_t n) {
    if (!total || total > MB_CHAT_MAX_MSG || offset > total) {
        chat_rx_len = 0u;
        return;
    }
    uint8_t take = n;
    if ((uint16_t)offset + take > MB_CHAT_MAX_MSG) {
        take = (uint8_t)(MB_CHAT_MAX_MSG - offset);
    }
    if (take) {
        chat_spi_write((uint16_t)(MB_CHAT_SPI_RXBUF + offset), data, take);
    }
    chat_rx_len = (uint8_t)(offset + take);
    if ((uint16_t)offset + n >= total) {
        uint8_t mlen = (chat_rx_len <= MB_CHAT_MAX_MSG) ? chat_rx_len : MB_CHAT_MAX_MSG;
        uint8_t seat = 0u;
        while (seat < 3u && !(src_mask & (1u << seat))) seat++;
        /* Never interrupt active local typing; otherwise display immediately! */
        if (!chat_compose_len) {
            chat_show_from_spi(seat, MB_CHAT_SPI_RXBUF, mlen);
        }
        chat_rx_len = 0u;
    }
}
