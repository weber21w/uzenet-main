#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "lolo_types.h"
#include "lolo_sd.h"
#include "lolo_coproc.h"

/* =========================================================================
 * Authentic NES 2A03 Register Stream Player + 18 2A03 Sound Effects
 * Streams real 60 Hz $4000-$400F register captures from ADV_LOLO.DAT
 * (extracted directly from the user's Lolo 1, Lolo 2, and Lolo 3 ROMs!).
 * ========================================================================= */

/* Hot 2A03 HSYNC mixer state (exported for lolo_audio_inline.S & lolo_video_core.S) */
volatile uint8_t  ApuLastSample      = 0x80;
volatile uint8_t  ApuMidSample       = 0x80;
volatile uint8_t  ApuLpf             = 0x80;
volatile uint8_t  g_net_uart_on      = 0;
volatile uint8_t  g_voice_on         = 0;
volatile uint8_t  NetIn7e            = 0;
volatile uint8_t  NetRxWr            = (uint8_t)(NET_RX_RING_OFF & 0xFFu);
volatile uint8_t  NetRxRd            = (uint8_t)(NET_RX_RING_OFF & 0xFFu);
volatile uint8_t  NetTxWr            = (uint8_t)(NET_TX_RING_OFF & 0xFFu);
volatile uint8_t  NetTxRd            = (uint8_t)(NET_TX_RING_OFF & 0xFFu);
volatile uint8_t  VoiceRxSt          = 0;
volatile uint8_t  VoiceRxRem         = 0;
volatile uint8_t  VoiceStatus        = 0;
volatile uint8_t  VoiceTalkers       = 0;
volatile uint8_t  VoiceDiv           = 0;
volatile uint8_t  VoiceWr            = (uint8_t)(VOICE_PCM_RING_OFF & 0xFFu);
volatile uint8_t  VoiceRd            = (uint8_t)(VOICE_PCM_RING_OFF & 0xFFu);
volatile int8_t   VoiceCur           = 0;
volatile uint8_t  ApuPulse1PhaseLo   = 0;
volatile uint8_t  ApuPulse1PhaseHi   = 0;
volatile uint8_t  ApuPulse1StepLo    = 0;
volatile uint8_t  ApuPulse1StepHi    = 0;
volatile uint8_t  ApuPulse1Amp       = 0;
volatile uint8_t  ApuPulse1DutyLimit = 0x80;

volatile uint8_t  ApuPulse2PhaseLo   = 0;
volatile uint8_t  ApuPulse2PhaseHi   = 0;
volatile uint8_t  ApuPulse2StepLo    = 0;
volatile uint8_t  ApuPulse2StepHi    = 0;
volatile uint8_t  ApuPulse2Amp       = 0;
volatile uint8_t  ApuPulse2DutyLimit = 0x80;

volatile uint8_t  ApuTriPhaseLo      = 0;
volatile uint8_t  ApuTriPhaseHi      = 0;
volatile uint8_t  ApuTriStepLo       = 0;
volatile uint8_t  ApuTriStepHi       = 0;
volatile uint8_t  ApuTriAmp          = 0;

volatile uint16_t ApuNoiseLfsr       = 1;
volatile uint8_t  ApuNoiseMode       = 0;
volatile uint8_t  ApuNoiseAmp        = 0;
volatile uint8_t  ApuNoiseDivider8   = 1;
volatile uint8_t  ApuNoiseReload8    = 1;

/* DDS step numerators for NTSC 15,734 Hz HSYNC sample rate:
 *   round(1,789,773 * 65536 / (16 * 15734)) = 465928
 *   round(1,789,773 * 65536 / (32 * 15734)) = 232964
 */
#define APU_PULSE_STEP_NUM 465928UL
#define APU_TRI_STEP_NUM   232964UL

static const uint8_t ApuNoiseReloadByPeriod[16] PROGMEM = {
    1, 1, 1, 1, 1, 1, 1, 1,
    2, 2, 3, 4, 7, 9, 18, 36
};

/* Shadow 2A03 registers ($4000..$400F) owned by BGM */
static uint8_t g_bgm_regs[16];

/* Song IDs (must match tools/build_lolo_assets.py order) */
#define SONG_LOLO1      0
#define SONG_LOLO2      1
#define SONG_LOLO3      2
#define SONG_EGGER1     3   /* Lolo 3 Cave / Underground */
#define SONG_EGGER2     4   /* Lolo 3 Lala */
#define SONG_MENU       5   /* Lolo 2 Menu / Select */
#define SONG_FLOOR_CLEAR 6  /* Floor Clear / Stairs Victory Fanfare (Lolo 1 track 0x04!) */
#define SONG_VICTORY    7   /* Campaign Ending Theme (Lolo 1 track 0x05!) */
#define NUM_SONGS       8

/* ---------------------------------------------------------------------------
 * 2A03 Register Application (drives BOTH local HSYNC 2A03 & Coproc state!)
 * --------------------------------------------------------------------------- */
static uint8_t ApuDutyFromCtrl(uint8_t ctrl) {
    switch (ctrl & 0xC0u) {
        case 0x00u: return 0x20u; /* 12.5% */
        case 0x40u: return 0x40u; /* 25% */
        case 0x80u: return 0x80u; /* 50% */
        default:    return 0xC0u; /* 75% */
    }
}

/* Exact 16-bit DDS step computation (0 LSB error vs 32-bit for all NES timers 8..2047!):
 *   APU_PULSE_STEP_NUM = 465928 = 8 * 58241
 *   APU_TRI_STEP_NUM   = 232964 = 4 * 58241
 * Eliminates libgcc __udivmodsi4 + 32-bit call setup (-160 B Flash and faster!). */
static uint16_t __attribute__((noinline)) ApuTimerToStep(uint16_t timer, bool is_tri) {
    if (timer < 8u) return 0u;
    uint16_t denom = (uint16_t)(timer + 1u);
    uint16_t q = 58241u / denom;
    uint16_t r = 58241u % denom;
    if (is_tri) return (uint16_t)((q << 2) + (uint16_t)(((uint16_t)(r << 2) + (denom >> 1)) / denom));
    return (uint16_t)((q << 3) + (uint16_t)(((uint16_t)(r << 3) + (denom >> 1)) / denom));
}

static void __attribute__((noinline)) ApuStoreStep(volatile uint8_t *lo, volatile uint8_t *hi, uint16_t step) {
    uint8_t sreg = SREG;
    cli();
    *lo = (uint8_t)(step & 0xFFu);
    *hi = (uint8_t)(step >> 8);
    SREG = sreg;
}

static void __attribute__((noinline)) ApuApplyPulse(uint8_t ch, uint8_t ctrl, uint16_t timer, bool reset_phase) {
    uint8_t vol4 = (uint8_t)(ctrl & 0x0Fu);
    uint16_t step = ApuTimerToStep(timer, false);
    uint8_t duty = ApuDutyFromCtrl(ctrl);
    uint8_t amp  = (step != 0u) ? (uint8_t)(vol4 + (vol4 >> 1)) : 0u;
    if (reset_phase || (vol4 > 0u && g_apu.vol[ch] == 0u)) g_apu.retrig |= (uint8_t)(1u << ch);
    g_apu.vol[ch] = vol4;
    g_apu.step[ch] = step;
    if (ch == 0u) {
        ApuPulse1DutyLimit = duty;
        ApuPulse1Amp = amp;
        ApuStoreStep(&ApuPulse1StepLo, &ApuPulse1StepHi, step);
        if (reset_phase) ApuStoreStep(&ApuPulse1PhaseLo, &ApuPulse1PhaseHi, 0u);
    } else {
        ApuPulse2DutyLimit = duty;
        ApuPulse2Amp = amp;
        ApuStoreStep(&ApuPulse2StepLo, &ApuPulse2StepHi, step);
        if (reset_phase) ApuStoreStep(&ApuPulse2PhaseLo, &ApuPulse2PhaseHi, 0u);
    }
}

static void ApuApplyTriangle(uint8_t linear, uint16_t timer, bool reset_phase) {
    uint8_t on = ((linear & 0x7Fu) != 0u) ? 1u : 0u;
    uint16_t step = ApuTimerToStep(timer, true);
    if (on) {
        uint16_t prev = g_apu.step[2];
        uint16_t diff = (step >= prev) ? (uint16_t)(step - prev) : (uint16_t)(prev - step);
        uint16_t vib_lim = (uint16_t)(prev >> 5);
        if (vib_lim < 2u) vib_lim = 2u;
        bool is_vib = (g_apu.vol[2] != 0u && diff > 0u && diff < vib_lim);
        if (!g_apu.vol[2] || (reset_phase && !is_vib)) {
            g_apu.retrig |= 0x04u;
        }
    }
    g_apu.vol[2] = on;
    g_apu.step[2] = step;
    ApuTriAmp = (on && step != 0u) ? 1u : 0u;
    ApuStoreStep(&ApuTriStepLo, &ApuTriStepHi, step);
}

static void ApuApplyNoise(uint8_t ctrl, uint8_t period_reg, bool retrig) {
    uint8_t vol4 = (uint8_t)(ctrl & 0x0Fu);
    uint8_t p = (uint8_t)(period_reg & 0x0Fu);
    if (retrig || (vol4 > g_apu.n_vol4 && (uint8_t)(vol4 - g_apu.n_vol4) >= 2u) || (vol4 > 0u && g_apu.n_vol4 == 0u)) {
        g_apu.retrig |= 0x08u;
    }
    g_apu.n_vol4 = vol4;
    g_apu.n_period = p;
    ApuNoiseMode = (period_reg & 0x80u) ? 1u : 0u;
    uint8_t rel = pgm_read_byte(&ApuNoiseReloadByPeriod[p]);
    ApuNoiseReload8 = rel;
    if (ApuNoiseDivider8 == 0u || ApuNoiseDivider8 > rel) ApuNoiseDivider8 = rel;
    ApuNoiseAmp = vol4;
}

static void ApuSilenceChannels(uint8_t mask) {
    if (mask & 0x01u) { g_apu.vol[0] = 0; g_apu.step[0] = 0; ApuPulse1Amp = 0; }
    if (mask & 0x02u) { g_apu.vol[1] = 0; g_apu.step[1] = 0; ApuPulse2Amp = 0; }
    if (mask & 0x04u) { g_apu.vol[2] = 0; g_apu.step[2] = 0; ApuTriAmp = 0; }
    if (mask & 0x08u) { g_apu.n_vol4 = 0; ApuNoiseAmp = 0; }
}

static inline void ApuSilenceAll(void) {
    ApuSilenceChannels(0x0Fu);
}

/* ---------------------------------------------------------------------------
 * 18 Authentic NES 2A03 Sound Effects (extracted from original Lolo 1 & 2 ROMs!)
 * Plays real 60 Hz $4000-$400F register streams from data/generated/lolo_sfx.inc,
 * driving BOTH the inline 2A03 mixer AND the 31.468 kHz BRR4 Coprocessor!
 * Hijacks only the active SFX's channels (ch_mask) and restores BGM cleanly on exit!
 * --------------------------------------------------------------------------- */
#define SFX_HEART       0
#define SFX_HEARTSHOT   1
#define SFX_SHOOT       2
#define SFX_EGGED       3
#define SFX_SPLASH      4
#define SFX_FLYAWAY     5
#define SFX_CHEST_OPEN  6
#define SFX_DOOR_OPEN   7
#define SFX_POWER       8
#define SFX_HAMMER      9
#define SFX_MEDUSA      10
#define SFX_GOL_FIRE    11
#define SFX_LEEPER_ZZZ  12
#define SFX_EXPLODE     13
#define SFX_MENU_MOVE   14
#define SFX_MENU_OK     15
#define SFX_MENU_ERR    16
#define SFX_VICTORY     17
#define NUM_SFX         18

#define SFX_BUF_SIZE 32u
#define SFX_BUF_MASK 31u
static uint8_t          g_sfx_buf[SFX_BUF_SIZE];
static volatile uint8_t g_sfx_rd        = 0;
static volatile uint8_t g_sfx_wr        = 0;
static volatile uint8_t g_sfx_playing   = 0;
static volatile uint8_t g_sfx_new_req   = 0;
static volatile uint8_t g_sfx_end_req   = 0;
static volatile uint8_t g_sfx_start_req = 0xFFu;
static uint32_t         g_sfx_pos       = 0;
static uint8_t          g_sfx_wait      = 0;
static uint8_t          g_sfx_n_cool    = 0;
static uint8_t          g_sfx_regs[16];

static void ApuSilenceBgmVoices(void) {
    ApuSilenceChannels((uint8_t)(0x0Fu & ~g_apu.sfx_mask));
}

static void TriggerFx(uint8_t sfx_id, uint8_t vol, bool retrig) {
    (void)vol; (void)retrig;
    if (sfx_id >= NUM_SFX) return;
    g_sfx_start_req = sfx_id;
}

static volatile uint8_t g_bgm_playing = 0;

static void __attribute__((noinline)) ApuApplyRegs(const uint8_t *regs, uint8_t mask, uint8_t rst_mask, bool is_sfx) {
    if (mask & 0x01u) {
        uint16_t t1 = (uint16_t)regs[2] | (((uint16_t)regs[3] & 0x07u) << 8);
        ApuApplyPulse(0u, regs[0], t1, (rst_mask & 0x01u) != 0u);
    }
    if (mask & 0x02u) {
        uint16_t t2 = (uint16_t)regs[6] | (((uint16_t)regs[7] & 0x07u) << 8);
        ApuApplyPulse(1u, regs[4], t2, (rst_mask & 0x02u) != 0u);
    }
    if (mask & 0x04u) {
        uint16_t tt = (uint16_t)regs[10] | (((uint16_t)regs[11] & 0x07u) << 8);
        ApuApplyTriangle(regs[8], tt, (rst_mask & 0x04u) != 0u);
    }
    if (mask & 0x08u) {
        bool force_rt = ((rst_mask & 0x08u) != 0u);
        if (is_sfx) {
            uint8_t p_new = (uint8_t)(regs[14] & 0x0Fu);
            uint8_t v_new = (uint8_t)(regs[12] & 0x0Fu);
            if (v_new > 0u && g_sfx_n_cool == 0u && (p_new != g_apu.n_period || g_apu.n_vol4 == 0u)) {
                force_rt = true;
                g_sfx_n_cool = 3u;
            }
        }
        ApuApplyNoise(regs[12], regs[14], force_rt);
    }
}

static void SfxRestoreChannels(uint8_t mask) {
    if (!mask) return;
    if (g_bgm_playing) {
        ApuApplyRegs(g_bgm_regs, (uint8_t)(mask & ~g_apu.sfx_mask), 0u, false);
    } else {
        ApuSilenceChannels(mask);
    }
}

static inline uint8_t Audio_SfxAvail(void) {
    return (uint8_t)((g_sfx_wr - g_sfx_rd) & SFX_BUF_MASK);
}

static void __attribute__((noinline)) Audio_RefillRingBuf(
    uint8_t *buf, volatile uint8_t *wrp, volatile uint8_t *rdp,
    uint32_t *posp, uint8_t mask, uint8_t target_fill)
{
    uint8_t wr = *wrp;
    uint8_t avail = (uint8_t)((wr - *rdp) & mask);
    if (avail >= target_fill) return;
    uint8_t need = (uint8_t)(target_fill - avail);
    uint32_t pos = *posp;
    SpiRam_ReadToRing(pos, need, buf, wr, mask);
    asm volatile("" ::: "memory");
    *wrp = (uint8_t)((wr + need) & mask);
    *posp = pos + (uint32_t)need;
}

static void Audio_RefillSfx(void) {
    uint8_t sid = g_sfx_start_req;
    if (sid != 0xFFu) {
        g_sfx_start_req = 0xFFu;
        g_sfx_playing = 0u;
        g_sfx_end_req = 0u;
        g_sfx_rd = 0u;
        g_sfx_wr = 0u;
        g_sfx_pos = g_sfx_base_addr + (uint32_t)pgm_read_word(&LoloSfxOffs[sid]);
        Audio_RefillRingBuf(g_sfx_buf, &g_sfx_wr, &g_sfx_rd, &g_sfx_pos, SFX_BUF_MASK, SFX_BUF_MASK);
        asm volatile("" ::: "memory");
        g_sfx_new_req = 1u;
        asm volatile("" ::: "memory");
        g_sfx_playing = 1u;
        return;
    }
    if (g_sfx_end_req) {
        g_sfx_playing = 0u;
        g_sfx_end_req = 0u;
        return;
    }
    if (g_sfx_playing && Audio_SfxAvail() < 16u) {
        Audio_RefillRingBuf(g_sfx_buf, &g_sfx_wr, &g_sfx_rd, &g_sfx_pos, SFX_BUF_MASK, SFX_BUF_MASK);
    }
}

static void __attribute__((noinline)) SfxTick(void) {
    if (g_sfx_n_cool > 0u) g_sfx_n_cool--;
    if (!g_sfx_playing || g_sfx_end_req) return;

    uint8_t rd = g_sfx_rd;
    uint8_t avail = (uint8_t)((g_sfx_wr - rd) & SFX_BUF_MASK);
    if (g_sfx_new_req) {
        if (avail == 0u) return;
        g_sfx_new_req = 0u;
        uint8_t prev_mask = g_apu.sfx_mask;
        g_apu.sfx_mask = 0u;
        if (prev_mask) SfxRestoreChannels(prev_mask);
        g_apu.sfx_mask = g_sfx_buf[rd];
        rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK);
        g_sfx_rd = rd;
        avail--;
        g_sfx_wait = 0u;
        g_sfx_n_cool = 0u;
        memset(g_sfx_regs, 0, sizeof(g_sfx_regs));
        ApuSilenceChannels(g_apu.sfx_mask);
    }

    if (g_sfx_wait > 0u) {
        g_sfx_wait--;
        return;
    }
    if (avail == 0u) return;

    uint8_t cmd = g_sfx_buf[rd];
    if (cmd < 0x80u) {
        g_sfx_rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK);
        g_sfx_wait = cmd;
        return;
    }
    if (cmd == 0xFFu) {
        g_sfx_rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK);
        uint8_t old_mask = g_apu.sfx_mask;
        g_apu.sfx_mask = 0u;
        g_sfx_wait = 0u;
        g_sfx_end_req = 1u;
        g_sfx_playing = 0u;
        SfxRestoreChannels(old_mask);
        return;
    }

    rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK);
    uint8_t dirty = 0, rst = 0;
    for (;;) {
        uint8_t ch   = (uint8_t)((cmd >> 4) & 3u);
        uint8_t r0   = (uint8_t)(ch << 2);
        uint8_t cbit = (uint8_t)(1u << ch);
        if (cmd & 0x01u) { g_sfx_regs[r0 + 0u] = g_sfx_buf[rd]; rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK); }
        if (cmd & 0x02u) { g_sfx_regs[r0 + 2u] = g_sfx_buf[rd]; rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK); }
        if (cmd & 0x04u) { g_sfx_regs[r0 + 3u] = g_sfx_buf[rd]; rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK); }
        if (cmd & 0x08u) rst |= cbit;
        dirty |= cbit;
        if (!(cmd & 0x40u)) break;
        cmd = g_sfx_buf[rd];
        rd = (uint8_t)((rd + 1u) & SFX_BUF_MASK);
    }
    g_sfx_rd = rd;
    ApuApplyRegs(g_sfx_regs, dirty, rst, true);
}

/* ---------------------------------------------------------------------------
 * Lock-Free 64-Byte SPI-RAM-Backed Ring Buffer + 60 Hz VSync-Driven BGM Player
 *   - 63 B usable ring = ~16+ frames (270 ms) cushion -> ZERO stalls / hanging notes!
 *   - Refills directly from 14.3 MHz SPI RAM in ~0.35 scanlines (0 RAM-tile overlap!)
 * --------------------------------------------------------------------------- */
#define BGM_BUF_SIZE 64u
#define BGM_BUF_MASK 63u
static uint8_t          g_bgm_buf[BGM_BUF_SIZE];
static volatile uint8_t g_bgm_rd       = 0;
static volatile uint8_t g_bgm_wr       = 0;
static volatile uint8_t g_bgm_loop_req = 0;
static volatile uint8_t g_bgm_end_req  = 0;
static volatile uint8_t g_bgm_stop_req = 0;
static uint32_t g_bgm_pos      = 0;
static uint32_t g_bgm_loop_pos = 0;
static uint8_t  g_bgm_flags    = 0;
static uint8_t  g_bgm_wait     = 0;

static inline uint8_t Audio_RingAvail(void) {
    return (uint8_t)((g_bgm_wr - g_bgm_rd) & BGM_BUF_MASK);
}

static void Audio_RefillMin(uint8_t min_level) {
    Audio_RefillSfx();
    if (!g_bgm_playing) return;
    if (g_bgm_end_req) {
        g_bgm_playing = 0;
        g_bgm_end_req = 0;
        return;
    }
    if (g_bgm_loop_req) {
        /* ISR paused cleanly at 0xFE; safe to reset ring & rewind to loop point in SPI RAM! */
        g_bgm_rd  = 0;
        g_bgm_wr  = 0;
        g_bgm_pos = g_bgm_loop_pos;
        Audio_RefillRingBuf(g_bgm_buf, &g_bgm_wr, &g_bgm_rd, &g_bgm_pos, BGM_BUF_MASK, BGM_BUF_MASK);
        asm volatile("" ::: "memory");
        g_bgm_loop_req = 0;
        return;
    }
    if (Audio_RingAvail() < min_level) {
        Audio_RefillRingBuf(g_bgm_buf, &g_bgm_wr, &g_bgm_rd, &g_bgm_pos, BGM_BUF_MASK, BGM_BUF_MASK);
    }
}

/* Keep >=32 B cushion (> max 2-frame burst of 30 B across all 8 songs!) in ~0.35 scanlines! */
static void Audio_RefillIfNeeded(void) {
    Audio_RefillMin(32u);
}

/* Call right before transitions (Save_Store, LoadRoom, Banners) to top off full 63 B cushion! */
static void Audio_PrefillForTransition(void) {
    Audio_RefillMin(60u);
}

static void StopSong(void) {
    g_bgm_playing  = 0;
    g_bgm_loop_req = 0;
    g_bgm_end_req  = 0;
    asm volatile("" ::: "memory");
    g_bgm_stop_req = 1;
}

static void PlayMusicIdx(uint8_t idx) {
    StopSong();
    if (idx >= g_num_songs) return;
    SongMeta meta;
    if (!SD_LoadSongMeta(idx, &meta)) return;

    /* Safe to reset stream & ring while g_bgm_playing == 0 (ISR won't read g_bgm_buf!) */
    g_bgm_pos      = meta.start_addr;
    g_bgm_loop_pos = meta.loop_addr;
    g_bgm_flags    = meta.flags;
    g_bgm_rd       = 0;
    g_bgm_wr       = 0;
    g_bgm_loop_req = 0;
    g_bgm_end_req  = 0;

    /* Pre-fill full 63 B cushion before handing off to 60 Hz VSync ISR! */
    Audio_RefillRingBuf(g_bgm_buf, &g_bgm_wr, &g_bgm_rd, &g_bgm_pos, BGM_BUF_MASK, BGM_BUF_MASK);
    asm volatile("" ::: "memory");
    g_bgm_stop_req = 1; /* ensure clean shadow regs & wait=0 before frame 0 */
    asm volatile("" ::: "memory");
    g_bgm_playing  = 1;
}

static void __attribute__((noinline)) BgmStepFrame(void) {
    if (!g_bgm_playing || g_bgm_loop_req || g_bgm_end_req) return;
    if (g_bgm_wait > 0u) {
        g_bgm_wait--;
        return;
    }
    uint8_t rd = g_bgm_rd;
    uint8_t wr = g_bgm_wr;
    uint8_t avail = (uint8_t)((wr - rd) & BGM_BUF_MASK);
    if (avail == 0u) return;

    uint8_t cmd = g_bgm_buf[rd];
    if (cmd < 0x80u) {
        g_bgm_rd = (uint8_t)((rd + 1u) & BGM_BUF_MASK);
        g_bgm_wait = cmd;
        return;
    }
    if (cmd >= 0xFEu) {
        g_bgm_rd = (uint8_t)((rd + 1u) & BGM_BUF_MASK);
        if (cmd == 0xFEu && (g_bgm_flags & 1u)) {
            g_bgm_loop_req = 1u;
            g_bgm_wait = 0u;
        } else {
            g_bgm_end_req = 1u;
            ApuSilenceBgmVoices();
        }
        return;
    }

    uint8_t n = (uint8_t)((cmd & 0x0Fu) + 1u);
    if ((uint8_t)(1u + (n << 1)) > avail) return;

    rd = (uint8_t)((rd + 1u) & BGM_BUF_MASK);
    uint8_t dirty = 0, rst = 0;
    for (uint8_t i = 0; i < n; i++) {
        uint8_t r = g_bgm_buf[rd];
        rd = (uint8_t)((rd + 1u) & BGM_BUF_MASK);
        uint8_t v = g_bgm_buf[rd];
        rd = (uint8_t)((rd + 1u) & BGM_BUF_MASK);
        if (r < 16u) {
            g_bgm_regs[r] = v;
            uint8_t cbit = (uint8_t)(1u << (r >> 2));
            dirty |= cbit;
            if ((r & 3u) == 3u) rst |= cbit;
        }
    }
    g_bgm_rd = rd;
    ApuApplyRegs(g_bgm_regs, (uint8_t)(dirty & ~g_apu.sfx_mask), rst, false);
}

static void Audio_VsyncCallback(void) {
    if (!g_audio_isr_en) return;
    g_apu.retrig = 0;
    if (g_bgm_stop_req) {
        g_bgm_stop_req = 0;
        g_bgm_wait = 0;
        memset(g_bgm_regs, 0, sizeof(g_bgm_regs));
        ApuSilenceBgmVoices();
    }
    BgmStepFrame();
    SfxTick();
    if (g_audio_coproc_mode) {
        Coproc_TickFrame();
    }
}

static void Audio_Init(void) {
    g_audio_isr_en = 0;
    memset(g_bgm_regs, 0, sizeof(g_bgm_regs));
    memset(g_sfx_regs, 0, sizeof(g_sfx_regs));
    memset(&g_apu, 0, sizeof(g_apu));
    ApuSilenceAll();
    ApuLastSample = 0x80;
    ApuMidSample  = 0x80;
    ApuNoiseLfsr = 1;
    ApuNoiseDivider8 = 1;
    ApuNoiseReload8 = 1;
    g_sfx_rd = 0;
    g_sfx_wr = 0;
    g_sfx_playing = 0;
    g_sfx_new_req = 0;
    g_sfx_end_req = 0;
    g_sfx_start_req = 0xFFu;
    g_sfx_wait = 0;
    g_sfx_n_cool = 0;
    g_bgm_rd = 0;
    g_bgm_wr = 0;
    g_bgm_playing = 0;
    g_bgm_loop_req = 0;
    g_bgm_end_req = 0;
    g_bgm_stop_req = 0;
    SetUserPostVsyncCallback(Audio_VsyncCallback);
    g_audio_isr_en = 1;
}

/* Unified frame-advance helper for UI screens (audio ticks automatically in VSync ISR!) */
static void Lolo_WaitVsyncUI(void) {
    Audio_RefillIfNeeded();
    WaitVsync(1);
    g_frame++;
}

/* Gameplay frame-advance helper (Audio_RefillIfNeeded runs before Lolo_VramRestore!) */
static void Lolo_WaitVsyncPlay(void) {
    WaitVsync(1);
    g_frame++;
}
