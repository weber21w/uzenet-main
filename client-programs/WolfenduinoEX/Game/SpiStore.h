#ifndef WOLFENDUINO_SPISTORE_H
#define WOLFENDUINO_SPISTORE_H

#include "Defines.h"

void SpiStore_Init(void);
uint8_t SpiStore_GetPageCount(void);
bool SpiStore_IsAvailable(void);
void SpiStore_Read(uint8_t page, uint16_t addr, void *dst, uint16_t len);
void SpiStore_Write(uint8_t page, uint16_t addr, const void *src, uint16_t len);

#endif
