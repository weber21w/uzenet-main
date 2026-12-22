#ifndef JOUST_AUDIO_H
#define JOUST_AUDIO_H
#include <stdint.h>
#if defined(JOUST_SAMPLE_AUDIO) && JOUST_SAMPLE_AUDIO
/* ISR owns predictor/accumulator; main publishes an armed descriptor last. */
typedef struct { uint8_t position[3],left[2],mode,predictor,accumulator; } JoustAudioVoice;
extern volatile JoustAudioVoice joust_audio_voices[2];
/* Backend: 0 initializing/off, 1 SPI ADPCM, 2 synthesized fallback.
 * Synth reuses each voice: phase, increment, LFSR, cached ID/cursor, unused,
 * amplitude, noise flag. Foreground never writes ISR-owned phase/LFSR. */
extern volatile uint8_t joust_audio_enabled;
/* Startup only: aliases sprite rotation once the boot notice has completed. */
extern uint8_t joust_audio_status;
void JoustAudio_Init(void);
void JoustAudio_Service(void);
void JoustAudio_Play(uint8_t channel,uint8_t sound);
void JoustAudio_Stop(uint8_t channel);
void JoustAudio_EndSkid(uint8_t channel);
#else
#define JoustAudio_Init() ((void)0)
#define JoustAudio_Service() ((void)0)
#define JoustAudio_Play(channel,sound) ((void)0)
#define JoustAudio_Stop(channel) ((void)0)
#define JoustAudio_EndSkid(channel) ((void)0)
#endif
#endif
