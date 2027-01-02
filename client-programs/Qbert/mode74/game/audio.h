#ifndef QBERT_NES_AUDIO_H
#define QBERT_NES_AUDIO_H
#if defined(__AVR__) || defined(QBERT_AUDIO_HOST)
#include <uzebox.h>
void NesAudioInit(void);
void NesAudioService(u16 field);
void NesAudioFrame(void);
void NesAudioWaitVsync(u8 fields);
void NesSoundRequest(u8 id);
u8 NesTableByte(u16 address);
extern volatile u8 nes_audio_ready,nes_audio_error;
#else
/* Audio is presentation only: independent gameplay/oracle tests need no APU. */
static inline void NesSoundRequest(unsigned char id){(void)id;}
static inline void NesAudioWaitVsync(unsigned char fields){WaitVsync(fields);}
#endif
#endif
