#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "lolo_types.h"
#include "lolo_coproc.h"
#include "lolo_audio.h"
#include "lolo_render.h"
#include "un_minimal.h"

/* =========================================================================
 * Online 2P Co-op (UzeNet v4 PA7 Lockstep) + Port 2 Uzebox Keyboard Chat
 * + UzeMic Asymmetric 3,933 Hz Voice Client (ADPCM4 UL / Signed PCM8 DL)
 *
 * Workspace Overlay (0 B lost from Mode 74's 48 RAM tiles!):
 *   - Page 0x0E (0x0E00..0x0EFF, idle while g_audio_coproc_mode == 0):
 *       0x0E00..0x0E3F : NET_RX_RING    (64 B HSYNC UART0 RX ring)
 *       0x0E40..0x0E7F : NET_TX_RING    (64 B HSYNC UART0 TX ring)
 *       0x0E80..0x0EBF : VOICE_PCM_RING (64 B 3,933 Hz signed PCM8 ring)
 *       0x0EC0..0x0EE9 : UnMinimal      (42 B UzeNet v4 PA7 transport)
 *       0x0EEA..0x0EFF : CHAT_TX_BUF    (22 B local compose / TX message)
 *   - 0x07B0..0x07CF (32 B shared with CoprocVoiceShadow[3]):
 *       0x07B0..0x07C9 : NET_REQ        (26 B UnMinimal request buffer)
 * ========================================================================= */

#define NET_RX_RING     ((volatile uint8_t *)NET_RX_RING_OFF)
#define NET_TX_RING     ((volatile uint8_t *)NET_TX_RING_OFF)
#define VOICE_PCM_RING  ((volatile int8_t  *)VOICE_PCM_RING_OFF)
#define NET_SER         ((UnMinimal        *)NET_SERIAL_OFF)
#define CHAT_TX_BUF     ((char             *)CHAT_TX_BUF_OFF)
#define NET_REQ         ((uint8_t          *)NET_SHARED_32B_OFF)

/* UzeNet Coprocessor Voice opcodes & constants */
#define CP_CMD_VOICE_OPEN       0x70u
#define CP_CMD_VOICE_CLOSE      0x71u
#define CP_CMD_VOICE_TICK       0x74u
#define CP_RSP_VOICE_STATUS     0xE1u
#define CP_RSP_VOICE_TICK       0xE2u

/* UzeMic UBus protocol constants */
#define UMIC_CMD_PROBE          0xA0u
#define UMIC_CMD_READ           0xA1u
#define UMIC_CMD_CONFIG         0xA2u
#define UMIC_CMD_END            0xAFu
#define UMIC_DEV_ID             0x4Du
#define UMIC_CFG_3933_RST       0x21u /* UZEMIC_CFG_RATE_3933 | UZEMIC_CFG_RESET_BUF */

/* Uzebox Keyboard UBus protocol constants */
#define KBD_CMD_KEY             0x00u
#define KBD_CMD_END             0x01u
#define KBD_CMD_DEVID           0x02u

/* UBus PORTA masks (ALWAYS preserve PA7 open-drain flow control & other PORTA bits!) */
#define UBUS_P1_DATA            (1u << PA0)
#define UBUS_P2_DATA            (1u << PA1)
#define UBUS_LATCH              (1u << PA2)
#define UBUS_CLK                (1u << PA3)

enum {
    NET_PH_OFF = 0,
    NET_PH_ENTER,
    NET_PH_START,
    NET_PH_ROOM,
    NET_PH_WAIT,
    NET_PH_RUN,
    NET_PH_FAIL
};

/* Compact global state (~39 bytes .bss total; g_net_active & g_net_seat defined in main.c!) */
static uint8_t  g_net_phase        = NET_PH_OFF;
static uint8_t  g_net_err          = 0;
static uint8_t  g_net_pause_owner  = 0;
static uint8_t  g_mic_port         = 0xFFu;/* 0=P1(PA0), 1=P2(PA1), 0xFF=none */
static uint8_t  g_kbd_ok           = 0;
static uint8_t  g_kbd_flags        = 0;    /* bit 0=break(0xF0), bit 1=ext(0xE0), bit 2=shift */
static uint8_t  g_chat_tx_len      = 0;
static uint8_t  g_chat_tx_pos      = 0;
static uint8_t  g_chat_state       = 0;    /* bit 0=composing, bit 1=sending, bit 2=row25_dirty */
static uint8_t  g_chat_rx_len      = 0;
static uint16_t g_chat_disp_timer  = 0;
static uint16_t g_net_req_at       = 0;
static char     g_chat_rx[22];

#define CHAT_ST_COMP   0x01u
#define CHAT_ST_SEND   0x02u
#define CHAT_ST_DIRTY  0x04u

/* UzeNet v4 START config: 2-player lockstep, 2 bytes/player (byte0=pad, byte1=chat), auto-delay<=4 */
static const uint8_t NetStartCfg[25] PROGMEM = {
    0, 0, UM_START,
    'A', 'D', 'V', 'L', 'O', 'L', 'O', '1',
    1, 0, 0, 1,
    0, 0, 0, 0,
    1, 2, 0xC2u, (uint8_t)(UM_AUTO_DELAY | 4u), 0, 0
};

/* Compact PS/2 Set-2 unshifted map (scancodes 0x15..0x5A -> 70 B Flash!). */
static const uint8_t KbdScanMap[0x46u] PROGMEM = {
    /* 15 */ 'Q', '1',  0,   0,   0,  'Z', 'S', 'A', 'W', '2',  0,
    /* 20 */  0,  'C', 'X', 'D', 'E', '4', '3',  0,   0,  ' ', 'V', 'F', 'T', 'R', '5',  0,
    /* 30 */  0,  'N', 'B', 'H', 'G', 'Y', '6',  0,   0,   0,  'M', 'J', 'U', '7', '8',  0,
    /* 40 */  0,   0,  'K', 'I', 'O', '0', '9',  0,   0,  '.', '/', 'L', ':', 'P', '-',  0,
    /* 50 */  0,   0,   0,   0,   0,  '+',  0,   0,   0,   0,  0x0Du
};

/* =========================================================================
 * UART0 Ring Helpers (bonded to HSYNC ISR in lolo_audio_inline.S)
 * ========================================================================= */
static inline uint16_t Net_NowMs(void) {
    return (uint16_t)(GetVsyncCounter() * 17u);
}

static uint8_t Net_RxUsed(void) {
    return (uint8_t)((NetRxWr - NetRxRd) & 0x3Fu);
}

static uint8_t Net_RxFree(void) {
    return (uint8_t)(63u - Net_RxUsed());
}

static bool Net_RxPop(uint8_t *out) {
    uint8_t rd = NetRxRd;
    if (rd == NetRxWr) return false;
    *out = NET_RX_RING[rd];
    NetRxRd = (uint8_t)((rd + 1u) & 0x3Fu);
    return true;
}

static uint8_t Net_TxFree(void) {
    uint8_t used = (uint8_t)((NetTxWr - NetTxRd) & 0x3Fu);
    return (uint8_t)(63u - used);
}

/* Required board hook for un_minimal_avr.S (non-blocking TX ring write) */
uint8_t um_write(uint8_t byte) {
    uint8_t wr = NetTxWr;
    uint8_t next = (uint8_t)(0x40u | ((wr + 1u) & 0x3Fu));
    if (next == NetTxRd) return 0u;
    NET_TX_RING[wr & 0x3Fu] = byte;
    asm volatile("" ::: "memory");
    NetTxWr = next;
    return 1u;
}

static void __attribute__((noinline)) Net_TxPush(const uint8_t *buf, uint8_t n, bool from_pgm) {
    for (uint8_t i = 0; i < n; i++) {
        uint8_t b = from_pgm ? pgm_read_byte(&buf[i]) : buf[i];
        while (!um_write(b)) { /* HSYNC ISR drains NET_TX_RING at 11,520 B/s */ }
    }
}

/* =========================================================================
 * Row-25 Live Chat Bar & Port 2 Uzebox Keyboard + Dual-Port UzeMic UBus
 * ========================================================================= */
static void __attribute__((noinline)) Chat_RestoreBottomBorder(void) {
    g_tdesc[25] = DESC_BORDER;
    for (uint8_t x = 0; x < M74_VRAM_W; x += 2u) {
        SetBgTile(x,      25u, BG_BORDER + 1u);
        SetBgTile((uint8_t)(x + 1u), 25u, BG_BORDER + 2u);
    }
}

static void Chat_ShowBanner(uint8_t seat_idx, const char *msg, uint8_t len) {
    g_tdesc[25] = DESC_UI;
    SetBgTile(0u, 25u, (uint8_t)(UI_FONT + 1u + seat_idx));
    SetBgTile(1u, 25u, CharToUiTile(':'));
    for (uint8_t i = 0; i < 22u; i++) {
        SetBgTile((uint8_t)(2u + i), 25u, (i < len) ? CharToUiTile(msg[i]) : UI_BLACK);
    }
    g_chat_disp_timer = 360u;
}

static void Chat_DrawCompose(void) {
    g_tdesc[25] = DESC_UI;
    SetBgTile(0u, 25u, CharToUiTile('>'));
    for (uint8_t i = 0; i < 23u; i++) {
        uint8_t tile = UI_BLACK;
        if (i < g_chat_tx_len)                           tile = CharToUiTile(CHAT_TX_BUF[i]);
        else if (i == g_chat_tx_len && (g_frame & 16u))  tile = CharToUiTile('-');
        SetBgTile((uint8_t)(1u + i), 25u, tile);
    }
}

static void Chat_HandleChar(uint8_t c) {
    if (c == 0x1Bu) { /* ESC: cancel compose */
        if (g_chat_state & CHAT_ST_COMP) {
            g_chat_state &= (uint8_t)~CHAT_ST_COMP;
            g_chat_tx_len = 0;
            g_chat_disp_timer = 0;
            Chat_RestoreBottomBorder();
        }
        return;
    }
    if (c == 0x08u) { /* BACKSPACE */
        if (g_chat_state & CHAT_ST_COMP) {
            if (g_chat_tx_len > 0u) {
                g_chat_tx_len--;
                g_chat_state |= CHAT_ST_DIRTY;
            } else {
                g_chat_state &= (uint8_t)~CHAT_ST_COMP;
                g_chat_disp_timer = 0;
                Chat_RestoreBottomBorder();
            }
        }
        return;
    }
    if (c == 0x0Du) { /* ENTER */
        if (g_chat_state & CHAT_ST_SEND) return;
        if (!(g_chat_state & CHAT_ST_COMP)) {
            g_chat_tx_len = 0;
            g_chat_state |= (CHAT_ST_COMP | CHAT_ST_DIRTY);
        } else if (g_chat_tx_len > 0u) {
            g_chat_state &= (uint8_t)~CHAT_ST_COMP;
            g_chat_state |= CHAT_ST_SEND;
            g_chat_tx_pos = 0;
            Chat_ShowBanner(g_net_seat, CHAT_TX_BUF, g_chat_tx_len);
        } else {
            g_chat_state &= (uint8_t)~CHAT_ST_COMP;
            Chat_RestoreBottomBorder();
        }
        return;
    }
    if (c >= 0x20u && c <= 0x7Eu) {
        if (g_chat_state & CHAT_ST_SEND) return;
        if (!(g_chat_state & CHAT_ST_COMP)) {
            g_chat_tx_len = 0;
            g_chat_state |= CHAT_ST_COMP;
        }
        if (g_chat_tx_len < 21u) {
            CHAT_TX_BUF[g_chat_tx_len++] = (char)c;
            g_chat_state |= CHAT_ST_DIRTY;
        }
    }
}

static void __attribute__((noinline)) Kbd_DecodeByte(uint8_t sc) {
    if (sc == 0u || sc == 0xFFu) return;
    if (sc == 0xE0u) { g_kbd_flags |= 0x02u; return; }
    if (sc == 0xF0u) { g_kbd_flags |= 0x01u; return; }
    if (g_kbd_flags & 0x01u) {
        g_kbd_flags &= (uint8_t)~0x03u;
        if (sc == 0x12u || sc == 0x59u) g_kbd_flags &= (uint8_t)~0x04u;
        return;
    }
    if (g_kbd_flags & 0x02u) {
        g_kbd_flags &= (uint8_t)~0x02u;
        if (sc == 0x5Au) Chat_HandleChar(0x0Du);
        return;
    }
    if (sc == 0x12u || sc == 0x59u) { g_kbd_flags |= 0x04u; return; }
    uint8_t ch = 0u;
    if (sc == 0x66u)                    ch = 0x08u;
    else if (sc == 0x76u)               ch = 0x1Bu;
    else if (sc >= 0x15u && sc < 0x5Bu) ch = pgm_read_byte(&KbdScanMap[sc - 0x15u]);
    if (g_kbd_flags & 0x04u) {
        if (sc == 0x16u)      ch = '!';
        else if (sc == 0x4Cu) ch = ':';
        else if (sc == 0x55u) ch = '+';
        else if (sc == 0x49u) ch = '>';
    }
    if (ch != 0u) Chat_HandleChar(ch);
}

/* Safe UBus bit-bang (preserves PA7 UzeNet flow control & all non-CLK/LATCH bits!) */
static void __attribute__((noinline)) UBus_Delay2us(void) {
    for (uint8_t i = 0; i < 14u; i++) asm volatile("nop");
}

static void __attribute__((noinline)) UBus_Start(void) {
    uint8_t base = (uint8_t)(PORTA & (uint8_t)~(UBUS_CLK | UBUS_LATCH));
    PORTA = (uint8_t)(base | UBUS_CLK);   UBus_Delay2us();
    PORTA = (uint8_t)(base | UBUS_LATCH); UBus_Delay2us();
    PORTA = (uint8_t)(base | UBUS_CLK);   UBus_Delay2us();
}

static void __attribute__((noinline)) UBus_Idle(void) {
    uint8_t base = (uint8_t)(PORTA & (uint8_t)~(UBUS_CLK | UBUS_LATCH));
    PORTA = (uint8_t)(base | UBUS_CLK);
}

/* Simultaneous 8-bit UBus transfer reading BOTH Port 1 (PA0) and Port 2 (PA1) */
static void __attribute__((noinline)) UBus_XferBoth(uint8_t tx, uint8_t *p1_out, uint8_t *p2_out) {
    uint8_t r1 = 0, r2 = 0;
    for (uint8_t bit = 0; bit < 8u; bit++) {
        uint8_t latch = (tx & 0x80u) ? UBUS_LATCH : 0u;
        uint8_t base = (uint8_t)(PORTA & (uint8_t)~(UBUS_CLK | UBUS_LATCH));
        tx <<= 1;
        PORTA = (uint8_t)(base | UBUS_CLK | latch);
        asm volatile("nop\nnop\nnop\nnop");
        PORTA = (uint8_t)(base | latch);
        asm volatile("nop\nnop\nnop\nnop\nnop\nnop");
        uint8_t pins = PINA;
        r1 = (uint8_t)((r1 << 1) | ((pins & UBUS_P1_DATA) ? 1u : 0u));
        r2 = (uint8_t)((r2 << 1) | ((pins & UBUS_P2_DATA) ? 1u : 0u));
        PORTA = (uint8_t)(base | UBUS_CLK | latch);
    }
    if (p1_out) *p1_out = r1;
    if (p2_out) *p2_out = r2;
}

static void __attribute__((noinline)) UBus_Tx(uint8_t tx) {
    UBus_XferBoth(tx, NULL, NULL);
}

static void __attribute__((noinline)) Mic_ConfigReset(void) {
    if (g_mic_port == 0xFFu) return;
    UBus_Start();
    UBus_Tx(UMIC_CMD_CONFIG);
    UBus_Tx(UMIC_CFG_3933_RST);
    UBus_Tx(KBD_CMD_END);
    UBus_Idle();
}

static void UBus_ProbePeripherals(void) {
    uint8_t r1, r2;
    g_mic_port = 0xFFu;
    g_kbd_ok = 0u;

    /* 1. Probe UzeMic on both Port 1 (PA0) and Port 2 (PA1) simultaneously.
     * Sending KBD_CMD_END (0x01) on byte 1 cleanly terminates any Port 2 keyboard session too! */
    UBus_Start();
    UBus_Tx(UMIC_CMD_PROBE);
    UBus_XferBoth(KBD_CMD_END, &r1, &r2);
    UBus_Tx(0x00u);
    UBus_Idle();
    if (r1 == UMIC_DEV_ID)      g_mic_port = 0u;
    else if (r2 == UMIC_DEV_ID) g_mic_port = 1u;

    /* 2. Probe Uzebox Keyboard on Port 2 (PA1) unless standalone UzeMic owns Port 2 */
    if (g_mic_port != 1u) {
        UBus_Start();
        UBus_Tx(KBD_CMD_DEVID);
        UBus_XferBoth(KBD_CMD_END, NULL, &r2);
        UBus_Idle();
        if (r2 == 0xCCu) g_kbd_ok = 1u;
    }

    /* 3. Configure detected UzeMic to 3,933 Hz ADPCM4 + reset buffer */
    Mic_ConfigReset();
}

static void Kbd_Poll(void) {
    if (!g_kbd_ok) return;
    for (uint8_t i = 0; i < 4u; i++) {
        uint8_t sc = 0;
        UBus_Start();
        UBus_XferBoth(KBD_CMD_END, NULL, &sc);
        UBus_Idle();
        if (sc == 0u || sc == 0xFFu) break;
        Kbd_DecodeByte(sc);
    }
}

/* Read full burst (0..72 B) of 3,933 Hz ADPCM4 from UzeMic without dropping a single nibble! */
static uint8_t Mic_ReadBurst(uint8_t *out, uint8_t *out_flags) {
    if (g_mic_port == 0xFFu) {
        *out_flags = 0u;
        return 0u;
    }
    uint8_t r1, r2, flags, avail;
    UBus_Start();
    UBus_XferBoth(UMIC_CMD_READ, &r1, &r2);
    if (g_mic_port == 0u && g_kbd_ok) Kbd_DecodeByte(r2);
    /* Send KBD_CMD_END (0x01) on byte 1: closes P2 KBD immediately while UzeMic ignores non-0xAF! */
    UBus_XferBoth(KBD_CMD_END, &r1, &r2);
    if (g_mic_port == 0u && g_kbd_ok) Kbd_DecodeByte(r2);
    flags = (g_mic_port == 0u) ? r1 : r2;
    UBus_XferBoth(0x00u, &r1, &r2);
    avail = (g_mic_port == 0u) ? r1 : r2;
    if (avail > 72u) avail = 0u; /* guard against unplugged/noise bus */
    for (uint8_t i = 0; i < avail; i++) {
        UBus_XferBoth(0x00u, &r1, &r2);
        out[i] = (g_mic_port == 0u) ? r1 : r2;
    }
    UBus_Idle();
    /* If the 256-byte UzeMic ring genuinely overflowed, resync ADPCM encoder cleanly for next frame */
    if ((flags & 0x10u) != 0u) {
        Mic_ConfigReset();
        avail = 0u;
    }
    *out_flags = flags;
    return avail;
}

static uint8_t Chat_NextTxByte(void) {
    if (!(g_chat_state & CHAT_ST_SEND)) return 0u;
    if (g_chat_tx_pos < g_chat_tx_len) {
        return (uint8_t)CHAT_TX_BUF[g_chat_tx_pos++];
    }
    g_chat_state &= (uint8_t)~CHAT_ST_SEND;
    g_chat_tx_len = 0u;
    return 0x0Du;
}

static void Chat_OnRemoteByte(uint8_t b) {
    if (b == 0x0Du) {
        if (g_chat_rx_len > 0u) {
            if (!(g_chat_state & CHAT_ST_COMP)) {
                Chat_ShowBanner((uint8_t)(g_net_seat ^ 1u), g_chat_rx, g_chat_rx_len);
            }
            TriggerFx(SFX_MENU_MOVE, 180, true);
            g_chat_rx_len = 0u;
        }
    } else if (b >= 0x20u && b <= 0x7Eu) {
        if (g_chat_rx_len < 22u) {
            g_chat_rx[g_chat_rx_len++] = (char)b;
        }
    }
}

static void __attribute__((noinline)) Chat_TickRow25(void) {
    if (!g_net_active) return;
    if (g_chat_state & CHAT_ST_COMP) {
        if ((g_chat_state & CHAT_ST_DIRTY) || (g_frame & 15u) == 0u) {
            g_chat_state &= (uint8_t)~CHAT_ST_DIRTY;
            Chat_DrawCompose();
        }
    } else if (g_chat_disp_timer > 0u) {
        if (--g_chat_disp_timer == 0u) {
            Chat_RestoreBottomBorder();
        }
    }
}

static void __attribute__((noinline)) Net_UpdateHudVoice(void) {
    if (!g_net_active) return;
    uint8_t tile = UI_BLACK;
    if (g_voice_on) {
        if ((VoiceTalkers & 0x8Fu) != 0u || (VoiceStatus & 0x09u) != 0u) {
            tile = (g_frame & 8u) ? UI_ICON_STAR : CharToUiTile('+');
        } else {
            tile = CharToUiTile('.');
        }
    }
    SetBgTile(17u, 0u, tile);
}

/* =========================================================================
 * UzeNet v4 PA7 Transport + Voice Session Management
 * ========================================================================= */
/* Zero-overhead 1-byte SNES pad packing (exact Uzebox bit layout:
 * bit 0=B/X(power), bit 1=Y/A(shoot/confirm), 2=SEL, 3=START, 4..7=U/D/L/R)! */
static uint8_t Net_PackPad(uint16_t raw) {
    uint8_t lo = (uint8_t)raw;
    if (raw & BTN_A) lo |= BTN_Y;
    if (raw & BTN_X) lo |= BTN_B;
    return lo;
}

static uint16_t __attribute__((noinline)) Net_UnpackPad(uint8_t b) {
    uint16_t r = b;
    if (b & BTN_Y) r |= BTN_A;
    return r;
}

static void Net_ResetRings(void) {
    g_net_uart_on = 0u; g_voice_on = 0u; NetIn7e = 0u;
    VoiceRxSt = 0u; VoiceRxRem = 0u; VoiceStatus = 0u; VoiceTalkers = 0u;
    VoiceDiv = 0u; VoiceCur = 0;
    NetRxWr = NetRxRd = (uint8_t)(NET_RX_RING_OFF & 0xFFu);
    NetTxWr = NetTxRd = (uint8_t)(NET_TX_RING_OFF & 0xFFu);
    VoiceWr = VoiceRd = (uint8_t)(VOICE_PCM_RING_OFF & 0xFFu);
    memset((void *)VOICE_PCM_RING_OFF, 0, 64u);
}

static bool Net_SendRequest(uint8_t next_phase, uint8_t arg_len) {
    if (!um_request(NET_SER, NET_REQ, arg_len)) return false;
    g_net_phase = next_phase;
    g_net_req_at = NET_SER->since = Net_NowMs();
    um_poll(NET_SER, g_net_req_at, 20u);
    return true;
}

static void __attribute__((noinline)) Net_Pump(void) {
    if (g_net_phase == NET_PH_OFF || g_net_phase == NET_PH_FAIL) return;
    uint16_t now = Net_NowMs();
    um_flow(NET_SER, Net_RxFree());
    um_poll(NET_SER, now, 20u);
    if (NET_SER->phase == UM_FAULT) {
        g_net_err = 1u;
        g_net_phase = NET_PH_FAIL;
        return;
    }
    if (NET_SER->phase >= UM_HIGH_ACK && NET_SER->phase <= UM_READY && !(UCSR0B & (1u << RXEN0))) {
        UCSR0B = (uint8_t)((1u << RXEN0) | (1u << TXEN0));
    }
    if (NET_SER->phase == UM_READY && g_net_phase == NET_PH_ENTER) {
        memcpy_P(NET_REQ, NetStartCfg, sizeof(NetStartCfg));
        (void)Net_SendRequest(NET_PH_START, 21u);
    }
    if (NET_SER->pending) {
        uint16_t age = (uint16_t)(now - g_net_req_at);
        if (g_net_phase == NET_PH_WAIT && age >= 5000u) {
            g_net_err = 2u;
            g_net_phase = NET_PH_FAIL;
            return;
        }
        if ((uint16_t)(now - NET_SER->since) >= 250u && um_retry(NET_SER)) {
            NET_SER->since = now;
        }
    }
    uint8_t b;
    for (uint8_t lim = 40u; lim-- && Net_RxPop(&b); ) {
        uint8_t n = um_byte(NET_SER, b);
        if (NET_SER->phase == UM_FAULT) {
            g_net_err = 3u;
            g_net_phase = NET_PH_FAIL;
            return;
        }
        if (!n) continue;
        const uint8_t *v = NET_SER->rx.data;
        if (v[0] != UM_REPLY) continue;
        if ((v[2] & (UM_OK | UM_ERROR | UM_REPAIR)) != UM_OK) {
            g_net_err = 4u;
            g_net_phase = NET_PH_FAIL;
            return;
        }
        if (g_net_phase == NET_PH_START && n == 10u &&
            (v[3] == 1u || v[3] == 2u) && v[4] == 3u && v[5] == 2u) {
            g_net_seat = (v[3] == 2u) ? 1u : 0u;
            g_net_phase = NET_PH_ROOM;
            break;
        } else if (g_net_phase == NET_PH_WAIT && n == 7u) {
            g_net_phase = NET_PH_RUN;
            break;
        } else {
            g_net_err = 5u;
            g_net_phase = NET_PH_FAIL;
            return;
        }
    }
    um_flow(NET_SER, Net_RxFree());
}

/* Open UZENET_SESSION asymmetric 3,933 Hz voice inside the active PA7 UzeNet match! */
static void Net_OpenVoice(void) {
    /* Wait for any pending 0x7E TX bytes to drain so 0xA6 starts on a clean frame boundary */
    for (uint8_t f = 0; f < 10u && (NET_SER->length != 0u || NetTxRd != NetTxWr); f++) {
        Net_Pump();
        Lolo_WaitVsyncUI();
    }
    if (NET_SER->length != 0u || NetTxRd != NetTxWr) return;

    static const uint8_t vopen[19] PROGMEM = {
        CP_SYNC_SHORT, CP_CMD_VOICE_OPEN, 16u,
        4u,       /* UN_VOICE_MODE_UZENET_SESSION */
        0x12u,    /* UN_VOICE_UART_CODEC(ADPCM4=1, PCM8=2) -> zero AVR ADPCM decode! */
        1u,       /* net_codec = ADPCM4 */
        4u,       /* sample_div = 4 (~3,933 Hz) */
        0x19u,    /* FULL_DUPLEX | MIX_MULTI | TX_VAD */
        0u,       /* peer_id auto */
        0u, 0u,   /* local_port */
        0u, 0u,   /* remote_port */
        0u, 0u, 0u, 0u, /* room_id auto */
        0u, 0u
    };
    Net_TxPush(vopen, sizeof(vopen), true);

    /* Wait up to ~35 frames (~580 ms) for 0xA6 COPROC_RSP_VOICE_STATUS (0xE1) */
    uint8_t st = 0u, rem = 0u, err = 1u;
    for (uint8_t f = 0; f < 35u && err != 0u; f++) {
        Lolo_WaitVsyncUI();
        um_flow(NET_SER, Net_RxFree());
        uint8_t b;
        while (Net_RxPop(&b)) {
            if (st == 0u)      { if (b == CP_SYNC_SHORT) st = 1u; }
            else if (st == 1u) { st = (b == CP_RSP_VOICE_STATUS) ? 2u : 0u; }
            else if (st == 2u) { rem = b; st = rem ? 3u : 0u; }
            else {
                if (st == 3u) { err = b; st = 4u; }
                if (--rem == 0u) { st = 0u; if (err == 0u) break; }
            }
        }
    }

    if (err == 0u) {
        Mic_ConfigReset(); /* Flush stale lobby mic audio & sync ADPCM step_index=0 with coprocessor */
        NetIn7e = 0u;
        VoiceRxSt = 0u;
        VoiceStatus = 0u;
        VoiceTalkers = 0u;
        VoiceCur = 0;
        VoiceWr = VoiceRd = (uint8_t)(VOICE_PCM_RING_OFF & 0xFFu);
        g_voice_on = 1u;
    }
}

/* Send one 0xA6 VOICE_TICK frame (lossless 0..72 B UzeMic ADPCM4 UL + signed PCM8 DL request).
 * MUST ONLY be called when NET_SER->length == 0 (clean 0x7E frame boundary)! */
static void Net_VoiceTick(void) {
    if (!g_voice_on || NET_SER->length != 0u) return;

    uint8_t mic_buf[72];
    uint8_t mflags = 0u;
    uint8_t mn = Mic_ReadBurst(mic_buf, &mflags);

    uint8_t vused = (uint8_t)((VoiceWr - VoiceRd) & 0x3Fu);
    uint8_t rx_want;
    if (vused < 16u)      rx_want = 66u; /* ~22 B drain while 66 B arrive @ 115200 -> peak <= 59 < 63! */
    else if (vused < 48u) rx_want = (uint8_t)(63u - vused);
    else                  rx_want = 0u;

    uint8_t hdr[5] = {
        CP_SYNC_SHORT, CP_CMD_VOICE_TICK, (uint8_t)(2u + mn),
        (uint8_t)(mflags & 0x01u), rx_want
    };
    Net_TxPush(hdr, 5u, false);
    if (mn > 0u) Net_TxPush(mic_buf, mn, false);
}

static void Net_Start(void) {
    /* 1. Exit standalone BRR4 coprocessor cleanly back to AT mode at saved boot baud */
    Coproc_ExitToAt();

    /* 2. Reset all rings, chat, and peripheral state */
    Net_ResetRings();
    g_net_active = 0u;
    g_net_seat   = 0u;
    g_net_err    = 0u;
    g_kbd_flags  = 0u;
    g_chat_tx_len = 0u;
    g_chat_tx_pos = 0u;
    g_chat_state  = 0u;
    g_chat_rx_len = 0u;
    g_chat_disp_timer = 0u;
    memset(NET_SER, 0, sizeof(UnMinimal));

    UBus_ProbePeripherals();

    /* 3. Configure UART0 to saved ESP boot baud (115200 default for UzeNet v4, else 9600) */
    Cp_UartOff();
    if (g_cp_boot_baud != 0u) {
        UCSR0A = (1u << U2X0);
        UBRR0H = 0u;
        UBRR0L = 30u; /* 115,200 bps */
    } else {
        UCSR0A = 0u;
        UBRR0H = 0u;
        UBRR0L = 185u; /* 9,600 bps */
    }
    UCSR0C = (uint8_t)((1u << UCSZ01) | (1u << UCSZ00));

    g_net_uart_on = 1u;
    um_start(NET_SER, Net_NowMs(), 16u, 2u);
    g_net_phase = NET_PH_ENTER;
}

static void __attribute__((noinline)) Net_WaitFrames(uint8_t n) {
    while (n--) Lolo_WaitVsyncUI();
}

static void __attribute__((noinline)) Net_Close(void) {
    /* 1. Close Voice Coprocessor cleanly inside PA7 session */
    if (g_voice_on) {
        g_voice_on = 0u;
        for (uint8_t f = 0; f < 6u && (NET_SER->length != 0u || NetTxRd != NetTxWr); f++) {
            Net_Pump();
            Lolo_WaitVsyncUI();
        }
        if (NET_SER->length == 0u && Net_TxFree() >= 3u) {
            (void)um_write(CP_SYNC_SHORT);
            (void)um_write(CP_CMD_VOICE_CLOSE);
            (void)um_write(0u);
            Net_WaitFrames(6u);
        }
    }

    /* 2. Clean out-of-band CANCEL + UN_EXIT back to ESP AT mode */
    if (NET_SER->phase == UM_READY) {
        for (uint8_t f = 0; f < 24u; f++) {
            if ((f & 7u) == 0u && NET_SER->length == 0u) {
                (void)um_cancel(NET_SER, NET_REQ);
            }
            um_flow(NET_SER, Net_RxFree());
            um_poll(NET_SER, Net_NowMs(), 20u);
            uint8_t b, done = 0u;
            while (Net_RxPop(&b)) {
                if (um_byte(NET_SER, b) == 2u && NET_SER->rx.data[1] != 0u) {
                    done = 1u;
                    break;
                }
            }
            if (done) break;
            Lolo_WaitVsyncUI();
        }
        /* Send UN_EXIT (0x03) frame: [0x7E, 0x03, CRC8-ATM(0x03)=0x09, 0x7E] */
        if (NET_SER->length == 0u && Net_TxFree() >= 4u) {
            static const uint8_t un_exit_f[4] PROGMEM = { 0x7Eu, 0x03u, 0x09u, 0x7Eu };
            Net_TxPush(un_exit_f, 4u, true);
            Net_WaitFrames(6u);
        }
    }

    Net_ResetRings();
    Cp_UartOff();
    um_abort(NET_SER);
    g_net_phase  = NET_PH_OFF;
    g_net_active = 0u;
    g_net_err    = 0u;
    g_chat_state = 0u;
    g_chat_disp_timer = 0u;

    /* 3. Re-enable 31.468 kHz BRR4 Coprocessor seamlessly for local play! */
    Coproc_AutoEnable();
}

/* Spin-poll Net_Pump() without burning an extra VSync when reply arrives inside same VBlank! */
static void Net_YieldPump(void) {
    Net_Pump();
    if (GetVsyncFlag()) {
        ClearVsyncFlag();
        g_frame++;
    }
}

/* Submit one 2-byte UM_EXCHANGE ([pad_byte, chat_byte]) without blocking for grant.
 * Called at the end of gameplay VBlank so UART TX + TCP RTT + UART RX overlap Active Video! */
static bool __attribute__((noinline)) Net_SubmitExchange(void) {
    if (g_net_phase == NET_PH_WAIT) return true;
    if (g_net_phase == NET_PH_FAIL) return false;

    /* 1. Read local SNES pad on Port 1 & poll Port 2 Keyboard */
    ReadControllers();
    uint16_t raw0 = ReadJoypad(0);
    if ((raw0 & 0xF000u) != 0u) raw0 = 0u;
    uint8_t local_pad  = Net_PackPad(raw0);
    Kbd_Poll();
    uint8_t local_chat = Chat_NextTxByte();

    /* 2. Wait until any previous TX bytes finish encoding */
    while (NET_SER->length != 0u && g_net_phase != NET_PH_FAIL) {
        Net_YieldPump();
    }
    if (g_net_phase == NET_PH_FAIL) return false;

    /* 3. Submit 2-byte UM_EXCHANGE: [pad_byte, chat_byte] */
    NET_REQ[2] = UM_EXCHANGE;
    NET_REQ[3] = local_pad;
    NET_REQ[4] = local_chat;
    while (!Net_SendRequest(NET_PH_WAIT, 2u) && g_net_phase != NET_PH_FAIL) {
        Net_YieldPump();
    }
    return (g_net_phase != NET_PH_FAIL);
}

/* Lockstep 2-player input + chat + voice frame exchange.
 * Populates g_pad[0..1], g_old_pad[0..1], g_new_pad[0..1] deterministically on both consoles.
 * Returns false if connection lost (caller disconnects cleanly to Title Screen). */
static bool __attribute__((noinline)) Net_ExchangeFrame(void) {
    if (!Net_SubmitExchange()) return false;

    /* 4. Wait for synchronized grant carrying BOTH seats' [pad, chat] */
    while (g_net_phase == NET_PH_WAIT) {
        Net_YieldPump();
    }
    if (g_net_phase != NET_PH_RUN) return false;

    /* 5. Commit both seats' pads in exact lockstep order (Seat 0 = Lolo, Seat 1 = Lala) */
    const uint8_t *rx = NET_SER->rx.data;
    for (uint8_t p = 0u; p < 2u; p++) {
        uint16_t pv = Net_UnpackPad(rx[3u + (uint8_t)(p << 1)]);
        g_old_pad[p] = g_pad[p];
        g_pad[p]     = pv;
        g_new_pad[p] = pv & (uint16_t)~g_old_pad[p];
    }

    /* 6. Deliver remote player's chat byte (if any) */
    uint8_t remote_chat = (g_net_seat == 0u) ? rx[6] : rx[4];
    if (remote_chat != 0u) Chat_OnRemoteByte(remote_chat);

    /* 7. Tick lossless 3,933 Hz UzeMic Voice right at clean 0x7E frame boundary! */
    Net_VoiceTick();
    return true;
}
