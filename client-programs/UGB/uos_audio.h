#pragma once
#include <stdint.h>
#include <defines.h>
#include "uos_spi.h"

/* UNOS buffered audio owns the stock VSYNC mix-buffer geometry. There are 253
 * normal HSync samples plus 9 line-rate samples spread across the 18 half-line
 * PRE-EQ/EQ/POST-EQ pulses, so each producer bank is the stock 262 samples. */
#define UOS_AUDIO_BANK_SAMPLES   MIX_BANK_SIZE
#define UOS_AUDIO_BUFFER_SAMPLES MIX_BUF_SIZE

#define UOS_ADPCM_BITS_1 1u
#define UOS_ADPCM_BITS_2 2u
#define UOS_ADPCM_BITS_4 4u

typedef struct {
    uint8_t bits;
    uint8_t bank;
    uint16_t start_addr;
    uint16_t byte_length;
    uint16_t byte_pos;
    uint8_t init_accumulator;
    uint8_t init_slope;
    uint8_t accumulator;
    uint8_t slope;
    uint8_t up_count;
    uint8_t down_count;
    uint8_t neutral_count;
    uint8_t packed;
    uint8_t symbols_left;
    uint8_t loop;
    uint8_t active;
    UosSpiSeqReader reader;
} UosAdpcmStream;

typedef struct {
    uint16_t fills;
    uint16_t last_samples;
    uint16_t last_source_bytes;
    uint16_t total_source_bytes;
    uint16_t last_spi_yields;
    uint8_t underruns;
    uint8_t bits;
    uint8_t enabled;
} UosAudioStats;

/* Low-level native OS calls. A stream begins at a synchronization point whose
 * accumulator and adaptive slope are supplied by the caller. Adaptation
 * counters reset at that point, matching dconvert/UzeNet packet semantics. */
void UosAdpcmStart(UosAdpcmStream *s,uint8_t bits,uint8_t bank,uint16_t addr,
                   uint16_t byte_length,uint8_t accumulator,uint8_t slope,
                   uint8_t loop);
void UosAdpcmStop(UosAdpcmStream *s);
uint16_t UosAdpcm1Decode(UosAdpcmStream *s,volatile uint8_t *dst,uint16_t samples);
uint16_t UosAdpcm2Decode(UosAdpcmStream *s,volatile uint8_t *dst,uint16_t samples);
uint16_t UosAdpcm4Decode(UosAdpcmStream *s,volatile uint8_t *dst,uint16_t samples);

/* High-value direct variants: destination is the inactive 262-sample sound
 * bank. These are the intended UosCall implementation targets. */
uint16_t UosAdpcm1ToSoundBank(UosAdpcmStream *s);
uint16_t UosAdpcm2ToSoundBank(UosAdpcmStream *s);
uint16_t UosAdpcm4ToSoundBank(UosAdpcmStream *s);

/* System music service used by pass 17's real-time stress test. */
void UosAudioInstallStressMusic(void);
void UosAudioInit(void);
/* Wait for the real VSYNC bank-flip point, not the end of active video. */
void UosAudioWaitFrame(void);
void UosAudioService(void);
volatile uint8_t *UosAudioBeginExternalFill(void);
void UosAudioCommitExternalFill(void);
void UosAudioSetEnabled(uint8_t enabled);
uint8_t UosAudioIsEnabled(void);
const UosAudioStats *UosAudioGetStats(void);

/* VM-facing start call: one global background music stream for now. */
uint8_t UosAudioStartNative(uint8_t bits,uint8_t bank,uint16_t addr,
                            uint16_t bytes,uint8_t accumulator,uint8_t slope,
                            uint8_t loop);
void UosAudioStopNative(void);

/* Mixer-owned state used only to make 18 half-lines consume 9 samples. */
extern volatile uint8_t uos_audio_half_phase;
/* Producer/consumer deadline handshake. Foreground sets bank_ready only after
 * a complete inactive bank exists; the VSYNC mixer repeats the current bank
 * rather than playing a half-written one when a deadline is missed. */
extern volatile uint8_t uos_audio_bank_ready;
extern volatile uint8_t uos_audio_underruns;
extern volatile uint8_t uos_audio_frame_counter;
