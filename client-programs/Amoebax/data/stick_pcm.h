#ifndef AX_STICK_PCM_H
#define AX_STICK_PCM_H
#include <uzebox.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
#define AX_STICK_PCM_SOURCE_LENGTH 1263u
#define AX_STICK_PCM_LENGTH 1263u
extern const char ax_stick_pcm[AX_STICK_PCM_LENGTH] PROGMEM;
#endif
