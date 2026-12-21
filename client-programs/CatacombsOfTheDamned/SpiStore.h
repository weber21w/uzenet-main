#ifndef SPISTORE_H
#define SPISTORE_H

#include "Defines.h"

void SpiStore_Init(void);
uint8_t SpiStore_GetPageCount(void);
bool SpiStore_IsAvailable(void);
void SpiStore_Read(uint8_t page, uint16_t addr, void *dst, uint16_t len);
void SpiStore_Write(uint8_t page, uint16_t addr, const void *src, uint16_t len);
void SpiStore_SeqWriteStart(uint8_t page, uint16_t addr);
void SpiStore_SeqWrite(const void *src, uint16_t len);
void SpiStore_SeqWriteEnd(void);

#endif
