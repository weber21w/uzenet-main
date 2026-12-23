/*
 * coproc/uzebox.h - Lightweight type & audio shim so uze_billiards.c and
 *                   pool_math_tables.c compile cleanly without the legacy
 *                   Uzebox video/sound kernel.
 */
#ifndef COPROC_UZEBOX_SHIM_H
#define COPROC_UZEBOX_SHIM_H

#include <stdint.h>
#include "pool_pad.h"

typedef uint8_t  u8;
typedef int8_t   s8;
typedef uint16_t u16;
typedef int16_t  s16;
typedef uint32_t u32;
typedef int32_t  s32;

#ifndef PROGMEM
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#endif

#endif /* COPROC_UZEBOX_SHIM_H */
