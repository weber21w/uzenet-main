#pragma once
#include <stdint.h>
#define UOS_RAM_MIN_BYTES  0x020000UL
#define UOS_RAM_MAX_BYTES  0x400000UL
/* First 64 KiB remains reserved for framebuffer, legacy VM images and scratch.
 * The remote build places history/cache after that reservation. */
typedef struct {
    uint32_t bytes,next,history;
    uint16_t history_lines;
    uint8_t banks;
} UosMemory;
extern UosMemory uos_memory;
uint8_t UosMemoryInit(uint8_t banks);
uint32_t UosMemoryAlloc(uint32_t bytes);
uint8_t UosMemoryRead(uint32_t addr,void *dst,uint16_t bytes);
uint8_t UosMemoryWrite(uint32_t addr,const void *src,uint16_t bytes);

