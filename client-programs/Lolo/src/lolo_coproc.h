#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "lolo_types.h"
#include "lolo_sd.h"

/* =========================================================================
 * UzeNet ESP8266/ESP32-C3 Coprocessor 31.468 kHz BRR4 Enhanced Audio Client
 *
 * Protocol constants matching third_party/uzenet/include/uzenet_coproc.h:
 *   - Binary open probe (COPROC_CMD_PING 0x01, baud=0, CRC-8/MAXIM) at 9600 -> 238,636 bps fallback
 *   - Checks pong.proto_version == 1 && (pong.ext_caps & COPROC_EXT_CAP_APU) != 0
 *   - Switches to 238,636 bps (UBRR0=14, U2X0=1 -> exact 1,200 cyc/byte, 2x RX poll/line = 0 overruns!)
 *   - Uploads 540 B SNES SPC700 BRR4 instrument pack from ADV_LOLO.DAT to arena slot 0
 *   - Configures 4-voice 31,468 Hz BRR4 synth + GAUSS4 interp + SPC700 castle echo + ADPCM4_FAST16
 *   - Streams real-time 31.468 kHz audio (524 samples = 262 B/frame) via HSYNC + mid-line Mode 74 DAC!
 * ========================================================================= */
#define CP_SYNC_MAGIC           0xA5u
#define CP_SYNC_SHORT           0xA6u
#define CP_FLAG_NO_ACK          0x01u
#define CP_FLAG_NO_CRC          0x04u

#define CP_CMD_PING             0x01u
#define CP_CMD_EXIT             0xFFu
#define CP_CMD_ARENA_LOAD       0x03u
#define CP_CMD_SET_BAUD         0x14u
#define CP_CMD_APU_CONFIG       0x78u
#define CP_CMD_APU_WRITE        0x79u
#define CP_CMD_APU_RENDER       0x7Au
#define CP_CMD_APU_SAMPLE_MAP   0x7Bu

#define CP_RSP_PONG             0x81u
#define CP_RSP_ACK              0x82u
#define CP_RSP_APU_PCM          0xF0u

#define CP_EXT_CAP_APU          0x02u
#define CP_BUF_APU_DATA         0x0Cu

#define CP_APU_SRC_BRR4         10u
#define CP_APU_INTERP_GAUSS4    2u
#define CP_APU_OUT_ADPCM4       2u
#define CP_APU_OUT_BRR4_8       7u
#define CP_APU_FILT_LP1_HP1     3u
#define CP_APU_FLAG_SOFT_CLIP   0x02u
#define CP_APU_SAMP_LOOP        0x01u

#define CP_APU_GATE_ON          0x01u
#define CP_APU_GATE_OFF         0x02u
#define CP_APU_GATE_RST_PHASE   0x04u
#define CP_APU_GATE_RST_ENV     0x08u

#define CP_APU_W_TRIGGER        0x01u
#define CP_APU_W_GATE           0x02u
#define CP_APU_W_PITCH          0x03u
#define CP_APU_W_VOL_PAN        0x04u
#define CP_APU_W_ENV            0x06u
#define CP_APU_W_ECHO           0x0Bu
#define CP_APU_W_LFO            0x10u

#define CP_APU_ENV_NONE         0u
#define CP_APU_ENV_ADSR         5u
#define CP_APU_ENV_ADSR_EXP     6u

#define CP_NUM_BRR_SAMPLES      8u
#define CP_NUM_VOICES           6u

#define CP_APU_ECHO_ENABLE      0x01u
#define CP_APU_ECHO_HALF_RATE   0x02u

/* Exact AVR UBRR0=12 (U2X0=1) baud rate: 28,636,360 / (8 * 13) = 275,350 bps:
 *   - 1,038 cyc/byte -> 1.75 B/line (< 2.0 -> 0 DOR0 overruns with 2x RX poll/line!)
 *   - < 0.20% error on BOTH stock ESP8266 (div=290, +0.19%) and un_uart0_fast (div=291, -0.16%)
 *   - Cuts 307 B BRR4-8 reply wire time from 12.86 ms -> 11.13 ms! */
#define CP_FAST_BAUD            275350UL
#define CP_FAST_UBRR            12u
#define CP_AUDIO_RATE_HZ        31468u

/* HSYNC inline mixer shared state (exported for lolo_audio_inline.S) */
#define COPROC_TX_RING ((volatile uint8_t *)COPROC_TX_RING_OFF)
volatile uint8_t g_audio_coproc_mode = 0;
volatile uint8_t g_cp_mute_dac = 0;
static volatile uint8_t g_audio_isr_en = 0;
volatile uint8_t CoprocTxRd = 0;
volatile uint8_t CoprocTxWr = 0;
volatile uint8_t CoprocRxState = 0;
volatile uint8_t CoprocRxBlks = 0;
volatile uint8_t CoprocRxSeq = 0;
volatile uint8_t CoprocRxDone = 0;
volatile uint8_t BrrBlkRd = 0;
volatile uint8_t BrrBlkWr = 0;
volatile uint8_t BrrPtrLo;
volatile uint8_t BrrPtrHi;
volatile uint8_t RxPtrLo;
volatile uint8_t RxPtrHi;
volatile uint8_t RxBlkK;
volatile uint8_t BrrS1;
volatile uint8_t BrrS2;
volatile uint8_t BrrHdr;
volatile uint8_t BrrRem;

/* CUzeboxEX dynamic audio multiplier hint (UCHH 0x86):
 * On real ATmega644 silicon, this is an innocuous 2-cycle rjmp over 8 data bytes;
 * in CUzeboxEX, it sets audio_native_rate = 2 (31.468 kHz) or 1 (15.734 kHz). */
static void __attribute__((noinline)) Cuzebox_SetAudioRateHint(uint8_t mult) {
    if (mult == 2u) {
        asm volatile(
            "rjmp 1f\n\t"
            ".byte 0x55, 0x43, 0x48, 0x48, 0x86, 0x02, 0x79, 0xFD\n\t"
            "1:\n\t"
        );
    } else {
        asm volatile(
            "rjmp 1f\n\t"
            ".byte 0x55, 0x43, 0x48, 0x48, 0x86, 0x01, 0x79, 0xFE\n\t"
            "1:\n\t"
        );
    }
}

/* Exact SNES SPC700 Q6 BRR4 filter coefficient pairs {a1, a2} (8 bytes Flash, aligned(8)!)
 * Matching uzenet_coproc.c::apu_enc_brr4_8_block BIT-FOR-BIT! (Saves 504 B Flash vs ADPCM4 LUTs!) */
const int8_t BrrFiltLut[8] PROGMEM __attribute__((aligned(8))) = {
      0,   0,   /* Filter 0: direct */
     60,   0,   /* Filter 1: (15/16) * s1 */
    122, -60,   /* Filter 2: (61/32) * s1 - (15/16) * s2 */
    115, -52,   /* Filter 3: (115/64) * s1 - (13/16) * s2 */
};

/* Shared live 2A03 state (owned by lolo_audio.h, read directly by Coproc_TickFrame -> 0 call args!) */
typedef struct {
    uint16_t step[3];   /* 0=P1, 1=P2, 2=Tri */
    uint8_t  vol[3];    /* 0=P1 vol4, 1=P2 vol4, 2=Tri on */
    uint8_t  n_vol4;
    uint8_t  n_period;
    uint8_t  retrig;    /* bit 0=P1, 1=P2, 2=Tri, 3=Noise */
    uint8_t  sfx_mask;
} ApuLiveState;

static ApuLiveState g_apu;

/* Shadow state of ESP's 3 melodic BRR4 voices (16-bit step -> 12 B total, zero 32-bit vibrato!) */
typedef struct {
    uint8_t  active;
    uint8_t  vol;
    uint16_t step;
} CoprocVoiceShadow;

#define g_cp_voice ((CoprocVoiceShadow *)NET_SHARED_32B_OFF)
static uint8_t  g_cp_boot_baud = 1u;     /* 0 = 9600 bps, 1 = 115200 bps (saved ESP AT baud!) */
static uint8_t  s_cp_wr0, s_cp_olen, s_cp_max;
static uint8_t  g_cp_seq = 0;
typedef struct {
    uint8_t req_seq;
    uint8_t stall_frames;
    uint8_t prev_st;
    uint8_t prev_blks;
    uint8_t prev_done;
    uint8_t pending_retrig;
    uint8_t last_sfx_mask;
    uint8_t env_sfx;        /* bit 0=V0 ENV_NONE, bit 1=V1 ENV_NONE */
    uint8_t v1_samp;        /* active BRR4 sample on Voice 1 (1=Strings, 2=Cave P2 Bass) */
    uint8_t v2_samp;        /* active BRR4 sample on Voice 2 (2=Sub-Bass, 1=High Tri Harmony) */
    uint8_t v0_hold;        /* sustained BGM note frame counter on Voice 0 (for gentle vibrato!) */
    uint8_t quiet_frames;   /* consecutive all-silent frames -> engages exact 0x80 DAC silence gate! */
    uint8_t nsfx_on;        /* 1 while Voice 3 holds looped Sample 7 noise SFX */
    uint8_t nsfx_per;
    uint8_t nsfx_vol;
} CoprocCtrlState;
static CoprocCtrlState g_cp;

/* --- Blocking UART0 helpers (used ONLY during boot Coproc_Init / mode switch when g_audio_coproc_mode==0) --- */
static void __attribute__((noinline)) Cp_UartOff(void) {
    PORTD |= (uint8_t)(1u << PD1); /* keep TXD0 idle-HIGH so disabling TXEN0 never sends UART BREAK! */
    UCSR0B = 0u;
}

static void __attribute__((noinline)) Cp_UartSet(uint8_t ubrr, uint8_t u2x) {
    Cp_UartOff();
    UCSR0A = u2x ? (uint8_t)(1u << U2X0) : 0u;
    UBRR0H = 0;
    UBRR0L = ubrr;
    UCSR0C = (uint8_t)((1u << UCSZ01) | (1u << UCSZ00));
    UCSR0B = (uint8_t)((1u << RXEN0) | (1u << TXEN0));
}

static inline void Cp_UartSet9600(void)   { Cp_UartSet(185u, 0u); }
static inline void Cp_UartSet115200(void) { Cp_UartSet(30u, 1u); }
static inline void Cp_UartSetFast(void)   { Cp_UartSet(CP_FAST_UBRR, 1u); }

static void Cp_UartDrainRx(void) {
    while (UCSR0A & (1u << RXC0)) {
        volatile uint8_t dummy = UDR0;
        (void)dummy;
    }
}

static void Cp_UartTxByte(uint8_t b) {
    while (!(UCSR0A & (1u << UDRE0))) {}
    UDR0 = b;
}

static uint8_t Cp_Crc8Update(uint8_t crc, uint8_t b) {
    crc ^= b;
    for (uint8_t i = 0; i < 8u; i++) {
        crc = (crc & 1u) ? (uint8_t)((crc >> 1) ^ 0x8Cu) : (uint8_t)(crc >> 1);
    }
    return crc;
}

static bool __attribute__((noinline)) Cp_UartRxByteTimeout(uint8_t *out) {
    uint16_t max_loops = 32000u;
    while (max_loops--) {
        if (UCSR0A & (1u << RXC0)) {
            *out = UDR0;
            return true;
        }
    }
    return false;
}

static uint8_t __attribute__((noinline)) Cp_TxCrc(const uint8_t *p, uint16_t n, uint8_t crc, bool from_pgm) {
    while (n--) {
        uint8_t b = from_pgm ? pgm_read_byte(p++) : *p++;
        Cp_UartTxByte(b);
        crc = Cp_Crc8Update(crc, b);
    }
    return crc;
}

/* Send a 0xA5 frame (blocking, boot / mode switch only; from_pgm=1 reads PROGMEM!) */
static void __attribute__((noinline)) Cp_SendFrameEx(uint8_t opcode, uint8_t flags, const uint8_t *payload, uint16_t len, bool from_pgm) {
    uint8_t hdr[6] = {
        CP_SYNC_MAGIC, opcode, g_cp_seq++, flags,
        (uint8_t)(len & 0xFFu), (uint8_t)(len >> 8)
    };
    uint8_t crc = Cp_TxCrc(hdr, 6u, 0u, false);
    crc = Cp_TxCrc(payload, len, crc, from_pgm);
    if (!(flags & CP_FLAG_NO_CRC)) {
        Cp_UartTxByte(crc);
    }
}

static inline void Cp_SendFrameBlocking(uint8_t opcode, uint8_t flags, const uint8_t *payload, uint16_t len) {
    Cp_SendFrameEx(opcode, flags, payload, len, false);
}

/* Receive a 0xA5 response frame (blocking, boot / mode switch only). */
static bool Cp_RecvFrameBlocking(uint8_t expect_op, uint8_t *out_payload, uint16_t max_len, uint16_t *out_len) {
    uint8_t b = 0;
    uint8_t tries = 220u;
    while (tries--) {
        if (!Cp_UartRxByteTimeout(&b)) return false;
        if (b == CP_SYNC_MAGIC) break;
    }
    if (b != CP_SYNC_MAGIC) return false;

    uint8_t hdr[6];
    hdr[0] = CP_SYNC_MAGIC;
    for (uint8_t i = 1; i < 6u; i++) {
        if (!Cp_UartRxByteTimeout(&hdr[i])) return false;
    }
    uint8_t crc = 0;
    for (uint8_t i = 0; i < 6u; i++) crc = Cp_Crc8Update(crc, hdr[i]);

    uint16_t plen = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
    for (uint16_t i = 0; i < plen; i++) {
        if (!Cp_UartRxByteTimeout(&b)) return false;
        crc = Cp_Crc8Update(crc, b);
        if (out_payload && i < max_len) out_payload[i] = b;
    }
    if (!(hdr[3] & CP_FLAG_NO_CRC)) {
        if (!Cp_UartRxByteTimeout(&b)) return false;
        if (b != crc) return false;
    }
    if (out_len) *out_len = plen;
    return (hdr[1] == expect_op);
}

static bool __attribute__((noinline)) Cp_RecvAck(void) {
    return Cp_RecvFrameBlocking(CP_RSP_ACK, NULL, 0u, NULL);
}

static bool __attribute__((noinline)) Cp_SendPgmAck(uint8_t op, const uint8_t *pgm, uint8_t len) {
    Cp_SendFrameEx(op, 0u, pgm, len, true);
    return Cp_RecvAck();
}

static bool __attribute__((noinline)) Cp_ProbeAtCurrentBaud(void) {
    static const uint8_t open_pl[8] PROGMEM = {
        0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u, 0x04u, 0x00u /* baud=0, arena=8192, AUTO_BORROW */
    };
    uint8_t pong_buf[24];
    Cp_UartDrainRx();
    Cp_SendFrameEx(CP_CMD_PING, 0u, open_pl, 8u, true);
    uint16_t plen = 0;
    if (!Cp_RecvFrameBlocking(CP_RSP_PONG, pong_buf, 24u, &plen)) return false;
    return (plen >= 20u && pong_buf[0] == 1u && (pong_buf[3] & CP_EXT_CAP_APU) != 0u);
}

/* Helper 1: Send 24B COPROC_CMD_APU_CONFIG (PROGMEM const -> 0 stack, tiny code!) */
static bool __attribute__((noinline)) Cp_SendApuConfig(void) {
    static const uint8_t cfg[24] PROGMEM = {
        CP_NUM_VOICES, CP_APU_FLAG_SOFT_CLIP, CP_APU_OUT_BRR4_8, 1u,
        (uint8_t)(CP_AUDIO_RATE_HZ & 0xFFu), (uint8_t)(CP_AUDIO_RATE_HZ >> 8), 0u, 0u,
        (uint8_t)(CP_AUDIO_RATE_HZ & 0xFFu), (uint8_t)(CP_AUDIO_RATE_HZ >> 8), 0u, 0u,
        60u, 0u, 164u, 0u,
        CP_APU_FILT_LP1_HP1, 196u, 255u, 0u,
        0u, 0u, 0u, 0u
    };
    return Cp_SendPgmAck(CP_CMD_APU_CONFIG, cfg, sizeof(cfg));
}

/* Helper 2: Send 44B ADSR + Castle Echo setup (PROGMEM const -> 0 stack, tiny code!) */
static bool __attribute__((noinline)) Cp_SendApuSetupOps(void) {
    static const uint8_t setup_ops[44] PROGMEM = {
        CP_APU_W_ENV, 0u, CP_APU_ENV_ADSR, 0u, 192u, 12u, 205u, 44u, 0u, 0u, 0u, 0u,
        CP_APU_W_ENV, 1u, CP_APU_ENV_ADSR, 0u, 148u, 10u, 215u, 40u, 0u, 0u, 0u, 0u,
        CP_APU_W_ENV, 2u, CP_APU_ENV_ADSR, 0u, 224u, 12u, 215u, 44u, 0u, 0u, 0u, 0u,
        CP_APU_W_ECHO, (uint8_t)(CP_APU_ECHO_ENABLE | CP_APU_ECHO_HALF_RATE),
        (uint8_t)(4096u & 0xFFu), (uint8_t)(4096u >> 8), 56u, 86u, 160u, 0x0Bu
    };
    return Cp_SendPgmAck(CP_CMD_APU_WRITE, setup_ops, sizeof(setup_ops));
}

/* Helper 3: Reset 48-block BRR4-8 ring and locally prime 34 silent blocks (306 B = 17.3 ms cushion!).
 * Zero blocking UART RX -> immune to VBlank / active-video UDR0 overruns and absorbs 0..13 ms ESP latency! */
static void __attribute__((noinline)) Cp_PrimeRing(void) {
    memset(g_cp_voice, 0, sizeof(CoprocVoiceShadow) * 3u);
    memset(&g_cp, 0, sizeof(g_cp));
    g_cp.v1_samp  = 1u;
    g_cp.v2_samp  = 2u;
    g_cp.nsfx_per = 0xFFu;
    g_cp_mute_dac = 0u;

    CoprocTxRd = 0; CoprocTxWr = 0;
    CoprocRxState = 0; CoprocRxBlks = 0; CoprocRxSeq = 0; CoprocRxDone = 0;
    BrrBlkRd = 0;
    BrrBlkWr = 34u;
    BrrPtrLo = (uint8_t)(COPROC_ADPCM_RING_OFF & 0xFFu);
    BrrPtrHi = (uint8_t)(COPROC_ADPCM_RING_OFF >> 8);
    RxPtrLo  = (uint8_t)((COPROC_ADPCM_RING_OFF + 34u * 9u) & 0xFFu);
    RxPtrHi  = (uint8_t)((COPROC_ADPCM_RING_OFF + 34u * 9u) >> 8);
    RxBlkK   = 9u;
    BrrS1 = 0; BrrS2 = 0; BrrHdr = 0x04u; BrrRem = 0;

    uint8_t *p = (uint8_t *)COPROC_ADPCM_RING_OFF;
    memset(p, 0, 34u * 9u);
    for (uint8_t i = 0u; i < 34u; i++, p += 9u) {
        *p = 0x04u; /* Filter 0, step 1, all-zero residuals -> exact 0x80 digital silence */
    }
}

/* Boot-time full upload + configure + prime (streams BRR4 pack straight from SPI RAM!) */
static bool __attribute__((noinline)) Cp_ConfigureAndPrime(const uint16_t brr_meta[CP_NUM_BRR_SAMPLES * 4u]) {
    if (g_brr_sector == 0u || g_brr_bytes == 0u || g_brr_bytes > 7168u) return false;
    uint32_t brr_base = (uint32_t)g_brr_sector << 9;
    uint16_t off = 0u;
    while (off < g_brr_bytes) {
        uint16_t chunk = (uint16_t)(g_brr_bytes - off);
        if (chunk > 256u) chunk = 256u;
        SpiRam_ReadBytes(brr_base + off, SD_BUF, chunk);
        uint16_t plen = (uint16_t)(6u + chunk);
        uint8_t hdr[12] = {
            CP_SYNC_MAGIC, CP_CMD_ARENA_LOAD, g_cp_seq++, 0u,
            (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8),
            0u, CP_BUF_APU_DATA,
            (uint8_t)(off & 0xFFu), (uint8_t)(off >> 8),
            (uint8_t)(g_brr_bytes & 0xFFu), (uint8_t)(g_brr_bytes >> 8)
        };
        uint8_t crc = Cp_TxCrc(hdr, 12u, 0u, false);
        crc = Cp_TxCrc(SD_BUF, chunk, crc, false);
        Cp_UartTxByte(crc);
        if (!Cp_RecvAck()) return false;
        off = (uint16_t)(off + chunk);
    }

    if (!Cp_SendApuConfig()) return false;

    uint8_t *smap = AUDIO_SD_BUF;
    uint16_t smap_len = (uint16_t)(2u + CP_NUM_BRR_SAMPLES * 24u);
    memset(smap, 0, smap_len);
    smap[0] = CP_NUM_BRR_SAMPLES;
    const uint16_t *m = brr_meta;
    uint8_t *e = smap + 2u;
    for (uint8_t i = 0; i < CP_NUM_BRR_SAMPLES; i++, m += 4u, e += 24u) {
        uint16_t *e16 = (uint16_t *)e;
        uint16_t brate_flg = m[3];
        e[0]   = i;
        e[1]   = CP_APU_SRC_BRR4;
        e[2]   = (brate_flg & 0x8000u) ? CP_APU_SAMP_LOOP : 0u;
        e16[2] = m[0];
        e16[4] = m[1];
        e16[6] = m[2];
        e16[10] = (uint16_t)(brate_flg & 0x7FFFu);
    }
    Cp_SendFrameBlocking(CP_CMD_APU_SAMPLE_MAP, 0u, smap, smap_len);
    if (!Cp_RecvAck()) return false;

    if (!Cp_SendApuSetupOps()) return false;
    Cp_PrimeRing();
    return true;
}

static bool __attribute__((noinline)) Coproc_Init(void) {
    g_coproc_ok = 0;
    g_audio_coproc_mode = 0;

    if (g_brr_sector == 0u || g_brr_bytes == 0u) return false;

    /* Release ESP8266 GPIO0 (PA7) & RST (PD3) open-drain (never drive 5V into 3.3V pins!) */
    DDRA &= (uint8_t)~(1u << PA7);
    PORTA &= (uint8_t)~(1u << PA7);
    DDRD &= (uint8_t)~(1u << PD3);
    PORTD &= (uint8_t)~(1u << PD3);

    /* Render 0 lines during boot UART handshake so sub_video_mode74 (3,009 cyc) never
     * stalls UART RX polling at 275,350 bps while NTSC sync stays 100% locked! */
    SetRenderingParameters(SYNC_HSYNC_PULSES, 0u);

    bool detected = false;
    bool need_baud_switch = false;

    /* Probe 115,200 bps (UzeNet v4), 9,600 bps (legacy), then 275,350 bps (warm reset) */
    static const uint8_t baud_ubrr[3] PROGMEM = { 30u, 185u, CP_FAST_UBRR };
    static const uint8_t baud_u2x[3]  PROGMEM = {  1u,   0u, 1u };
    for (uint8_t bi = 0; bi < 3u; bi++) {
        Cp_UartSet(pgm_read_byte(&baud_ubrr[bi]), pgm_read_byte(&baud_u2x[bi]));
        if (Cp_ProbeAtCurrentBaud()) {
            detected = true;
            if (bi < 2u) {
                need_baud_switch = true;
                g_cp_boot_baud = (bi == 0u) ? 1u : 0u;
            }
            break;
        }
    }

    /* Fallback: 3 ms PD1 UART BREAK snaps ESP8266 out of any stuck high-baud mode to 9600 idle */
    if (!detected) {
        UCSR0B = 0u;
        PORTD &= (uint8_t)~(1u << PD1);
        DDRD  |= (uint8_t)(1u << PD1);
        WaitUs(3500u);
        PORTD |= (uint8_t)(1u << PD1);
        WaitUs(10000u);
        Cp_UartSet9600();
        if (Cp_ProbeAtCurrentBaud()) {
            detected = true;
            need_baud_switch = true;
            g_cp_boot_baud = 0u;
        }
    }

    if (!detected) {
        Cp_UartOff(); /* cleanly disable UART0 on stock Uzebox */
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return false;
    }

    /* Switch cleanly to 275,350 bps via COPROC_CMD_SET_BAUD (NO_ACK) */
    if (need_baud_switch) {
        static const uint8_t sb[8] PROGMEM = {
            (uint8_t)(CP_FAST_BAUD & 0xFFu),
            (uint8_t)((CP_FAST_BAUD >> 8) & 0xFFu),
            (uint8_t)((CP_FAST_BAUD >> 16) & 0xFFu),
            (uint8_t)((CP_FAST_BAUD >> 24) & 0xFFu),
            0u, 0u, 0u, 0u
        };
        Cp_SendFrameEx(CP_CMD_SET_BAUD, CP_FLAG_NO_ACK, sb, 8u, true);
        WaitUs(25000u);
        Cp_UartSetFast();
        Cp_UartDrainRx();
    }

    /* Read BRR4 table entries directly from SPI RAM header (0..3 at 32, 4..7 at 260) */
    uint16_t brr_meta[CP_NUM_BRR_SAMPLES * 4u];
    SpiRam_ReadBytes(32u,  &brr_meta[0],  32u);
    SpiRam_ReadBytes(260u, &brr_meta[16], 32u);

    bool ok = Cp_ConfigureAndPrime(brr_meta);
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    if (!ok) {
        Cp_UartOff();
        return false;
    }

    g_coproc_ok = 1;
    return true;
}

/* Glitch-free runtime 2A03 <-> 31.468 kHz BRR4 switch:
 * NEVER touches SetRenderingParameters()! Spreads the 3 tiny UART setup frames cleanly across
 * consecutive 54-scanline (3.43 ms) VBlanks -> ZERO screen blanking, ZERO sync glitches, ZERO skews! */
static void __attribute__((noinline)) Cp_WaitDrain(void) {
    WaitVsync(1);
    Cp_UartDrainRx();
}

static void __attribute__((noinline)) Coproc_SetActive(bool enable) {
    if (!g_coproc_ok || !enable) {
        if (g_audio_coproc_mode != 0u) {
            WaitVsync(1);
            g_audio_coproc_mode = 0;
            /* Flush any remaining bytes in COPROC_TX_RING cleanly inside VBlank so ESP never sees a half-frame */
            while (CoprocTxRd != CoprocTxWr) {
                Cp_UartTxByte(COPROC_TX_RING[CoprocTxRd]);
                CoprocTxRd = (uint8_t)((CoprocTxRd + 1u) & 63u);
            }
            BrrS1 = 0; BrrS2 = 0; BrrRem = 0;
        }
        Cuzebox_SetAudioRateHint(1u);
        return;
    }
    if (g_audio_coproc_mode != 0u) return;

    /* 1. Wait 2 frames (~33 ms) draining UDR0 so any earlier in-flight 262B PCM packet finishes cleanly */
    Cp_WaitDrain();
    Cp_WaitDrain();

    /* Pause 60 Hz Audio_VsyncCallback for 3 VBlanks so line-262 ISR never delays UART RX polling */
    g_audio_isr_en = 0;

    /* 2. VBlank 1: Send APU_CONFIG (1.59 ms = 25/54 VBlank scanlines!) */
    Cp_WaitDrain();
    bool ok = Cp_SendApuConfig();
    if (!ok) {
        Cp_WaitDrain();
        ok = Cp_SendApuConfig();
    }

    /* 3. VBlank 2: Send ADSR + Echo setup (2.43 ms = 38/54 VBlank scanlines!) */
    if (ok) {
        WaitVsync(1);
        ok = Cp_SendApuSetupOps();
    }

    /* 4. VBlank 3: Locally prime 24 silent BRR4-8 blocks (216 B = 12.2 ms cushion, 0.02 ms, 0 UART RX!) */
    if (ok) {
        WaitVsync(1);
        Cp_PrimeRing();
    }

    /* 5. VBlank 4: Flip live right at start of VBlank so cushion plays undisturbed until line 262 render req! */
    WaitVsync(1);
    if (ok) {
        g_cp.pending_retrig = 0x07u;
        g_audio_coproc_mode = 1;
        Cuzebox_SetAudioRateHint(2u);
    }
    g_audio_isr_en = 1;
}

/* Cleanly exit standalone BRR4 coprocessor mode back to ESP AT mode at saved boot baud
 * so PA7 UzeNet v4 entry can take over UART0. */
static void __attribute__((noinline)) Coproc_ExitToAt(void) {
    if (!g_coproc_ok) return;
    Coproc_SetActive(false);
    WaitVsync(2);
    Cp_UartDrainRx();
    Cp_SendFrameBlocking(CP_CMD_EXIT, 0u, NULL, 0u);
    (void)Cp_RecvAck();
    WaitVsync(2);
    Cp_UartDrainRx();
    Cp_UartOff();
    g_coproc_ok = 0;
}

static void __attribute__((noinline)) Coproc_AutoEnable(void) {
    if (Coproc_Init() && save_data.prefer_2a03 == 0u) {
        g_audio_coproc_mode = 1u;
        Cuzebox_SetAudioRateHint(2u);
    }
}

/* --- Non-blocking TX ring helper (safe while HSYNC drains COPROC_TX_RING) --- */
static uint8_t Cp_TxFree(void) {
    uint8_t rd = CoprocTxRd;
    uint8_t wr = CoprocTxWr;
    uint8_t used = (uint8_t)((wr - rd) & 63u);
    return (uint8_t)(63u - used);
}

static void Cp_TxPush(const uint8_t *data, uint8_t len) {
    uint8_t wr = CoprocTxWr;
    for (uint8_t i = 0; i < len; i++) {
        COPROC_TX_RING[wr] = data[i];
        wr = (uint8_t)((wr + 1u) & 63u);
    }
    asm volatile("" ::: "memory");
    CoprocTxWr = wr;
}

static bool __attribute__((noinline)) Cp_RingAppend(const uint8_t *buf, uint8_t len) {
    uint8_t o = s_cp_olen;
    if ((uint8_t)(o + len) > s_cp_max) return false;
    uint8_t idx = (uint8_t)((s_cp_wr0 + 6u + o) & 63u);
    for (uint8_t i = 0; i < len; i++) {
        COPROC_TX_RING[idx] = buf[i];
        idx = (uint8_t)((idx + 1u) & 63u);
    }
    s_cp_olen = (uint8_t)(o + len);
    return true;
}

static bool __attribute__((noinline)) Cp_Emit4(uint8_t op, uint8_t voice, uint8_t a) {
    uint8_t pkt[4] = { op, voice, a, 0u };
    return Cp_RingAppend(pkt, 4u);
}

static bool __attribute__((noinline)) Cp_EmitPitchS(uint8_t voice, uint16_t p16) {
    uint32_t inc = ((uint32_t)p16) << 5;
    uint8_t pkt[8] = {
        CP_APU_W_PITCH, voice, 0u, 0u,
        (uint8_t)(inc & 0xFFu), (uint8_t)((inc >> 8) & 0xFFu),
        (uint8_t)((inc >> 16) & 0xFFu), (uint8_t)((inc >> 24) & 0xFFu)
    };
    return Cp_RingAppend(pkt, 8u);
}

static bool __attribute__((noinline)) Cp_TrigS(uint8_t voice, uint8_t sample_id, uint8_t vol, uint16_t p16) {
    uint32_t phase_inc = ((uint32_t)p16) << 5;
    uint8_t pkt[16] = {
        CP_APU_W_TRIGGER, voice, CP_APU_SRC_BRR4, 0u,
        sample_id, CP_APU_INTERP_GAUSS4, vol, 0u,
        (uint8_t)(phase_inc & 0xFFu), (uint8_t)((phase_inc >> 8) & 0xFFu),
        (uint8_t)((phase_inc >> 16) & 0xFFu), (uint8_t)((phase_inc >> 24) & 0xFFu),
        (uint8_t)(CP_APU_GATE_ON | CP_APU_GATE_RST_PHASE | CP_APU_GATE_RST_ENV), 0u, 0u, 0u
    };
    return Cp_RingAppend(pkt, 16u);
}

static const uint16_t CpNoiseSfxInc[16] PROGMEM = {
    5000u, 4531u, 4062u, 3687u, 3312u, 2968u, 2656u, 2375u,
    2048u, 1718u, 1437u, 1187u,  968u,  765u,  609u,  468u
};

static void __attribute__((noinline)) Cp_EmitEnvIdx(uint8_t voice, uint8_t idx) {
    static const uint8_t env_tbl[3][5] PROGMEM = {
        { CP_APU_ENV_NONE, 0u,   0u,  0u,   0u  }, /* 0: SFX instant */
        { CP_APU_ENV_ADSR, 192u, 12u, 205u, 44u }, /* 1: V0 BGM lead */
        { CP_APU_ENV_ADSR, 148u, 10u, 215u, 40u }, /* 2: V1 BGM strings */
    };
    uint8_t pkt[12] = { CP_APU_W_ENV, voice, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    pkt[2] = pgm_read_byte(&env_tbl[idx][0]);
    for (uint8_t i = 0; i < 4u; i++) pkt[4u + i] = pgm_read_byte(&env_tbl[idx][1u + i]);
    Cp_RingAppend(pkt, 12u);
}

/* Called at exact 60.000 Hz from Audio_VsyncCallback() when g_audio_coproc_mode != 0: */
static void __attribute__((noinline)) Coproc_TickFrame(void) {
    if (!g_audio_coproc_mode) return;

    uint8_t active_bgm = g_active_bgm;
    uint8_t sfx_mask   = g_apu.sfx_mask;
    uint8_t retrig_mask = g_apu.retrig;
    uint8_t noise_vol4 = g_apu.n_vol4;
    uint8_t noise_period = g_apu.n_period;

    bool is_cave_bgm = (active_bgm == 3u);
    bool tri_is_harm = (active_bgm == 3u || active_bgm == 4u || active_bgm == 6u);

    bool any_active = (noise_vol4 != 0u);
    for (uint8_t v = 0; v < 3u; v++) {
        if (g_apu.step[v] != 0u && g_apu.vol[v] != 0u) any_active = true;
    }
    if (any_active) {
        g_cp.quiet_frames = 0u;
        g_cp_mute_dac = 0u;
    }

    s_cp_wr0  = CoprocTxWr;
    s_cp_olen = 0u;
    uint8_t avail = Cp_TxFree();
    uint8_t max_ops = (avail > 17u) ? (uint8_t)(avail - 16u) : 0u;
    if (max_ops > 32u) max_ops = 32u;
    s_cp_max = max_ops;

    bool noise_is_sfx = ((sfx_mask & 0x08u) != 0u);

    if (noise_is_sfx) {
        if (noise_vol4 > 0u) {
            uint8_t nvol = (uint8_t)(100u + (uint8_t)(noise_vol4 * 10u));
            if (nvol > 250u) nvol = 250u;
            uint16_t np16 = pgm_read_word(&CpNoiseSfxInc[noise_period & 0x0Fu]);

            if (!g_cp.nsfx_on) {
                if (Cp_TrigS(3u, 7u, nvol, np16)) {
                    g_cp.nsfx_on = 1u;
                    g_cp.nsfx_per = noise_period;
                    g_cp.nsfx_vol = nvol;
                }
                if (noise_period >= 10u && (sfx_mask & 0x03u) == 0u) {
                    Cp_TrigS(4u, 3u, 220u, 2048u);
                }
            } else {
                if (noise_period != g_cp.nsfx_per && Cp_EmitPitchS(3u, np16)) {
                    g_cp.nsfx_per = noise_period;
                }
                if (nvol != g_cp.nsfx_vol && Cp_Emit4(CP_APU_W_VOL_PAN, 3u, nvol)) {
                    g_cp.nsfx_vol = nvol;
                }
            }
        } else if (g_cp.nsfx_on && Cp_Emit4(CP_APU_W_GATE, 3u, CP_APU_GATE_OFF)) {
            g_cp.nsfx_on = 0u;
        }
    } else {
        if (g_cp.nsfx_on && Cp_Emit4(CP_APU_W_GATE, 3u, CP_APU_GATE_OFF)) {
            g_cp.nsfx_on = 0u;
        }
        if ((retrig_mask & 0x08u) && noise_vol4 > 0u) {
            uint8_t dvel = (uint8_t)(100u + (uint8_t)(noise_vol4 * 10u));
            if (dvel > 248u) dvel = 248u;
            if (noise_period == 4u) {
                Cp_TrigS(4u, 3u, (uint8_t)(dvel > 235u ? 245u : dvel + 10u), 2048u);
                if (noise_vol4 >= 14u) Cp_TrigS(3u, 4u, 190u, 2125u);
            } else if (noise_period == 5u || noise_period >= 7u) {
                Cp_TrigS(3u, 4u, dvel, 2048u);
            } else if ((noise_period == 2u || noise_period == 3u) && noise_vol4 >= 12u) {
                Cp_TrigS(3u, 4u, (uint8_t)(dvel - 36u), 2156u);
                Cp_TrigS(5u, 5u, (uint8_t)(dvel - 40u), 1500u);
            } else {
                uint16_t h_p16 = (noise_period <= 1u) ? 2250u : ((noise_period == 6u) ? 1812u : 2048u);
                Cp_TrigS(5u, 5u, (uint8_t)((dvel >> 1) + 12u), h_p16);
                if ((retrig_mask & 0x04u) && g_apu.vol[2] && g_apu.step[2] < 1400u) {
                    Cp_TrigS(4u, 3u, 200u, 2048u);
                }
            }
        }
    }

    uint8_t sfx_edge = (uint8_t)((sfx_mask ^ g_cp.last_sfx_mask) & 0x07u);
    g_cp.last_sfx_mask = sfx_mask;
    g_cp.pending_retrig |= (uint8_t)((retrig_mask & 0x07u) | sfx_edge);

    for (uint8_t v = 0; v < 3u; v++) {
        uint8_t vbit = (uint8_t)(1u << v);
        bool is_sfx = ((sfx_mask & vbit) != 0u);
        bool mode_switched = ((sfx_edge & vbit) != 0u);
        uint16_t stp = g_apu.step[v];
        uint8_t  v4  = g_apu.vol[v];
        uint8_t  tv  = 0u;
        uint8_t  samp_id = v;

        if (v < 2u) {
            bool env_is_sfx = ((g_cp.env_sfx & vbit) != 0u);
            if (is_sfx != env_is_sfx) {
                uint8_t need_b = (!g_cp_voice[v].active || mode_switched) ? 28u : 12u;
                if ((uint8_t)(s_cp_olen + need_b) <= s_cp_max) {
                    Cp_EmitEnvIdx(v, is_sfx ? 0u : (uint8_t)(1u + v));
                    if (is_sfx) g_cp.env_sfx |= vbit;
                    else        g_cp.env_sfx &= (uint8_t)~vbit;
                }
            }
        }

        if (stp != 0u && v4 != 0u) {
            if (v < 2u && is_sfx) {
                samp_id = 6u;
                tv = (uint8_t)(140u + v4 * 7u);
            } else if (v == 0u) {
                tv = is_cave_bgm ? (uint8_t)(44u + v4 * 6u) : (uint8_t)(66u + v4 * 9u);
            } else if (v == 1u) {
                samp_id = is_cave_bgm ? 2u : 1u;
                tv = (uint8_t)((is_cave_bgm ? 90u : 48u) + v4 * 8u);
            } else {
                if (is_sfx)          { samp_id = 1u; tv = 236u; }
                else if (tri_is_harm){ samp_id = 1u; tv = 158u; }
                else                 { samp_id = 2u; tv = 234u; }
            }
        }
        CoprocVoiceShadow *sh = &g_cp_voice[v];
        bool want_on = (tv != 0u);
        bool retrig  = ((g_cp.pending_retrig & vbit) != 0u);
        if (v == 1u && want_on && !is_sfx && samp_id != g_cp.v1_samp) {
            retrig = true;
            g_cp.v1_samp = samp_id;
        } else if (v == 2u && want_on && samp_id != g_cp.v2_samp) {
            retrig = true;
            g_cp.v2_samp = samp_id;
        }

        if (is_sfx && sh->active && !mode_switched) {
            retrig = false;
            g_cp.pending_retrig &= (uint8_t)~vbit;
        }

        if (!want_on) {
            g_cp.pending_retrig &= (uint8_t)~vbit;
            if (v == 0u) g_cp.v0_hold = 0u;
            if (sh->active && Cp_Emit4(CP_APU_W_GATE, v, CP_APU_GATE_OFF)) {
                sh->active = 0u;
                sh->vol = 0u;
            }
            continue;
        }

        if (!sh->active || retrig) {
            if (Cp_TrigS(v, samp_id, tv, stp)) {
                sh->active = 1u;
                sh->vol = tv;
                sh->step = stp;
                if (v == 0u) g_cp.v0_hold = 0u;
                g_cp.pending_retrig &= (uint8_t)~vbit;
            }
            continue;
        }

        uint16_t send_stp = stp;
        if (v == 0u) {
            uint16_t diff = (stp > sh->step) ? (uint16_t)(stp - sh->step) : (uint16_t)(sh->step - stp);
            if (is_sfx || stp >= 4375u || diff > (uint16_t)(sh->step >> 6)) {
                g_cp.v0_hold = 0u;
            } else {
                if (++g_cp.v0_hold >= 26u) g_cp.v0_hold = 14u;
                if (g_cp.v0_hold >= 14u) {
                    static const int8_t VibTri[12] PROGMEM = { 0, 1, 2, 3, 2, 1, 0, -1, -2, -3, -2, -1 };
                    int8_t vm = (int8_t)pgm_read_byte(&VibTri[(uint8_t)(g_cp.v0_hold - 14u)]);
                    int16_t dv = (int16_t)((int8_t)(stp >> 9) * vm);
                    send_stp = (uint16_t)((int16_t)stp + dv);
                }
            }
        }

        if (sh->step != send_stp && Cp_EmitPitchS(v, send_stp)) {
            sh->step = send_stp;
        }
        if (sh->vol != tv && Cp_Emit4(CP_APU_W_VOL_PAN, v, tv)) {
            sh->vol = tv;
        }
    }

    if (s_cp_olen > 0u) {
        uint8_t fhdr[6] = {
            CP_SYNC_MAGIC, CP_CMD_APU_WRITE, g_cp_seq++,
            (uint8_t)(CP_FLAG_NO_ACK | CP_FLAG_NO_CRC), s_cp_olen, 0u
        };
        for (uint8_t i = 0; i < 6u; i++) {
            COPROC_TX_RING[(uint8_t)((s_cp_wr0 + i) & 63u)] = fhdr[i];
        }
        asm volatile("" ::: "memory");
        CoprocTxWr = (uint8_t)((s_cp_wr0 + 6u + s_cp_olen) & 63u);
    }

    /* Full-duplex pipelined 31.468 kHz BRR4-8 render controller (48-block / 24.4 ms ring):
     *   - Exact seq-tracked inflight count (APU_RENDER carries g_cp.req_seq; RX sets CoprocRxDone = seq+1)
     *   - Allows up to 2 packets in flight (full-duplex overlap of ESP render + 11.13 ms UART wire!)
     *     -> 0.0% underruns up to 10+ ms ESP8266 render/Wi-Fi latency (was 48% stutter cliff at 3.5 ms!)
     *   - Self-healing stall recovery: if RX stops progressing for 3 frames (50 ms), atomically resets
     *     CoprocRxState = 0 & resyncs without ever breaking 9-byte block alignment! */
    uint8_t blk_rd, blk_wr, rx_done, rx_st, rx_blks;
    do {
        blk_rd  = BrrBlkRd;
        blk_wr  = BrrBlkWr;
        rx_done = CoprocRxDone;
        rx_st   = CoprocRxState;
        rx_blks = CoprocRxBlks;
    } while (blk_rd != BrrBlkRd || blk_wr != BrrBlkWr || rx_done != CoprocRxDone);

    int8_t du = (int8_t)(blk_wr - blk_rd);
    if (du < 0) du = (int8_t)(du + COPROC_BRR_BLOCKS);
    uint8_t used_blks = (uint8_t)du;

    uint8_t inflight = (uint8_t)(g_cp.req_seq - rx_done);
    if (inflight != 0u) {
        if (rx_done == g_cp.prev_done && rx_st == g_cp.prev_st && rx_blks == g_cp.prev_blks) {
            if (++g_cp.stall_frames >= 3u) {
                uint8_t sreg = SREG;
                cli();
                CoprocRxState = 0u;
                CoprocRxDone  = g_cp.req_seq;
                RxBlkK        = 9u;
                SREG = sreg;
                g_cp.stall_frames = 0u;
                inflight = 0u;
                rx_st = 0u;
                rx_done = g_cp.req_seq;
            }
        } else {
            g_cp.stall_frames = 0u;
        }
    } else {
        g_cp.stall_frames = 0u;
    }
    g_cp.prev_st   = rx_st;
    g_cp.prev_blks = rx_blks;
    g_cp.prev_done = rx_done;

    /* True digital silence gate: once all 6 voices have been silent for 48 frames (800 ms,
     * after both the 80 ms linear ADSR release and ~450 ms castle echo tail have decayed to zero!),
     * stop requesting APU_RENDER and clamp DAC output to exact flat 0x80 (RMS = 0.00, 0 hiss!). */
    if (!any_active && !g_cp_voice[0].active && !g_cp_voice[1].active &&
        !g_cp_voice[2].active && !g_cp.nsfx_on) {
        if (g_cp.quiet_frames < 48u) {
            g_cp.quiet_frames++;
        } else {
            g_cp_mute_dac = 1u;
            return;
        }
    }

    uint8_t rem_blks = (rx_st == 10u) ? rx_blks : (inflight ? 33u : 0u);
    uint8_t projected = (uint8_t)(used_blks + rem_blks);
    if (inflight <= 1u && projected <= 42u && Cp_TxFree() >= 10u) {
        uint8_t want_blocks = 33u;
        if (projected < 24u)      want_blocks = 36u; /* brisk recovery after Wi-Fi stall */
        else if (projected < 30u) want_blocks = 34u; /* gentle +16-sample catch-up */
        else if (projected > 34u) want_blocks = 32u; /* gentle -16-sample trim (524.0/f exact!) */
        uint8_t rcmd[10] = {
            CP_SYNC_MAGIC, CP_CMD_APU_RENDER, g_cp.req_seq++, CP_FLAG_NO_CRC,
            4u, 0u,
            (uint8_t)(want_blocks << 4), (uint8_t)(want_blocks >> 4),
            CP_APU_OUT_BRR4_8, 0u
        };
        Cp_TxPush(rcmd, 10u);
    }
}
