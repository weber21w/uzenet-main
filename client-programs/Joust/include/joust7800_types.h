#ifndef JOUST7800_TYPES_H
#define JOUST7800_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;

static inline s8 joust_s8(u8 v)
{
	return (s8)v;
}

static inline u8 joust_abs_u8_from_sub(u8 a, u8 b)
{
	u8 v = (u8)(a - b);
	if((v & 0x80u) != 0u){
		v = (u8)((v ^ 0xFFu) + 1u);
	}
	return v;
}

#endif
