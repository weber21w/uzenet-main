/* MegaBomber Coprocessor Edition Audio Engine (SNES BRR4 + 4-Ch Polyphonic SFX).
 *
 * Implements the exact adpcm_audio.h / StartSong / TriggerFx interface used by
 * all 29 MegaBomber maps and the Mode-1 Intro ROM, backed by the ESP8266/CUEX
 * 32-voice hardware APU (Voices 0..7 = SNES BRR4 music, Voices 8..10 = 3-ch
 * polyphonic SFX, Voice 11 = dedicated announcer voice clip).
 *
 * SPI RAM Bank 0 layout (ONLY 256 bytes used — 35.5 KiB sequence cache ELIMINATED!):
 *   0x0000..0x00FF : 256 B circular ADPCM4_FAST16 HSync ring (512 samples @ 15,734 Hz)
 *   All SNES song sequences stream directly inside ESP8266 via COPROC_VM_SYS_FLASH_READ,
 *   auto-ticked by COPROC_APU_RENDER_VM_TICK on every APU_RENDER / VOICE_APU_TICK!
 */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "coproc_link.h"
#include "coproc_voice.h"
#include "mb_bot_vm_abi.h"
#ifndef MEGABOMBER_INTRO
#include "coproc_chat.h"
#endif
#include "../bootfs.h"
#include "../bundle.h"
#define MB_COPROC_DEFINE_TABLES 1
#include "../data/coproc_audio.inc"
#include "../adpcm_sfx_ids.h"
#include "../adpcm_voice_ids.h"
#include "../adpcm_song_ids.h"
#include "../adpcm_cache_ids.h"
#include "../kernel/spiram.h"
#include "../scanlineMixer/coprocMixer.h"

#define CP_TRACK_TITLE          0U
#define CP_TRACK_SETUP          1U
#define CP_TRACK_PREGAME        2U
#define CP_TRACK_TROPHY         3U
#define CP_TRACK_DRAW           4U
#define CP_TRACK_MATCHWIN       5U
#define CP_TRACK_BOMB           6U
#define CP_TRACK_BOMB_CRITICAL  7U
#define CP_TRACK_EXTREME        8U
#define CP_TRACK_EXTREME_CRIT   9U
#define CP_TRACK_NONE           0xFFU

#define CP_APU_VOICES           12U

extern void WaitVsync(int count);
void MbAdpcmPrepareMatch(uint8_t theme);

unsigned char masterVolume = 255u;
bool playSong = false;

static volatile uint8_t cp_vsync_tick;
static uint8_t cp_last_tick;
static uint8_t cp_audio_ready;
static uint8_t cp_suspend_depth;
static uint8_t cp_current_song = MB_ADPCM_NO_SONG;
static uint8_t cp_paused;
static uint8_t cp_cached_sets;
static uint8_t cp_game_theme;
static uint8_t cp_game_critical;
static uint8_t cp_game_prepared;
static uint8_t cp_last_master_vol = 255u;
static uint8_t cp_last_play_state;
static uint8_t cp_tempo_delta;
static uint8_t cp_last_tempo_delta;
static uint8_t cp_explode_cycle;
static uint8_t cp_sfx_busy_frames;

/* Active track ID (all song cursor, Flash read-ahead, & channel state live in ESP8266 VM!) */
static uint8_t seq_track = CP_TRACK_NONE;
static uint8_t seq_oneshot; /* 0=looping, 1=oneshot armed, 2=oneshot active */

/* Compact SFX/Voice trigger queue (interleaved [id, vol] pairs) */
#define CP_SFX_Q_MAX 4U
static uint8_t sfx_q[CP_SFX_Q_MAX * 2U];
static uint8_t sfx_q_n;

static void prepare_foreground_spiram(void) {
    volatile uint8_t s = SPSR, d = SPDR; (void)s; (void)d;
    SPCR = (1u << SPE) | (1u << MSTR);
    SPSR = (1u << SPI2X);
    DDRB |= (1u << PB7) | (1u << PB5);
    PORTA |= _BV(PA4);
    DDRA  |= _BV(PA4);
}

void MbAdpcmSuspendForSpi(void) {
    if (cp_suspend_depth++) return;
    /* Align short SPI bursts to right after Phase 1 (GPIOR2==1 && !tx_open),
     * giving a 3-scanline (190 us) SPI-free window before Phase 0! */
    if (cp_audio_ready && (SREG & _BV(SREG_I))) {
        uint16_t guard = 4000u;
        while (guard-- && (GPIOR2 != 1u || cp_mix_tx_open)) { }
    }
    uint8_t sr = SREG;
    cli();
    cp_mix_spi_enabled = 0u;
    SREG = sr;
    /* Wait at most 1 scanline (~63 us) if Phase 0 just opened a 1-byte read. */
    while (cp_mix_tx_open) { }
    prepare_foreground_spiram();
}

void MbAdpcmResumeAfterSpi(void) {
    if (!cp_suspend_depth) return;
    if (--cp_suspend_depth) return;
    if (!cp_audio_ready) return;
    PORTA |= _BV(PA4);
    uint8_t sr = SREG;
    cli();
    cp_mix_spi_enabled = 1u;
    SREG = sr;
}

static void reset_hsync_ring(void) {
    MbAdpcmSuspendForSpi();
    uint8_t sr = SREG;
    cli();
    cp_mix_rd     = 0u;
    cp_mix_wr     = 0u;
    cp_mix_tx_open = 0u;
    cp_mix_state  = 0u;
    cp_mix_accum  = 0x80u;
    cp_mix_active = 0u;
    cp_mix_fifo0  = 0u;
    cp_mix_fifo1  = 0u;
    GPIOR0        = 0u;
    GPIOR2        = 0u;
    sound_enabled = 1u;
    SREG = sr;
    MbAdpcmResumeAfterSpi();
}

#ifndef MEGABOMBER_INTRO
extern uint8_t mb_phase_scratch[32];
#endif

static uint8_t __attribute__((noinline)) apu_map_one_sample(uint8_t dst_id, uint8_t gid) {
    /* MbCoprocSampleDef (12 B) maps directly onto buf[6..17] of the 26-byte
     * COPROC_CMD_APU_SAMPLE_MAP payload; reuse mb_phase_scratch on maps 0..28
     * so ZERO bytes of AVR stack are consumed across HSync/VSync nesting! */
#ifdef MEGABOMBER_INTRO
    uint8_t buf[2u + sizeof(coproc_apu_sample_entry_t)];
#else
    uint8_t *buf = mb_phase_scratch;
#endif
    memset(buf, 0, 2u + sizeof(coproc_apu_sample_entry_t));
    if (!MbCoprocFlashLoad(MB_COPROC_SAMPLE_TABLE_OFF + (uint32_t)gid * sizeof(MbCoprocSampleDef),
                           buf + 6u, (uint16_t)sizeof(MbCoprocSampleDef)))
        return 0u;
    *(uint32_t *)(buf + 6u) += mb_cp_flash_base;
    buf[0]  = 1u;
    buf[2]  = dst_id;
    buf[3]  = buf[16]; /* codec */
    buf[4]  = buf[17]; /* flags */
    buf[16] = 0u;
    buf[17] = 0u;
    return MbCoprocCmdShortAck(COPROC_CMD_APU_SAMPLE_MAP, buf, (uint8_t)(2u + sizeof(coproc_apu_sample_entry_t)));
}

#ifdef MEGABOMBER_INTRO
static uint8_t __attribute__((noinline)) apu_map_fixed_samples(void) {
    for (uint8_t i = 0u; i < 22u; i++) {
        if (!apu_map_one_sample(i, i)) return 0u;
    }
    return 1u;
}
#endif

static uint8_t __attribute__((noinline)) apu_configure_only(void) {
    coproc_cmd_apu_config_t cfg;
#ifdef MEGABOMBER_INTRO
    memset(&cfg, 0, sizeof(cfg));
    cfg.flags = COPROC_APU_FLAG_FREE;
    (void)MbCoprocCmdShortAck(COPROC_CMD_APU_CONFIG, &cfg, (uint8_t)sizeof(cfg));
#endif
    static const coproc_cmd_apu_config_t k_cfg PROGMEM = {
        .num_voices = CP_APU_VOICES,
        .flags      = COPROC_APU_FLAG_SOFT_CLIP,
        .out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16,
        .oversample = 2u,
        .out_rate   = 7867u,
        .tick_hz    = 960u,
        .master_vol = 255u
    };
    memcpy_P(&cfg, &k_cfg, sizeof(cfg));
    cfg.master_vol = masterVolume;
    if (!MbCoprocCmdShortAck(COPROC_CMD_APU_CONFIG, &cfg, (uint8_t)sizeof(cfg)))
        return 0u;
    cp_last_master_vol = masterVolume;
    return 1u;
}

static uint8_t apu_configure_and_map_fixed(void) {
    if (!apu_configure_only()) return 0u;
#ifdef MEGABOMBER_INTRO
    /* Map fixed SFX (0..16) + Announcer Voices (17..21) once at cold boot;
     * warm map swaps preserve a->samples[0..21] while resetting ADPCM4 state! */
    return apu_map_fixed_samples();
#else
    return 1u;
#endif
}

#ifdef MEGABOMBER_INTRO
/* Verify whether COPROC_AUDIO.DAT is already cached in ESP 4 MiB Flash. */
uint8_t MbCoprocFlashAudioValid(void) {
    if (!MbCoprocReady() || !MbCoprocFlashReady()) return 0u;
    uint8_t hdr[16];
    if (!MbCoprocFlashLoad(0UL, hdr, 16u)) return 0u;
    if (memcmp_P(hdr, PSTR("MBCPAUD1"), 8u) != 0) return 0u;
    uint32_t tb = (uint32_t)hdr[8] | ((uint32_t)hdr[9] << 8) |
                  ((uint32_t)hdr[10] << 16) | ((uint32_t)hdr[11] << 24);
    uint32_t crc = (uint32_t)hdr[12] | ((uint32_t)hdr[13] << 8) |
                   ((uint32_t)hdr[14] << 16) | ((uint32_t)hdr[15] << 24);
    return (uint8_t)(tb == MB_COPROC_AUDIO_BYTES && crc == MB_COPROC_AUDIO_CRC32);
}
#endif

static uint8_t __attribute__((noinline)) apu_map_track_samples(uint8_t tid) {
    uint32_t off = MB_COPROC_TRACK_TABLE_OFF + (uint32_t)tid * sizeof(MbCoprocTrackDef) + 13UL;
    uint8_t b = 0u, cnt = 0u;
    for (uint8_t i = 0u; i <= cnt; i++) {
        if (!MbCoprocFlashLoad(off++, &b, 1u)) return 0u;
        if (i == 0u) cnt = b;
        else if (!apu_map_one_sample((uint8_t)(21u + i), b)) return 0u;
    }
    return 1u;
}

static uint8_t __attribute__((noinline)) start_coproc_track(uint8_t tid) {
    if (!cp_audio_ready || tid >= MB_COPROC_TRACK_COUNT) return 0u;
    if (mb_cp_bot_pending) MbCoprocBotCollect();
    if (!apu_map_track_samples(tid)) return 0u;

    /* VM reads MbCoprocTrackDef (seq offset/len/loop + SNES echo) directly from
     * ESP 4 MiB Flash via __flash_read — fire-and-forget 8-byte NO_ACK! */
    struct MbSeqLoadReq lr;
    lr.cmd        = MB_VM_CMD_SEQ_LOAD;
    lr.tid        = tid;
    lr.master_vol = masterVolume;
#ifdef MEGABOMBER_INTRO
    lr.arena_id   = 0xFFu;
#else
    lr.arena_id   = (tid >= CP_TRACK_BOMB) ? (uint8_t)MAP : 0xFFu;
#endif
    lr.fbase_lo   = (uint16_t)(mb_cp_flash_base & 0xFFFFu);
    lr.fbase_hi   = (uint16_t)(mb_cp_flash_base >> 16);
    MbCoprocTxVmStepNoAckHdr((uint16_t)sizeof(lr));
    MbCoprocTxRawBuf(&lr, (uint8_t)sizeof(lr));

    seq_track           = tid;
    seq_oneshot         = (uint8_t)(tid == CP_TRACK_PREGAME ? 1u : 0u);
    cp_last_master_vol  = masterVolume;
    cp_last_play_state  = 1u;
    cp_tempo_delta      = 0u;
    cp_last_tempo_delta = 0u;
    return 1u;
}

void MbCoprocSetTempoBoost(uint8_t boost) {
    cp_tempo_delta = boost;
}

void MbCoprocPlayTrackId(uint8_t tid) {
    playSong = true;
    cp_paused = 0u;
    if (!start_coproc_track(tid)) playSong = false;
}

static void __attribute__((noinline)) cp_flush_seq_ctl(void) {
    uint8_t want_play = (uint8_t)(playSong && !cp_paused && seq_track < MB_COPROC_TRACK_COUNT);
    uint8_t fl = 0u;
    if (masterVolume != cp_last_master_vol) {
        fl |= MB_VM_SEQC_SET_MV;
        cp_last_master_vol = masterVolume;
    }
    if (want_play != cp_last_play_state) {
        fl |= MB_VM_SEQC_SET_PLAY;
        cp_last_play_state = want_play;
    }
    if (cp_tempo_delta != cp_last_tempo_delta) {
        fl |= MB_VM_SEQC_SET_TEMPO;
        cp_last_tempo_delta = cp_tempo_delta;
    }
    if (!fl && !sfx_q_n) return;
    uint8_t nsfx = sfx_q_n;
    uint8_t hdr[6] = { MB_VM_CMD_SEQ_CTL, fl, masterVolume, want_play, cp_tempo_delta, nsfx };
    MbCoprocTxVmStepNoAckHdr((uint16_t)(6u + (nsfx << 1)));
    MbCoprocTxRawBuf(hdr, 6u);
    if (nsfx) MbCoprocTxRawBuf(sfx_q, (uint8_t)(nsfx << 1));
    sfx_q_n = 0u;
}

static void __attribute__((noinline)) cp_commit_apu_ring(const uint8_t *src, uint8_t enc_n, uint8_t amask) {
    uint8_t wr = cp_mix_wr;
    MbAdpcmSuspendForSpi();
    MbCoprocSpiWriteRing(wr, src, enc_n);
    cp_mix_wr = (uint8_t)(wr + enc_n);
    MbAdpcmResumeAfterSpi();
    if (seq_oneshot) {
        if (amask) seq_oneshot = 2u;
        else if (seq_oneshot == 2u) {
            playSong           = false;
            seq_track          = CP_TRACK_NONE;
            seq_oneshot        = 0u;
            cp_last_play_state = 0u;
        }
    }
}

static void __attribute__((noinline)) service_voice_and_apu(uint8_t need_apu, uint8_t used) {
    /* Single shared 88 B buffer for BOTH VOICE_APU_TICK and APU_RENDER so
     * AVR peak stack never grows above Build 11's 88 B frame!
     * pkt[3] = apu_active, pkt[4..87] = 84 B ADPCM4 in both paths. */
    uint8_t pkt[4u + 84u];
    if (MbCoprocVoiceActive()) {
        uint8_t vrc = MbCoprocVoiceService(need_apu, pkt + 3u);
        if (vrc == 2u) {
            cp_commit_apu_ring(pkt + 4u, 84u, pkt[3]);
            return;
        }
        if (vrc == 1u && used >= 72u) return;
    }
    if (!need_apu) return;
    if (used >= 72u && !MbCoprocInBottomVblank()) return;
    {
        coproc_cmd_apu_render_t *ren = (coproc_cmd_apu_render_t *)pkt;
        ren->sample_count = 168u;
        ren->out_fmt      = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ren->flags        = COPROC_APU_RENDER_VM_TICK;
        MbCoprocTxShort(COPROC_CMD_APU_RENDER, ren, (uint8_t)sizeof(*ren));
    }
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (MbCoprocRxFrame(&op, pkt, (uint16_t)sizeof(pkt), &plen, 30u) &&
        op == COPROC_RSP_APU_PCM && plen >= (uint16_t)(4u + 84u)) {
        cp_commit_apu_ring(pkt + 4u, 84u, pkt[3]);
    }
}

void MbCoprocVsyncService(void) {
    /* VSync ISR: keep ultra-short (never do UART/SPI inside ISR!). */
    cp_vsync_tick++;
}

void MbAdpcmVsyncService(void) {
    MbCoprocVsyncService();
}

void MbAdpcmService(void) {
    /* Drain any PA7-buffered async Bot VM result (~0.08-0.13 ms) before APU I/O. */
    if (mb_cp_bot_pending) MbCoprocBotCollect();
    if (cp_vsync_tick == cp_last_tick) return;
    cp_last_tick = cp_vsync_tick;
#ifndef MEGABOMBER_INTRO
    MbChatService();
#endif
    if (!cp_audio_ready) return;

    if (cp_sfx_busy_frames) cp_sfx_busy_frames--;
    cp_flush_seq_ctl();

    /* Single 168-sample (84 B = 1.28-frame) refill skips ~1 in 4 VBlanks cleanly.
     * When voice chat is active, combine VOICE_TICK + VM_TICK + APU_RENDER into
     * ONE single VBlank transaction (COPROC_CMD_VOICE_APU_TICK)! */
    uint8_t used = (uint8_t)(cp_mix_wr - cp_mix_rd);
    uint8_t bot_yield = mb_cp_bot_tx_next;
    mb_cp_bot_tx_next = 0u;
    uint8_t need_apu = (uint8_t)(used < 156u && !(bot_yield && used >= 100u));
    if (need_apu || MbCoprocVoiceActive()) {
        service_voice_and_apu(need_apu, used);
    }
}

void MbAdpcmWaitVsync(int count) {
    while (count--) {
        WaitVsync(1);
        MbAdpcmService();
    }
}

extern volatile bool fadeActive;

static void __attribute__((noinline)) cp_wait_fade(bool blocking) {
    if (blocking) {
        while (fadeActive) {
            WaitVsync(1);
            MbAdpcmService();
        }
    }
}

void MbCoprocFadeOut(u8 speed, bool blocking) {
    FadeOut(speed, false);
    cp_wait_fade(blocking);
}

void MbCoprocFadeIn(u8 speed, bool blocking) {
    FadeIn(speed, false);
    cp_wait_fade(blocking);
}

void __attribute__((noinline)) MbAdpcmInit(uint8_t cache_mask, uint8_t resume_to_game) {
    cp_cached_sets = (uint8_t)(MB_ADPCM_CACHE_MENU | MB_ADPCM_CACHE_GAME |
                               (cache_mask & MB_ADPCM_CACHE_THEME_EXTREME));
    cp_game_theme = (cp_cached_sets & MB_ADPCM_CACHE_THEME_EXTREME) ? 1u : 0u;

    reset_hsync_ring();

    /* Attach to already-running PA7/coproc link (or cold boot if needed). */
    if (!MbCoprocWarmAttach()) return;
#ifdef MEGABOMBER_INTRO
    if (!MbCoprocFlashAudioValid()) return;
#else
    if (!MbCoprocFlashReady()) return;
#endif
    if (!apu_configure_and_map_fixed()) return;
    if (!MbCoprocLoadVm()) return;

    cp_audio_ready = 1u;
    cp_mix_spi_enabled = 1u;
#ifndef MEGABOMBER_INTRO
    MbCoprocVoiceRestore();
#endif
    if (resume_to_game) {
        MbAdpcmPrepareMatch(cp_game_theme);
        cp_game_prepared = 1u;
    }
}

uint8_t MbAdpcmReady(void)     { return cp_audio_ready; }
uint8_t MbAdpcmSfxBusy(void)   { return (uint8_t)(cp_sfx_busy_frames != 0u); }
uint8_t MbAdpcmCacheMask(void) { return cp_cached_sets; }
uint8_t MbAdpcmTheme(void)     { return cp_game_theme; }

void MbAdpcmPrepareMenu(void) {
    cp_game_critical = 0u;
    cp_game_prepared = 0u;
}

void MbAdpcmPrepareMatch(uint8_t theme) {
    (void)theme;
    cp_game_critical = 0u;
    if (cp_game_prepared) { cp_game_prepared = 0u; return; }
    cp_cached_sets ^= MB_ADPCM_CACHE_THEME_EXTREME;
    cp_game_theme = (cp_cached_sets & MB_ADPCM_CACHE_THEME_EXTREME) ? 1u : 0u;
}

void MbAdpcmSelectMatch(void) {
    cp_game_prepared = 0u;
    MbAdpcmPrepareMatch(0u);
    cp_game_prepared = 1u;
}

void InitMusicPlayer(const struct PatchStruct *p) { (void)p; }
void SetMasterVolume(unsigned char v) { masterVolume = v; }

static const uint8_t k_song_tid[8] PROGMEM = {
    CP_TRACK_TITLE, CP_TRACK_PREGAME, CP_TRACK_TROPHY, CP_TRACK_DRAW,
    CP_TRACK_NONE,  CP_TRACK_BOMB,    CP_TRACK_SETUP,  CP_TRACK_MATCHWIN
};

void __attribute__((noinline)) StartSong(u16 song) {
    uint8_t id = (uint8_t)song;
    cp_current_song = id;
    cp_paused = 0u;
    if (id >= 8u) { playSong = false; return; }
    uint8_t tid = pgm_read_byte(&k_song_tid[id]);
    if (id == STAGE_SONG_OFFSET)
        tid = (uint8_t)(CP_TRACK_BOMB + (cp_game_theme << 1) + cp_game_critical);
    /* Keep looping menu music playing continuously when moving between menus! */
    if (tid == seq_track && playSong && tid == CP_TRACK_SETUP) return;
    playSong = true;
    if (tid == CP_TRACK_NONE || !start_coproc_track(tid)) playSong = false;
}

void StopSong(void) {
    cp_paused = 1u;
    playSong = false;
}

void ResumeSong(void) {
    if (seq_track < MB_COPROC_TRACK_COUNT) {
        cp_paused = 0u;
        playSong = true;
    }
}

void RestartSong(void) {
    if (cp_current_song != MB_ADPCM_NO_SONG) StartSong(cp_current_song);
}

void MbAdpcmEnterCritical(void) {
    if (cp_game_critical) return;
    cp_game_critical = 1u;
    if (cp_current_song == STAGE_SONG_OFFSET) StartSong(STAGE_SONG_OFFSET);
}

static void __attribute__((noinline)) enqueue_sample(uint8_t sid, uint8_t volume) {
    if (cp_audio_ready && sfx_q_n < CP_SFX_Q_MAX) {
        uint8_t o = (uint8_t)(sfx_q_n << 1);
        sfx_q[o]      = sid;
        sfx_q[o + 1u] = (uint8_t)(volume - (volume >> 3));
        sfx_q_n++;
        uint8_t busy = (sid == MB_SFX_BELL) ? 140u : 18u;
        if (cp_sfx_busy_frames < busy) cp_sfx_busy_frames = busy;
    }
}

void __attribute__((noinline)) MbAdpcmTriggerSfx(u8 id, u8 volume, bool retrig) {
    (void)retrig;
    if (id < MB_COPROC_SFX_COUNT) enqueue_sample(id, volume);
}

void __attribute__((noinline)) MbAdpcmTriggerVoice(u8 id, u8 volume, bool retrig) {
    (void)retrig;
    if (id < MB_COPROC_VOICE_COUNT) enqueue_sample((uint8_t)(MB_COPROC_SFX_COUNT + id), volume);
}

static const uint8_t k_fx_sid[12] PROGMEM = {
    MB_SFX_CURSOR, 255u, 255u, 254u, 255u, MB_SFX_PICKUP,
    MB_SFX_BELL, MB_SFX_BELL, MB_SFX_PLANT, MB_SFX_BOUNCE, MB_SFX_BOUNCE, MB_SFX_EXPLODE3
};

void __attribute__((noinline)) TriggerFx(unsigned char patch, unsigned char volume, bool retrig) {
    if (patch >= 12u) return;
    uint8_t id = pgm_read_byte(&k_fx_sid[patch]);
    if (id == 255u) return;
    if (id == 254u) {
        id = (uint8_t)(MB_SFX_EXPLODE1 + cp_explode_cycle);
        if (++cp_explode_cycle >= 3u) cp_explode_cycle = 0u;
    }
    MbAdpcmTriggerSfx(id, volume, retrig);
}
