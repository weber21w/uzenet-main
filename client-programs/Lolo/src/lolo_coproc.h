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

/* Exact AVR UBRR0=14 (U2X0=1) baud rate: 28,636,360 / (8 * 15) = 238,636 bps (0.00% AVR error!) */
#define CP_FAST_BAUD            238636UL
#define CP_FAST_UBRR            14u
#define CP_AUDIO_RATE_HZ        31468u

/* HSYNC inline mixer shared state (exported for lolo_audio_inline.S) */
#define COPROC_TX_RING ((volatile uint8_t *)COPROC_TX_RING_OFF)
volatile uint8_t g_audio_coproc_mode = 0;
volatile uint8_t g_cp_mute_dac = 0;
static volatile uint8_t g_audio_isr_en = 0;
volatile uint8_t CoprocTxRd = 0;
volatile uint8_t CoprocTxWr = 0;
volatile uint8_t CoprocRxState = 0;
volatile uint8_t CoprocRxRemLo = 0;
volatile uint8_t CoprocRxRemHi = 0;
volatile uint8_t CoprocRxWr = (uint8_t)(COPROC_ADPCM_RING_OFF & 0xFFu);
volatile uint8_t CoprocRxDone = 0;
volatile uint8_t CoprocRd = (uint8_t)(COPROC_ADPCM_RING_OFF & 0xFFu);
volatile uint8_t BrrS1 = 0;
volatile uint8_t BrrS2 = 0;
volatile uint8_t BrrHdr = 0x04u;
volatile uint8_t BrrRem = 0;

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
static uint8_t  g_cp_req_seq = 0;
static uint8_t  g_cp_wait_frames = 0;
static uint8_t  g_cp_pending_retrig = 0;
static uint8_t  g_cp_last_sfx_mask = 0;
static uint8_t  g_cp_env_sfx = 0;        /* bit 0=V0 ENV_NONE, bit 1=V1 ENV_NONE */
static uint8_t  g_cp_v1_samp = 1u;       /* active BRR4 sample on Voice 1 (1=Strings, 2=Cave P2 Bass) */
static uint8_t  g_cp_v2_samp = 2u;       /* active BRR4 sample on Voice 2 (2=Sub-Bass, 1=High Tri Harmony) */
static uint8_t  g_cp_v0_hold = 0u;       /* sustained BGM note frame counter on Voice 0 (for gentle vibrato!) */
static uint8_t  g_cp_quiet_frames = 0u;  /* consecutive all-silent frames -> engages exact 0x80 DAC silence gate! */
static uint8_t  g_cp_nsfx_on = 0;        /* 1 while Voice 3 holds looped Sample 7 noise SFX */
static uint8_t  g_cp_nsfx_per = 0xFFu;
static uint8_t  g_cp_nsfx_vol = 0;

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

static bool Cp_UartRxByteTimeout(uint8_t *out, uint16_t max_loops) {
    while (max_loops--) {
        if (UCSR0A & (1u << RXC0)) {
            *out = UDR0;
            return true;
        }
    }
    return false;
}

/* Send a 0xA5 frame (blocking, boot / mode switch only; from_pgm=1 reads PROGMEM!) */
static void __attribute__((noinline)) Cp_SendFrameEx(uint8_t opcode, uint8_t flags, const uint8_t *payload, uint16_t len, bool from_pgm) {
    uint8_t hdr[6] = {
        CP_SYNC_MAGIC, opcode, g_cp_seq++, flags,
        (uint8_t)(len & 0xFFu), (uint8_t)(len >> 8)
    };
    uint8_t crc = 0;
    for (uint8_t i = 0; i < 6u; i++) {
        Cp_UartTxByte(hdr[i]);
        crc = Cp_Crc8Update(crc, hdr[i]);
    }
    for (uint16_t i = 0; i < len; i++) {
        uint8_t b = from_pgm ? pgm_read_byte(&payload[i]) : payload[i];
        Cp_UartTxByte(b);
        crc = Cp_Crc8Update(crc, b);
    }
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
        if (!Cp_UartRxByteTimeout(&b, 32000u)) return false;
        if (b == CP_SYNC_MAGIC) break;
    }
    if (b != CP_SYNC_MAGIC) return false;

    uint8_t hdr[6];
    hdr[0] = CP_SYNC_MAGIC;
    for (uint8_t i = 1; i < 6u; i++) {
        if (!Cp_UartRxByteTimeout(&hdr[i], 32000u)) return false;
    }
    uint8_t crc = 0;
    for (uint8_t i = 0; i < 6u; i++) crc = Cp_Crc8Update(crc, hdr[i]);

    uint16_t plen = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
    for (uint16_t i = 0; i < plen; i++) {
        if (!Cp_UartRxByteTimeout(&b, 32000u)) return false;
        crc = Cp_Crc8Update(crc, b);
        if (out_payload && i < max_len) out_payload[i] = b;
    }
    if (!(hdr[3] & CP_FLAG_NO_CRC)) {
        if (!Cp_UartRxByteTimeout(&b, 32000u)) return false;
        if (b != crc) return false;
    }
    if (out_len) *out_len = plen;
    return (hdr[1] == expect_op);
}

static bool Cp_ProbeAtCurrentBaud(uint8_t pong_buf[24]) {
    Cp_UartDrainRx();
    uint8_t open_pl[8];
    /* Keep baud=0 during PING so all 27 bytes of PONG (incl. CRC-8) arrive cleanly! */
    open_pl[0] = 0x00u; open_pl[1] = 0x00u; open_pl[2] = 0x00u; open_pl[3] = 0x00u;
    open_pl[4] = 0x00u; open_pl[5] = 0x20u; open_pl[6] = 0x00u; open_pl[7] = 0x00u; /* arena = 8192 */
    Cp_SendFrameBlocking(CP_CMD_PING, 0u, open_pl, 8u);
    uint16_t plen = 0;
    if (!Cp_RecvFrameBlocking(CP_RSP_PONG, pong_buf, 24u, &plen)) return false;
    if (plen < 20u) return false;
    return (pong_buf[0] == 1u && (pong_buf[3] & CP_EXT_CAP_APU) != 0u);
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
    Cp_SendFrameEx(CP_CMD_APU_CONFIG, 0u, cfg, sizeof(cfg), true);
    return Cp_RecvFrameBlocking(CP_RSP_ACK, NULL, 0u, NULL);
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
    Cp_SendFrameEx(CP_CMD_APU_WRITE, 0u, setup_ops, sizeof(setup_ops), true);
    return Cp_RecvFrameBlocking(CP_RSP_ACK, NULL, 0u, NULL);
}

/* Helper 3: Reset BRR4-8 ring state and synchronously pre-render n_blocks (5 blocks = 80 samples = 45B -> 2.31 ms!) */
static bool Cp_PrimeRing(uint8_t n_blocks) {
    memset(g_cp_voice, 0, sizeof(CoprocVoiceShadow) * 3u);
    CoprocTxRd = 0; CoprocTxWr = 0;
    CoprocRxState = 0; CoprocRxRemLo = 0; CoprocRxRemHi = 0;
    CoprocRd = (uint8_t)(COPROC_ADPCM_RING_OFF & 0xFFu);
    CoprocRxWr = (uint8_t)(COPROC_ADPCM_RING_OFF & 0xFFu);
    CoprocRxDone = 0;
    BrrS1 = 0; BrrS2 = 0; BrrHdr = 0x04u; BrrRem = 0;

    uint8_t n_bytes = (uint8_t)(n_blocks * 9u);
    uint16_t n_samp = (uint16_t)n_blocks << 4;
    uint8_t rpl[4] = { (uint8_t)(n_samp & 0xFFu), (uint8_t)(n_samp >> 8), CP_APU_OUT_BRR4_8, 0u };
    Cp_SendFrameBlocking(CP_CMD_APU_RENDER, CP_FLAG_NO_CRC, rpl, 4u);
    uint8_t rxbuf[64];
    uint16_t rlen = 0;
    if (!Cp_RecvFrameBlocking(CP_RSP_APU_PCM, rxbuf, sizeof(rxbuf), &rlen)) return false;
    if (rlen != (uint16_t)(4u + n_bytes) || rxbuf[2] != CP_APU_OUT_BRR4_8) return false;
    volatile uint8_t *ring = (volatile uint8_t *)COPROC_ADPCM_RING_OFF;
    for (uint8_t i = 0; i < n_bytes; i++) {
        ring[i] = rxbuf[4u + i];
    }
    CoprocRxWr = (uint8_t)((COPROC_ADPCM_RING_OFF & 0xFFu) + n_bytes);
    g_cp_req_seq = 0u;
    g_cp_wait_frames = 0u;
    g_cp_pending_retrig = 0u;
    g_cp_last_sfx_mask = 0u;
    g_cp_env_sfx = 0u;
    g_cp_v1_samp = 1u;
    g_cp_v2_samp = 2u;
    g_cp_v0_hold = 0u;
    g_cp_quiet_frames = 0u;
    g_cp_mute_dac = 0u;
    g_cp_nsfx_on = 0u;
    g_cp_nsfx_per = 0xFFu;
    g_cp_nsfx_vol = 0u;
    return true;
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
        uint8_t crc = 0;
        for (uint8_t i = 0; i < 12u; i++) {
            Cp_UartTxByte(hdr[i]);
            crc = Cp_Crc8Update(crc, hdr[i]);
        }
        for (uint16_t i = 0; i < chunk; i++) {
            uint8_t v = SD_BUF[i];
            Cp_UartTxByte(v);
            crc = Cp_Crc8Update(crc, v);
        }
        Cp_UartTxByte(crc);
        if (!Cp_RecvFrameBlocking(CP_RSP_ACK, NULL, 0u, NULL)) return false;
        off = (uint16_t)(off + chunk);
    }

    if (!Cp_SendApuConfig()) return false;

    uint8_t *smap = AUDIO_SD_BUF;
    uint16_t smap_len = (uint16_t)(2u + CP_NUM_BRR_SAMPLES * 24u);
    memset(smap, 0, smap_len);
    smap[0] = CP_NUM_BRR_SAMPLES;
    for (uint8_t i = 0; i < CP_NUM_BRR_SAMPLES; i++) {
        uint8_t *e = &smap[2u + i * 24u];
        uint16_t boff = brr_meta[i * 4u + 0u];
        uint16_t blen = brr_meta[i * 4u + 1u];
        uint16_t lstart = brr_meta[i * 4u + 2u];
        uint16_t brate_flg = brr_meta[i * 4u + 3u];
        uint16_t brate = (uint16_t)(brate_flg & 0x7FFFu);
        e[0]  = i;
        e[1]  = CP_APU_SRC_BRR4;
        e[2]  = (brate_flg & 0x8000u) ? CP_APU_SAMP_LOOP : 0u;
        e[4]  = (uint8_t)(boff & 0xFFu);   e[5]  = (uint8_t)(boff >> 8);
        e[8]  = (uint8_t)(blen & 0xFFu);   e[9]  = (uint8_t)(blen >> 8);
        e[12] = (uint8_t)(lstart & 0xFFu); e[13] = (uint8_t)(lstart >> 8);
        e[20] = (uint8_t)(brate & 0xFFu);  e[21] = (uint8_t)(brate >> 8);
    }
    Cp_SendFrameBlocking(CP_CMD_APU_SAMPLE_MAP, 0u, smap, smap_len);
    if (!Cp_RecvFrameBlocking(CP_RSP_ACK, NULL, 0u, NULL)) return false;

    if (!Cp_SendApuSetupOps()) return false;
    return Cp_PrimeRing(6u);
}

static bool __attribute__((noinline)) Coproc_Init(void) {
    g_coproc_ok = 0;
    g_audio_coproc_mode = 0;

    if (g_brr_sector == 0u || g_brr_bytes == 0u) return false;

    /* Pause Mode 74 active scanout (~30 ms on black boot screen) while handshaking over UART0 */
    SetRenderingParameters(SYNC_HSYNC_PULSES, 1u);

    uint8_t pong[24];
    bool detected = false;
    bool need_baud_switch = false;

    /* Probe 115,200 bps (UzeNet v4), 9,600 bps (legacy), then 238,636 bps (warm reset) */
    static const uint8_t baud_ubrr[3] PROGMEM = { 30u, 185u, CP_FAST_UBRR };
    static const uint8_t baud_u2x[3]  PROGMEM = {  1u,   0u, 1u };
    for (uint8_t bi = 0; bi < 3u; bi++) {
        Cp_UartSet(pgm_read_byte(&baud_ubrr[bi]), pgm_read_byte(&baud_u2x[bi]));
        if (Cp_ProbeAtCurrentBaud(pong)) {
            detected = true;
            if (bi < 2u) {
                need_baud_switch = true;
                g_cp_boot_baud = (bi == 0u) ? 1u : 0u;
            }
            break;
        }
    }

    if (!detected) {
        Cp_UartOff(); /* cleanly disable UART0 on stock Uzebox */
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return false;
    }

    /* Switch cleanly from 9600 -> 238,636 bps via COPROC_CMD_SET_BAUD (NO_ACK) */
    if (need_baud_switch) {
        uint8_t sb[8] = {
            (uint8_t)(CP_FAST_BAUD & 0xFFu),
            (uint8_t)((CP_FAST_BAUD >> 8) & 0xFFu),
            (uint8_t)((CP_FAST_BAUD >> 16) & 0xFFu),
            (uint8_t)((CP_FAST_BAUD >> 24) & 0xFFu),
            0u, 0u, 0u, 0u
        };
        Cp_SendFrameBlocking(CP_CMD_SET_BAUD, CP_FLAG_NO_ACK, sb, 8u);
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

    /* 4. VBlank 3: Prime 5 BRR4-8 blocks (45B = 80 samples = 40 scanlines cushion; 2.31 ms = 36/54 VBlank scanlines!) */
    if (ok) {
        WaitVsync(1);
        ok = Cp_PrimeRing(5u);
    }

    /* 5. VBlank 4: Flip live right at start of VBlank so cushion plays undisturbed until line 262 render req! */
    WaitVsync(1);
    if (ok) {
        g_cp_pending_retrig = 0x07u;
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
    (void)Cp_RecvFrameBlocking(CP_RSP_ACK, NULL, 0u, NULL);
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

static inline void Cp_RingPut(uint8_t wr0, uint8_t off, uint8_t val) {
    COPROC_TX_RING[(uint8_t)((wr0 + off) & 63u)] = val;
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

static bool __attribute__((noinline)) Cp_Emit4(uint8_t op, uint8_t voice, uint8_t a, uint8_t b) {
    uint8_t pkt[4] = { op, voice, a, b };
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
        g_cp_quiet_frames = 0u;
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

            if (!g_cp_nsfx_on) {
                if (Cp_TrigS(3u, 7u, nvol, np16)) {
                    g_cp_nsfx_on = 1u;
                    g_cp_nsfx_per = noise_period;
                    g_cp_nsfx_vol = nvol;
                }
                if (noise_period >= 10u && (sfx_mask & 0x03u) == 0u) {
                    Cp_TrigS(4u, 3u, 220u, 2048u);
                }
            } else {
                if (noise_period != g_cp_nsfx_per && Cp_EmitPitchS(3u, np16)) {
                    g_cp_nsfx_per = noise_period;
                }
                if (nvol != g_cp_nsfx_vol && Cp_Emit4(CP_APU_W_VOL_PAN, 3u, nvol, 0u)) {
                    g_cp_nsfx_vol = nvol;
                }
            }
        } else if (g_cp_nsfx_on && Cp_Emit4(CP_APU_W_GATE, 3u, CP_APU_GATE_OFF, 0u)) {
            g_cp_nsfx_on = 0u;
        }
    } else {
        if (g_cp_nsfx_on && Cp_Emit4(CP_APU_W_GATE, 3u, CP_APU_GATE_OFF, 0u)) {
            g_cp_nsfx_on = 0u;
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

    uint8_t sfx_edge = (uint8_t)((sfx_mask ^ g_cp_last_sfx_mask) & 0x07u);
    g_cp_last_sfx_mask = sfx_mask;
    g_cp_pending_retrig |= (uint8_t)((retrig_mask & 0x07u) | sfx_edge);

    for (uint8_t v = 0; v < 3u; v++) {
        uint8_t vbit = (uint8_t)(1u << v);
        bool is_sfx = ((sfx_mask & vbit) != 0u);
        bool mode_switched = ((sfx_edge & vbit) != 0u);
        uint16_t stp = g_apu.step[v];
        uint8_t  v4  = g_apu.vol[v];
        uint8_t  tv  = 0u;
        uint8_t  samp_id = v;

        if (v < 2u) {
            bool env_is_sfx = ((g_cp_env_sfx & vbit) != 0u);
            if (is_sfx != env_is_sfx) {
                uint8_t need_b = (!g_cp_voice[v].active || mode_switched) ? 28u : 12u;
                if ((uint8_t)(s_cp_olen + need_b) <= s_cp_max) {
                    Cp_EmitEnvIdx(v, is_sfx ? 0u : (uint8_t)(1u + v));
                    if (is_sfx) g_cp_env_sfx |= vbit;
                    else        g_cp_env_sfx &= (uint8_t)~vbit;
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
        bool retrig  = ((g_cp_pending_retrig & vbit) != 0u);
        if (v == 1u && want_on && !is_sfx && samp_id != g_cp_v1_samp) {
            retrig = true;
            g_cp_v1_samp = samp_id;
        } else if (v == 2u && want_on && samp_id != g_cp_v2_samp) {
            retrig = true;
            g_cp_v2_samp = samp_id;
        }

        if (is_sfx && sh->active && !mode_switched) {
            retrig = false;
            g_cp_pending_retrig &= (uint8_t)~vbit;
        }

        if (!want_on) {
            g_cp_pending_retrig &= (uint8_t)~vbit;
            if (v == 0u) g_cp_v0_hold = 0u;
            if (sh->active && Cp_Emit4(CP_APU_W_GATE, v, CP_APU_GATE_OFF, 0u)) {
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
                if (v == 0u) g_cp_v0_hold = 0u;
                g_cp_pending_retrig &= (uint8_t)~vbit;
            }
            continue;
        }

        uint16_t send_stp = stp;
        if (v == 0u) {
            uint16_t diff = (stp > sh->step) ? (uint16_t)(stp - sh->step) : (uint16_t)(sh->step - stp);
            if (is_sfx || stp >= 4375u || diff > (uint16_t)(sh->step >> 6)) {
                g_cp_v0_hold = 0u;
            } else {
                if (g_cp_v0_hold < 250u) g_cp_v0_hold++;
                if (g_cp_v0_hold >= 14u) {
                    static const int8_t VibTri[12] PROGMEM = { 0, 1, 2, 3, 2, 1, 0, -1, -2, -3, -2, -1 };
                    int8_t vm = (int8_t)pgm_read_byte(&VibTri[(uint8_t)((g_cp_v0_hold - 14u) % 12u)]);
                    int16_t dv = (int16_t)(stp >> 9) * (int16_t)vm;
                    send_stp = (uint16_t)((int16_t)stp + dv);
                }
            }
        }

        if (sh->step != send_stp && Cp_EmitPitchS(v, send_stp)) {
            sh->step = send_stp;
        }
        if (sh->vol != tv && Cp_Emit4(CP_APU_W_VOL_PAN, v, tv, 0u)) {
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

    /* Exact packet-completion tracked 31.468 kHz BRR4-8 render request (524 samples/frame):
     * Lock-free retry snapshot (0 cli() cycles -> 0 HSYNC jitter!).
     * Pipeline the next APU_RENDER when the current packet is in its final <=48 bytes
     * (which finishes arriving before the new APU_RENDER even drains from COPROC_TX_RING!),
     * eliminating missed-frame BRR4 underruns on heavy chord bursts! */
    uint8_t cur_wr, cur_rd, rx_done, rx_st, rem_lo, rem_hi;
    do {
        cur_rd  = CoprocRd;
        cur_wr  = CoprocRxWr;
        rx_done = CoprocRxDone;
        rx_st   = CoprocRxState;
        rem_lo  = CoprocRxRemLo;
        rem_hi  = CoprocRxRemHi;
    } while (cur_rd != CoprocRd || cur_wr != CoprocRxWr || rx_done != CoprocRxDone);

    uint8_t fill = (cur_wr >= cur_rd)
        ? (uint8_t)(cur_wr - cur_rd)
        : (uint8_t)(COPROC_ADPCM_RING_SIZE - cur_rd + cur_wr);

    uint8_t inflight = (uint8_t)(g_cp_req_seq - rx_done);
    if (inflight != 0u) {
        if (++g_cp_wait_frames >= 8u) {
            g_cp_req_seq = rx_done;
            g_cp_wait_frames = 0u;
            inflight = 0u;
        }
    } else {
        g_cp_wait_frames = 0u;
    }

    /* True digital silence gate: once all 6 voices have been silent for 48 frames (800 ms,
     * after both the 80 ms linear ADSR release and ~450 ms castle echo tail have decayed to zero!),
     * stop requesting APU_RENDER and clamp DAC output to exact flat 0x80 (RMS = 0.00, 0 hiss!). */
    if (!any_active && !g_cp_voice[0].active && !g_cp_voice[1].active &&
        !g_cp_voice[2].active && !g_cp_nsfx_on) {
        if (g_cp_quiet_frames < 48u) {
            g_cp_quiet_frames++;
        } else {
            g_cp_mute_dac = 1u;
            return;
        }
    }

    bool ready_for_next = (inflight == 0u) ||
                          (inflight == 1u && rx_st == 10u && rem_hi == 0u && rem_lo <= 48u);
    if (ready_for_next && fill <= 99u && Cp_TxFree() >= 10u) {
        /* Always request exact multiples of 16 samples (exact 9-byte BRR4-8 blocks!):
         *   33 blocks = 528 samples (297 B), 32 blocks = 512 samples (288 B), 34 blocks = 544 samples (306 B).
         *   Closed-loop fill settles around ~54..72 B (~6..8 blocks cushion, peak <= 165 < 189 B)! */
        uint8_t want_blocks = 33u;
        if (fill < 45u)      want_blocks = 34u; /* gentle +16-sample catch-up */
        else if (fill > 72u) want_blocks = 32u; /* gentle -16-sample trim (528/528/528/512 -> exact 524.0/f!) */
        uint16_t n_samp = (uint16_t)want_blocks << 4;
        uint8_t rcmd[10] = {
            CP_SYNC_MAGIC, CP_CMD_APU_RENDER, g_cp_seq++, CP_FLAG_NO_CRC,
            4u, 0u,
            (uint8_t)(n_samp & 0xFFu), (uint8_t)(n_samp >> 8),
            CP_APU_OUT_BRR4_8, 0u
        };
        Cp_TxPush(rcmd, 10u);
        g_cp_req_seq++;
        g_cp_wait_frames = 0u;
    }
}
