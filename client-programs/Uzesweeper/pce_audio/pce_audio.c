/*
 * pce_audio.c — Dual-mode PC Engine (HuC6280 PSG) Audio Runtime for Sokoban World.
 *
 * Flash-optimized unified runtime:
 *   - Mode 0 (15.734 kHz AVR): Reads verbatim 9,679 B PCE blob (reg1 + periods + songs)
 *     straight from SOKOWRLD.DAT via a 7 x 6 B SD cache (0 KiB PROGMEM song/table bloat!)
 *     and drives the 6-ch HuC6280 PSG + 18-bit LFSR mixer in soundMixerPce.s.
 *   - Mode 1 (31.468 kHz Coprocessor): Uses a compact 15 B PROGMEM binary open packet
 *     (1,789,772 bps + PA7 TX_GATE), uploads VM + blob + 9 waves from SOKOWRLD.DAT,
 *     and streams BRR4-f01 (9 B / 16 samples, zero AVR LUT) straight into pce_brr_ring
 *     (aliased onto the Mode 0 SRAM union -> zero extra SRAM!).
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <string.h>
#include <uzebox.h>

#include "pce_audio.h"
#include "pce_driver.h"
#define PCE_DEFINE_HOT_TABLES
#define PCE_PERIOD_OCT0_ONLY
#define PCE_NO_DRUM_TABLE
#include "pce_rom_tables.h"
#include "uzenet_coproc.h"

/* Assembly mixer symbols in soundMixerPce.s */
extern volatile uint8_t pce_mix_mode;
extern volatile uint8_t pce_rate_2x;
extern volatile uint8_t pce_mid_sample;
extern volatile uint8_t pce_ch_hot[36];
extern volatile uint8_t pce_ch5_nlo;
extern volatile uint8_t pce_ch5_nhi;
extern volatile uint8_t pce_lfsr0;
extern volatile uint8_t pce_brr_head;
extern volatile uint8_t pce_brr_tail;
extern volatile uint8_t pce_brr_rem;
extern volatile uint8_t pce_brr_s1;
extern volatile uint8_t pce_brr_ptr_lo;
extern volatile uint8_t pce_brr_ptr_hi;
extern volatile uint8_t pce_brr_active;
extern volatile uint8_t pce_rx_skip;
extern volatile uint8_t pce_rx_blks;
extern volatile uint8_t pce_rx_k;
extern volatile uint8_t pce_rx_wlo;
extern volatile uint8_t pce_rx_whi;

#define PCE_BRR_RING_BLOCKS 44u
#define PCE_BRR_RING_BYTES  (PCE_BRR_RING_BLOCKS * 9u) /* 396 B */
#define PCE_SD_CACHE_LEN    12u
#define PCE_SD_CACHE_SLOTS  8u /* 0..5 = BGM ch 0..5, 6 = song headers/SFX, 7 = Ch 5 drums */

typedef struct {
    uint16_t base; /* 0xFFFF = invalid */
    uint8_t  data[PCE_SD_CACHE_LEN];
} pce_sd_cache_t;

typedef union {
    struct {
        pce_driver_t   drv;                       /* 403 B */
        pce_sd_cache_t cache[PCE_SD_CACHE_SLOTS]; /* 112 B */
    } avr;                                        /* 515 B */
    uint8_t brr_ring[PCE_BRR_RING_BYTES];         /* 396 B */
} pce_audio_work_t;

/* Expose brr_ring at offset 0 directly as linker symbol pce_brr_ring */
pce_audio_work_t pce_work __asm__("pce_brr_ring");

static FATFS   *pce_fs;
static uint32_t pce_dat_base;
static uint32_t pce_blob_base;
static uint16_t pce_last_vsync;
static uint16_t pce_vm_data_tot;
static uint16_t pce_vm_mbox_off;
static uint8_t  pce_ready;
static uint8_t  pce_rx_wait;
static uint8_t  pce_was_coproc;
static uint8_t  pce_master_vol = 192u;
static volatile uint8_t pce_mbox[6];
static volatile uint8_t pce_mbox_dirty;

static __attribute__((noinline)) void cp_mbox_poke(uint8_t idx, uint8_t val) {
    uint8_t s = SREG;
    cli();
    pce_mbox[idx]++;
    pce_mbox[idx + 1u] = val;
    pce_mbox_dirty = 1u;
    SREG = s;
}

/* Authentic HuC6280 5-bit log volume table (1.5 dB/step -> 0..63) */
static const uint8_t k_vol_avr[32] PROGMEM = {
     0u,  0u,  0u,  0u,  1u,  1u,  1u,  1u,
     1u,  1u,  2u,  2u,  2u,  3u,  3u,  4u,
     5u,  6u,  7u,  8u,  9u, 11u, 13u, 16u,
    19u, 22u, 27u, 32u, 38u, 45u, 53u, 63u
};

/* Precomputed 15,734 Hz 16-bit noise steps for div=4..31 (232964 / div) */
static const uint16_t k_noise_step[28] PROGMEM = {
    58241u, 46592u, 38827u, 33280u, 29120u, 25884u, 23296u, 21178u,
    19413u, 17920u, 16640u, 15530u, 14560u, 13703u, 12942u, 12261u,
    11648u, 11093u, 10589u, 10128u,  9706u,  9318u,  8960u,  8628u,
     8320u,  8033u,  7765u,  7514u
};

static const uint8_t k_soko_to_pce[6] PROGMEM = {
    PCE_BGM_LEVELCLEAR, PCE_BGM_AMERICA, PCE_BGM_EGYPT,
    PCE_BGM_CHINA, PCE_BGM_SOUTHPOLE, PCE_BGM_JAPAN
};

/* Precomputed 15-byte binary COPROC_CMD_PING open packet:
 * baud=1,789,772 bps, arena=[22..22] KiB (22,528 B > 22,212 B used, leaves >2 KiB ESP heap for APU+scratch!),
 * AUTO_BORROW|ARENA_RANGE|SHORT_ACK, CRC-8=0x71 */
static const uint8_t k_coproc_open_pkt[15] PROGMEM = {
    0xA5u, 0x01u, 0x01u, 0x00u, 0x08u, 0x00u,
    0x4Cu, 0x4Fu, 0x1Bu, 0x00u, 0x16u, 0x16u, 0x0Eu, 0x00u, 0x71u
};

/* Constant PROGMEM templates for APU_CONFIG (24 B) and runtime SET_BAUD (255,682 bps) */
static const coproc_cmd_apu_config_t k_apu_cfg PROGMEM = {
    6u, COPROC_APU_FLAG_SOFT_CLIP, COPROC_APU_OUT_MONO_BRR4, 2u,
    31468UL, 0UL, 0u, 144u, 0u, COPROC_APU_FILT_LP1, 200u, 0u, 0u, 0u, 0u, 0u
};
static const coproc_cmd_set_baud_t k_run_baud PROGMEM = {
    255682UL, 0u, { 0u, 0u, 0u }
};

/* =========================================================================
 * Mode 0 / Mode 2: Native AVR 15,734 Hz HuC6280 PSG Driver Callbacks
 * ========================================================================= */
uint8_t __attribute__((noinline)) pce_rom_read(uint16_t vaddr, uint8_t ch_hint) {
    /* Hot per-frame tables live in PROGMEM (208 B: env/vib + oct0 periods);
     * Ch 5 drums use dedicated 12 B cache slot 7 so song/SFX never evict them. */
    if (vaddr >= PCE_ENV_VIB_BASE && vaddr < (uint16_t)(PCE_ENV_VIB_BASE + PCE_ENV_VIB_LEN))
        return pgm_read_byte(&pce_env_vib_data[vaddr - PCE_ENV_VIB_BASE]);
    if (vaddr >= PCE_PERIOD_BASE && vaddr < (uint16_t)(PCE_PERIOD_BASE + PCE_PERIOD_LEN)) {
        uint8_t off = (uint8_t)(vaddr - PCE_PERIOD_BASE);
        uint8_t idx = (uint8_t)(off >> 1), oct = 0u;
        while (idx >= 12u) { idx -= 12u; oct++; }
        uint16_t p = pgm_read_word(&pce_oct0_period[idx]);
        while (oct--) p >>= 1;
        return (off & 1u) ? (uint8_t)(p >> 8) : (uint8_t)p;
    }

    if (!pce_fs || !pce_ready) return 0xFFu;
    uint16_t rel = (vaddr >= PCE_SONG_BASE)
                 ? (uint16_t)(1319u + (vaddr - PCE_SONG_BASE))
                 : (uint16_t)(vaddr - PCE_REG1_BASE);
    if (rel >= PCE_BLOB_LEN) return 0xFFu;

    uint8_t slot = (ch_hint < PCE_SD_CACHE_SLOTS) ? ch_hint : 6u;
    pce_sd_cache_t *c = &pce_work.avr.cache[slot];
    if (c->base != 0xFFFFu && rel >= c->base && (uint16_t)(rel - c->base) < PCE_SD_CACHE_LEN) {
        return c->data[rel - c->base];
    }
    uint32_t at = pce_blob_base + (uint32_t)rel;
    uint8_t n = PCE_SD_CACHE_LEN;
    if ((uint16_t)(PCE_BLOB_LEN - rel) < n) n = (uint8_t)(PCE_BLOB_LEN - rel);
    WORD br = 0u;
    FRESULT r = (pce_fs->fptr == at) ? FR_OK : pf_lseek(at);
    if (!r) r = pf_read((BYTE *)c->data, n, &br);
    if (r || br == 0u) {
        c->base = 0xFFFFu;
        return 0xFFu;
    }
    c->base = rel;
    return c->data[0];
}

void pce_hw_emit(uint8_t hw, uint8_t ctrl, uint16_t freq, uint8_t bal, uint8_t wave, uint8_t noise) {
    volatile uint8_t *ch = &pce_ch_hot[hw * 6u];
    if (!(ctrl & 0x80u) || pce_master_vol == 0u) {
        ch[5] = 0u;
        if (hw == 5u) { pce_ch5_nlo = 0u; pce_ch5_nhi = 0u; }
        return;
    }
    uint8_t lin = pgm_read_byte(&k_vol_avr[ctrl & 0x1Fu]);
    uint8_t bsum = (uint8_t)((bal >> 4) + (bal & 0x0Fu));
    uint8_t v = (uint8_t)(((uint16_t)lin * bsum * 17u) >> 9);
    uint8_t vol = (uint8_t)(((uint16_t)v * (uint16_t)pce_master_vol) >> 8);
    if (vol > 78u) vol = 78u;

    if (hw == 5u && (noise & 0x80u)) {
        uint8_t nf = noise & 31u;
        uint8_t div = (nf < 30u) ? (uint8_t)(31u - nf) : 1u;
        uint16_t nstep = (div <= 3u) ? 0xFFFFu : pgm_read_word(&k_noise_step[div - 4u]);
        /* Pre-shifted >> 2 for Mode 0/2 soundMixerPce.s (.Lch5_noise_mix) */
        ch[5] = (uint8_t)((vol * 3u) >> 4);
        pce_ch5_nlo = (uint8_t)nstep;
        pce_ch5_nhi = (uint8_t)(nstep >> 8);
        return;
    }

    if (hw == 5u) { pce_ch5_nlo = 0u; pce_ch5_nhi = 0u; }
    if (freq == 0u) freq = 4096u;
    uint16_t step = 58241u / freq; /* pure 16-bit division! */
    if (wave == 8u) { wave = 0u; step <<= 1; }
    if (step > 0x1FFFu) step = 0x1FFFu;
    ch[2] = (uint8_t)step;
    ch[3] = (uint8_t)(step >> 8);
    ch[4] = (uint8_t)((wave & 7u) << 5);
    ch[5] = vol;
}

/* =========================================================================
 * Mode 1: ESP8266 Coprocessor 31,468 Hz BRR4-f01 Link & Streaming
 * ========================================================================= */
static __attribute__((noinline)) void cp_set_uart(uint8_t ubrr, uint8_t u2x) {
    UCSR0B = 0u;
    UCSR0A = u2x ? (uint8_t)_BV(U2X0) : 0u;
    UBRR0H = 0u;
    UBRR0L = ubrr;
    UCSR0C = (uint8_t)(_BV(UCSZ01) | _BV(UCSZ00));
    UCSR0B = (uint8_t)(_BV(RXEN0) | _BV(TXEN0));
    while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
}

static __attribute__((noinline)) void cp_tx_u8(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) { }
    UDR0 = b;
}

static __attribute__((noinline)) void cp_tx_buf(const void *p, uint16_t n) {
    const uint8_t *s = (const uint8_t *)p;
    while (n--) cp_tx_u8(*s++);
}

static __attribute__((noinline)) int16_t cp_rx_byte(uint8_t timeout_ms) {
    while (timeout_ms--) {
        uint16_t spins = 1600u;
        while (spins--) {
            if (UCSR0A & _BV(RXC0)) return (int16_t)UDR0;
        }
    }
    return -1;
}

static __attribute__((noinline)) uint8_t cp_rx_hdr(uint8_t *out_op, uint16_t *out_len,
                                                   uint8_t *out_flags, uint8_t timeout_ms) {
    uint8_t magic = 0u;
    for (uint8_t tries = 0u; tries < 48u; tries++) {
        int16_t r = cp_rx_byte((tries == 0u) ? timeout_ms : 2u);
        if (r < 0) return 0u;
        uint8_t b = (uint8_t)r;
        if (b == COPROC_SYNC_SHORT || b == COPROC_SYNC_MAGIC) { magic = b; break; }
    }
    if (!magic) return 0u;

    uint8_t hdr[5];
    uint8_t need = (magic == COPROC_SYNC_SHORT) ? 2u : 5u;
    for (uint8_t i = 0u; i < need; i++) {
        int16_t r = cp_rx_byte(10u);
        if (r < 0) return 0u;
        hdr[i] = (uint8_t)r;
    }
    *out_op    = hdr[0];
    *out_flags = (magic == COPROC_SYNC_SHORT) ? COPROC_FLAG_NO_CRC : hdr[2];
    *out_len   = (magic == COPROC_SYNC_SHORT)
               ? (uint16_t)hdr[1]
               : ((uint16_t)hdr[3] | ((uint16_t)hdr[4] << 8));
    return 1u;
}

static __attribute__((noinline)) void cp_tx_short(uint8_t opcode, const void *payload, uint8_t len) {
    while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
    uint8_t h[3] = { COPROC_SYNC_SHORT, opcode, len };
    cp_tx_buf(h, 3u);
    if (len && payload) cp_tx_buf(payload, len);
}

/* Send short command and receive reply into optional dst[20]; returns reply opcode (0 on fail). */
static __attribute__((noinline)) uint8_t cp_cmd_short_rx(uint8_t opcode, const void *payload,
                                                         uint8_t len, uint8_t *dst,
                                                         uint16_t *out_len) {
    cp_tx_short(opcode, payload, len);
    uint8_t op = 0u, fl = COPROC_FLAG_NO_CRC;
    uint16_t plen = 0u;
    if (!cp_rx_hdr(&op, &plen, &fl, 60u)) return 0u;
    for (uint16_t i = 0u; i < plen; i++) {
        int16_t r = cp_rx_byte(10u);
        if (r < 0) return 0u;
        if (dst && i < 20u) dst[i] = (uint8_t)r;
    }
    if (!(fl & COPROC_FLAG_NO_CRC)) (void)cp_rx_byte(6u);
    if (out_len) *out_len = plen;
    return op;
}

static uint8_t cp_cmd_short_ack(uint8_t opcode, const void *payload, uint8_t len) {
    return (uint8_t)(cp_cmd_short_rx(opcode, payload, len, NULL, NULL) == COPROC_RSP_ACK);
}

static uint8_t cp_verify_pong(uint8_t *pong20) {
    for (uint8_t t = 0u; t < 4u; t++) {
        uint16_t plen = 0u;
        if (cp_cmd_short_rx(COPROC_CMD_PING, NULL, 0u, pong20, &plen) == COPROC_RSP_PONG &&
            plen == 20u) {
            return 1u;
        }
    }
    return 0u;
}

static __attribute__((noinline)) void cp_send_noack(uint8_t opcode, const void *hdr_p, uint8_t hdr_n,
                                                    const void *body_p, uint16_t body_n) {
    uint16_t tot = (uint16_t)(hdr_n + body_n);
    uint8_t h[6] = {
        COPROC_SYNC_MAGIC, opcode, 0u,
        (uint8_t)(COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC),
        (uint8_t)tot, (uint8_t)(tot >> 8)
    };
    cp_tx_buf(h, 6u);
    if (hdr_n && hdr_p) cp_tx_buf(hdr_p, hdr_n);
    if (body_n && body_p) cp_tx_buf(body_p, body_n);
}

static __attribute__((noinline)) void cp_send_arena_noack(uint8_t slot, uint8_t btype,
                                                          uint16_t dst_off, uint16_t total,
                                                          const uint8_t *src, uint16_t len) {
    coproc_cmd_arena_load_t ah = { slot, btype, dst_off, total };
    cp_send_noack(COPROC_CMD_ARENA_LOAD, &ah, (uint8_t)sizeof(ah), src, len);
}

static __attribute__((noinline)) uint8_t cp_upload_sd(uint16_t rel_off, uint16_t len, uint8_t slot,
                                                      uint8_t btype, uint16_t dst_off, uint16_t total,
                                                      uint8_t expand_waves) {
    if (len == 0u) return 1u;
    if (pf_lseek(pce_dat_base + (uint32_t)rel_off) != FR_OK) return 0u;
    uint16_t pos = 0u;
    while (pos < len) {
        uint8_t chunk = (uint8_t)((len - pos > 64u) ? 64u : (len - pos));
        WORD br = 0u;
        if (pf_read((BYTE *)pce_work.brr_ring, chunk, &br) != FR_OK || br != chunk) return 0u;
        if (expand_waves) {
            for (uint8_t i = 0u; i < chunk; i++) {
                pce_work.brr_ring[i] = (uint8_t)(((pce_work.brr_ring[i] & 31u) << 3) + 4u);
            }
        }
        cp_send_arena_noack(slot, btype, (uint16_t)(dst_off + pos), total, pce_work.brr_ring, chunk);
        pos = (uint16_t)(pos + chunk);
    }
    return 1u;
}

static uint8_t cp_ring_used(void) {
    uint8_t h = pce_brr_head, t = pce_brr_tail;
    return (h >= t) ? (uint8_t)(h - t) : (uint8_t)(PCE_BRR_RING_BLOCKS - t + h);
}

static __attribute__((noinline)) void cp_set_rx_ptr(uint8_t blk) {
    uint16_t wp = (uint16_t)pce_work.brr_ring + (uint16_t)blk * 9u;
    pce_rx_wlo = (uint8_t)wp;
    pce_rx_whi = (uint8_t)(wp >> 8);
}
static const uint8_t k_up_desc[7][7] PROGMEM = {
    /* off_i, len_i(0xFF=0), slot, btype, dst_i(0xFF=0), tot_i, expand */
    {  0u, 0xFFu, 0u, COPROC_BUF_VM_CODE, 0xFFu, 7u, 0u },
    {  0u, 0xFFu, 1u, COPROC_BUF_VM_DATA, 0xFFu, 8u, 0u },
    {  0u, 0xFFu, 2u, COPROC_BUF_RAW,     0xFFu, 5u, 0u },
    {  6u,    7u, 0u, COPROC_BUF_VM_CODE, 0xFFu, 7u, 0u },
    { 10u,   11u, 1u, COPROC_BUF_VM_DATA,    9u, 8u, 0u },
    {  2u,    3u, 1u, COPROC_BUF_VM_DATA,   15u, 8u, 0u },
    {  4u,    5u, 2u, COPROC_BUF_RAW,     0xFFu, 5u, 1u }
};

static __attribute__((noinline)) void cp_uart_break_9600(void) {
    /* Open-drain release PA7/PD3 + 3 ms UART BREAK on PD1 -> clean ESP 9600 idle */
    PORTA &= (uint8_t)~_BV(PA7);
    DDRA  &= (uint8_t)~_BV(PA7);
    DDRD  &= (uint8_t)~_BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
    UCSR0B = 0u;
    PORTD &= (uint8_t)~_BV(PD1);
    DDRD  |= (uint8_t)_BV(PD1);
    _delay_ms(3);
    PORTD |= (uint8_t)_BV(PD1);
    _delay_ms(6);
    cp_set_uart(185u, 0u); /* 9600 baud */
}

static __attribute__((noinline)) uint8_t cp_boot_setup(const uint16_t *w) {
    uint8_t sreg = SREG;
    cli();

    cp_uart_break_9600();

    /* Send precomputed 15-byte binary PING open (1.79M, 22..22 KiB, SHORT_ACK) */
    uint8_t opened = 0u;
    for (uint8_t attempt = 0u; attempt < 2u && !opened; attempt++) {
        while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
        for (uint8_t i = 0u; i < 15u; i++) cp_tx_u8(pgm_read_byte(&k_coproc_open_pkt[i]));
        uint8_t op = 0u, fl = 0u;
        uint16_t plen = 0u;
        if (cp_rx_hdr(&op, &plen, &fl, 45u)) {
            if (op == COPROC_RSP_PONG && plen == 0u) opened = 1u;
            else if (op == COPROC_RSP_ERROR) { (void)cp_rx_byte(15u); break; }
        }
    }
    if (!opened) goto fail;

    cp_set_uart(1u, 1u); /* 1,789,772 bps (U2X0=1, UBRR0=1) */
    _delay_ms(3);

    /* Single 26-byte union keeps AVR stack frame <= 63 B (uses fast ldd/std Y+q) */
    union {
        uint8_t raw[26];
        coproc_cmd_vm_config_t vc;
        coproc_cmd_apu_config_t ac;
        struct { coproc_cmd_apu_sample_map_t h; coproc_apu_sample_entry_t e; } sm;
        coproc_cmd_set_baud_t sb;
    } u;

    if (!cp_verify_pong(u.raw)) goto fail;
    if (!(u.raw[5] & 0x02u) || !(u.raw[3] & COPROC_EXT_CAP_APU) ||
        (!u.raw[10] && !u.raw[11] && u.raw[9] < 0x58u)) goto fail;

    pce_vm_data_tot = w[8];
    pce_vm_mbox_off = w[14];

    for (uint8_t r = 0u; r < 7u; r++) {
        memcpy_P(u.raw, k_up_desc[r], 7u);
        if (u.raw[1] == 0xFFu) cp_send_arena_noack(u.raw[2], u.raw[3], 0u, w[u.raw[5]], NULL, 0u);
        else if (!cp_upload_sd(w[u.raw[0]], w[u.raw[1]], u.raw[2], u.raw[3],
                               (u.raw[4] == 0xFFu) ? 0u : w[u.raw[4]], w[u.raw[5]], u.raw[6])) goto fail;
    }
    if (!cp_verify_pong(NULL)) goto fail;

    u.vc.code_slot = 0u; u.vc.data_slot = 1u; u.vc.entry_pc = w[12];
    u.vc.stack_top = w[8]; u.vc.tick_pc = w[13];
    if (!cp_cmd_short_ack(COPROC_CMD_VM_CONFIG, &u.vc, (uint8_t)sizeof(u.vc))) goto fail;

    memcpy_P(&u.ac, &k_apu_cfg, sizeof(u.ac));
    u.ac.master_vol = (uint8_t)(((uint16_t)pce_master_vol * 3u) >> 2);
    pce_mbox[5] = u.ac.master_vol;
    cp_send_arena_noack(1u, COPROC_BUF_VM_DATA, pce_vm_mbox_off,
                        pce_vm_data_tot, (const uint8_t *)pce_mbox, (uint16_t)sizeof(pce_mbox));
    if (!cp_cmd_short_ack(COPROC_CMD_APU_CONFIG, &u.ac, (uint8_t)sizeof(u.ac))) goto fail;

    memset(&u.sm, 0, sizeof(u.sm));
    u.sm.h.count = 1u;
    u.sm.e.codec = COPROC_APU_SRC_WAVE;
    u.sm.e.flags = (uint8_t)(COPROC_APU_SAMP_LOOP | COPROC_APU_SAMP_UNSIGNED);
    u.sm.e.slot  = 2u;
    u.sm.e.byte_len = 32UL;
    for (uint8_t i = 0u; i < 9u; i++) {
        u.sm.e.sample_id = i;
        u.sm.e.offset = (uint16_t)i << 5;
        cp_send_noack(COPROC_CMD_APU_SAMPLE_MAP, &u.sm, (uint8_t)sizeof(u.sm), NULL, 0u);
    }
    if (!cp_verify_pong(NULL)) goto fail;

    /* Prime BRR4 ring locally with 28 silent BRR4-f01 blocks (0x08 + 8x 0x00 = 14.2 ms) */
    pce_brr_active = pce_brr_tail = pce_brr_rem = pce_brr_s1 = 0u;
    pce_brr_head = 28u;
    pce_brr_ptr_lo = (uint8_t)(uint16_t)pce_work.brr_ring;
    pce_brr_ptr_hi = (uint8_t)((uint16_t)pce_work.brr_ring >> 8);
    memset(pce_work.brr_ring, 0, 28u * 9u);
    for (uint8_t *p = pce_work.brr_ring; p < pce_work.brr_ring + 28u * 9u; p += 9u) *p = 0x08u;

    /* Switch link to 255,682 bps (U2X0=1, UBRR0=13, 1,120 cy/byte) so HSYNC update_sound
     * drains <=2 bytes on EVERY scanline (max 1.625 B/line -> ZERO DOR0, ZERO VBlank stall!) */
    memcpy_P(&u.sb, &k_run_baud, sizeof(u.sb));
    cp_send_noack(COPROC_CMD_SET_BAUD, &u.sb, (uint8_t)sizeof(u.sb), NULL, 0u);
    _delay_ms(2);
    cp_set_uart(13u, 1u);
    _delay_ms(1);
    if (!cp_verify_pong(NULL)) goto fail;

    /* Arm lock-free HSYNC UART receiver at block 28 (matching pce_brr_head) */
    cp_set_rx_ptr(pce_brr_head);
    pce_rx_blks = 0u;
    pce_rx_k    = 9u;
    pce_rx_skip = 0x80u; /* IDLE */
    pce_rx_wait = 0u;

    pce_brr_active = 1u;
    pce_mix_mode   = 1u;
    pce_rate_2x    = 1u;
    SREG = sreg;
    PCE_EMU_AUDIO_RATE_HINT(2);
    return 1u;
fail:
    SREG = sreg;
    return 0u;
}

static __attribute__((noinline)) void avr_driver_reset(void) {
    pce_driver_init(&pce_work.avr.drv);
    for (uint8_t i = 0u; i < PCE_SD_CACHE_SLOTS; i++) pce_work.avr.cache[i].base = 0xFFFFu;
    pce_last_vsync = GetVsyncCounter();
}

static __attribute__((noinline)) void avr_silence_hw(void) {
    memset((void *)pce_ch_hot, 0, sizeof(pce_ch_hot));
    pce_ch5_nlo = pce_ch5_nhi = 0u;
}

/* =========================================================================
 * Public API
 * ========================================================================= */
uint8_t __attribute__((noinline)) PceAudioInit(FATFS *fs, uint32_t dat_music_base) {
    pce_fs = fs;
    pce_ready = pce_rx_wait = pce_mbox_dirty = pce_brr_active = pce_mix_mode = pce_rate_2x = 0u;
    pce_rx_skip = 0x80u;
    pce_mid_sample = 0x80u;
    memset((void *)pce_mbox, 0, sizeof(pce_mbox));
    avr_silence_hw();
    pce_lfsr0   = 1u;

    if (!fs) return 0u;
    uint8_t hdr[36];
    WORD br = 0u;
    if (pf_lseek(dat_music_base) != FR_OK ||
        pf_read((BYTE *)hdr, sizeof(hdr), &br) != FR_OK ||
        br != sizeof(hdr) ||
        hdr[0] != 'P' || hdr[1] != 'C' || hdr[2] != 'E' || hdr[3] != '5') {
        return 0u;
    }

    const uint16_t *w = (const uint16_t *)(hdr + 4u);
    pce_dat_base  = dat_music_base;
    pce_blob_base = dat_music_base + (uint32_t)w[2];
    pce_ready = 1u;

    if (cp_boot_setup(w)) { WaitVsync(2); return 1u; }

    /* Fallback to Mode 0: Native AVR 15,734 Hz 6-ch HuC6280 PSG */
    UCSR0B = 0u;
    avr_driver_reset();
    PCE_EMU_AUDIO_RATE_HINT(1);
    return 1u;
}

void __attribute__((noinline)) PceAudioSuspendForNet(void) {
    uint8_t sreg = SREG;
    cli();
    pce_was_coproc = (uint8_t)(pce_mix_mode & 1u);
    pce_brr_active = 0u;
    pce_rate_2x    = 0u;
    pce_mix_mode   = 0u;
    avr_silence_hw();
    cp_uart_break_9600();
    cp_set_uart(30u, 1u); /* Uzesweeper UzeNet uses saved 115200 baud. */
    pce_mix_mode = 2u; /* Enable Mode 2: 5-ch AVR PCE + HSYNC UART0 RX/TX */
    SREG = sreg;
    if (pce_was_coproc) avr_driver_reset();
    PCE_EMU_AUDIO_RATE_HINT(1);
}

void __attribute__((noinline)) PceAudioResumeAfterNet(void) {
    uint8_t sreg = SREG;
    cli();
    pce_mix_mode = 0u;
    UCSR0B = 0u;
    DDRA  &= (uint8_t)~_BV(PA7);
    PORTA &= (uint8_t)~_BV(PA7);
    SREG = sreg;
    if (pce_was_coproc && pce_fs) {
        pce_was_coproc = 0u;
        PceAudioInit(pce_fs, pce_dat_base);
    }
}

uint8_t PceAudioIsCoproc(void) { return (uint8_t)(pce_mix_mode & 1u); }

static __attribute__((noinline)) void pce_dispatch(uint8_t mbox_idx, uint8_t id, uint8_t stop_bgm) {
    if (!pce_ready) return;
    if (pce_mix_mode & 1u) {
        cp_mbox_poke(mbox_idx, id);
    } else {
        if (stop_bgm) pce_driver_play(&pce_work.avr.drv, 0x81u);
        pce_driver_play(&pce_work.avr.drv, id);
    }
}

void __attribute__((noinline)) PceAudioPlayTrack(uint8_t song) {
    uint8_t tid = (song < 6u) ? pgm_read_byte(&k_soko_to_pce[song]) : song;
    pce_dispatch(0u, tid, 1u);
}

void __attribute__((noinline)) PceAudioStopSong(void) {
    pce_dispatch(0u, 0x81u, 0u);
}

void __attribute__((noinline)) PceAudioTriggerSfx(uint8_t patch_id) {
    uint8_t sid = (patch_id == SFX_TARGET) ? PCE_SFX_TARGET
                : (patch_id == SFX_INVALID) ? PCE_SFX_INVALID
                : (patch_id >= 1u && patch_id <= 7u) ? patch_id : 0u;
    if (sid) pce_dispatch(2u, sid, 0u);
}

void __attribute__((noinline)) PceAudioSetMasterVolume(uint8_t vol) {
    pce_master_vol = vol;
    if (pce_ready && (pce_mix_mode & 1u)) {
        cp_mbox_poke(4u, (uint8_t)(((uint16_t)vol * 3u) >> 2));
    }
}

/* Called at every 60 Hz VSync from kernel process_music (with sei enabled) when Mode 1 is active,
 * guaranteeing uninterrupted 31.468 kHz BRR4 streaming even across blocking SD level loads & fades. */
void __attribute__((noinline)) PceAudioCoprocVsync(void) {
    if (pce_rx_skip != 0x80u) {
        if (++pce_rx_wait < 3u) return;
        pce_rx_skip = 0x80u; /* lock-free disarm */
        cp_set_rx_ptr(pce_brr_head);
    }
    pce_rx_wait = 0u;

    uint8_t used = cp_ring_used();
    uint8_t nblk = (used < 61u) ? (uint8_t)(61u - used) : 16u;
    if (nblk < 16u) nblk = 16u;
    if (nblk > 36u) nblk = 36u;

    /* Lock-free arm: write blks & k while skip==0x80 (IDLE), then arm skip=0xFF */
    pce_rx_blks = nblk;
    pce_rx_k    = 9u;
    pce_rx_skip = 0xFFu;

    if (pce_mbox_dirty) {
        pce_mbox_dirty = 0u;
        cp_send_arena_noack(1u, COPROC_BUF_VM_DATA, pce_vm_mbox_off,
                            pce_vm_data_tot, (const uint8_t *)pce_mbox, (uint16_t)sizeof(pce_mbox));
    }
    coproc_cmd_apu_render_t cmd = { (uint16_t)nblk << 4, 0xFFu, COPROC_APU_RENDER_VM_TICK };
    cp_send_noack(COPROC_CMD_APU_RENDER, &cmd, (uint8_t)sizeof(cmd), NULL, 0u);
}

void __attribute__((noinline)) PceAudioService(void) {
    if (!pce_ready || (pce_mix_mode & 1u)) return;

    uint16_t now = GetVsyncCounter();
    uint16_t dt16 = (uint16_t)(now - pce_last_vsync);
    if (dt16 == 0u) return;
    pce_last_vsync = now;
    uint8_t dt = (dt16 > 4u) ? 4u : (uint8_t)dt16;
    while (dt--) pce_driver_tick(&pce_work.avr.drv);
}
