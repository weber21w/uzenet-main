/* What FrogFeast's game step needs around it, for all three builds. */
#ifndef FROG_ENV_H
#define FROG_ENV_H
#ifdef __VMCC__
typedef unsigned char uint8_t;
typedef signed char int8_t;
typedef unsigned short uint16_t;
typedef short int16_t;
typedef unsigned int uint32_t;
typedef unsigned char bool;
#define true 1
#define false 0
#include "vmcc.h"
#else
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#endif
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#ifndef BTN_SR /* SNES pad bits, as in the Uzebox kernel's defines.h */
#define BTN_SR 2048
#define BTN_SL 1024
#define BTN_X 512
#define BTN_A 256
#define BTN_RIGHT 128
#define BTN_LEFT 64
#define BTN_DOWN 32
#define BTN_UP 16
#define BTN_START 8
#define BTN_SELECT 4
#define BTN_Y 2
#define BTN_B 1
#endif
#ifndef SCREEN_TILES_H
#define SCREEN_TILES_H 30
#endif
#ifndef TILE_WIDTH
#define TILE_WIDTH 8
#endif
#define FF_INLINE
/* Sound is presentation: the real game silences it during a replay too. */
#define FFTriggerFx(patch) ((void)0)
#define FFTriggerPCM(patch, freq, vol) ((void)0)
#define CosmeticRandom() 0
#include "frog_step.inc"
#endif
