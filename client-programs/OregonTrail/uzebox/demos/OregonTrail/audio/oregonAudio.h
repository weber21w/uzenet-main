#pragma once
#include <stdint.h>

/*
 * Oregon Trail custom sound core
 * ------------------------------
 * No stock Uzebox MIDI/patch engine is linked.  The original MECC MS*.BIN
 * tunes are one-bit monophonic Apple-II speaker sequences, so the active audio
 * path is one small 16-bit square-wave phase accumulator.  Its work replaces
 * reserved delay clocks and keeps update_sound() at the exact 144-cycle HSYNC
 * ABI required by the custom 280x192 video mode.
 */

void InitSoundPort(void);
void EnableSoundEngine(void);
void DisableSoundEngine(void);

/* Monophonic square-wave oscillator used by the original MECC MS*.BIN music
 * player. step is a 16-bit phase increment at the HSync audio sample rate. */
void OregonAudioSetToneStep(uint16_t step);
void OregonAudioStopTone(void);

#if OREGON_AUDIO_SEQUENCER
/* SRAM queue, terminated by {0,0}. Keep it alive until Busy returns zero.
 * Nonzero steps must have a nonzero high byte. Durations count audio samples. */
typedef struct { uint16_t step, samples; } OregonAudioEvent;
void OregonAudioStartSequence(const OregonAudioEvent *events);
uint8_t OregonAudioSequenceBusy(void);
#endif
