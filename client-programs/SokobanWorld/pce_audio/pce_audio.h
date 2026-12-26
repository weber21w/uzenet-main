/*
 * pce_audio.h — Unified PC Engine (HuC6280 PSG) Audio Engine for Sokoban World.
 *
 * Automatically detects the UzeNet ESP8266 Coprocessor at boot:
 *   - Coprocessor present : 31,468 Hz 2x-oversampled HuC6280 APU (VM + BRR4-f01)
 *   - No coprocessor      : 15,734 Hz native AVR 6-ch HuC6280 PSG HSYNC mixer
 * Both modes execute the bit-exact Bank 0C MML driver over the verbatim original
 * Soukoban World (Japan).pce music, SFX, and wavetable data from SOKOWRLD.DAT.
 */
#ifndef PCE_AUDIO_H
#define PCE_AUDIO_H

#include <stdint.h>
#include <petitfatfs/pff.h>

/* Sound effect IDs matching Sokoban World's existing constants */
#define SFX_TARGET      40u
#define SFX_TARGET_VOL  60u
#define SFX_INVALID     41u
#define SFX_INVALID_VOL 52u

/* Emulator audio-rate hint (2-cycle no-op on real ATmega644 hardware;
 * tells cuzebox-ex to sample OCR2A at 1x = 15,734 Hz or 2x = 31,468 Hz). */
#ifndef EMU_HINT_AUDIO_RATE
#define EMU_HINT_AUDIO_RATE 0x86U
#endif
#ifndef PCE_EMU_AUDIO_RATE_HINT
#ifdef __AVR__
#define PCE_EMU_AUDIO_RATE_HINT(mult) do { \
    __asm__ __volatile__( \
        "rjmp 1f\n\t.word 0x4355, 0x4848, %0, %1\n1:" \
        : : "n" ((uint16_t)(EMU_HINT_AUDIO_RATE | ((uint16_t)(mult) << 8))), \
            "n" ((uint16_t)((EMU_HINT_AUDIO_RATE | ((uint16_t)(mult) << 8)) ^ 0xFFFFU)) \
        : "memory"); \
} while (0)
#else
#define PCE_EMU_AUDIO_RATE_HINT(mult) ((void)(mult))
#endif
#endif

/* Initialize PCE audio engine using the already-mounted SOKOWRLD.UZE handle.
 * Call once at startup during blank screen (after SokoDataOpen()).
 * Returns 1 if initialized (coproc or AVR), 0 if PCE5 header missing. */
uint8_t PceAudioInit(FATFS *fs, uint32_t dat_music_base);

/* Returns 1 if running at 31.468 kHz on ESP8266 Coprocessor, 0 for 15.734 kHz AVR. */
uint8_t PceAudioIsCoproc(void);

/* Service audio from foreground (call right after WaitVsync(1) and during fades). */
void PceAudioService(void);

/* Sokoban World song API (0=LevelClear, 1=America, 2=Egypt, 3=China, 4=SouthPole, 5=Japan). */
void PceAudioPlayTrack(uint8_t song);
void PceAudioStopSong(void);
void PceAudioTriggerSfx(uint8_t patch_id);
void PceAudioSetMasterVolume(uint8_t vol);

/* Switch into Mode 2 (5-ch 15.734 kHz AVR PCE + HSYNC UART0 RX/TX at 9600 bps)
 * for UzeNet Online Co-op, cleanly releasing Coprocessor mode if active. */
void PceAudioSuspendForNet(void);
void PceAudioResumeAfterNet(void);

#endif /* PCE_AUDIO_H */
