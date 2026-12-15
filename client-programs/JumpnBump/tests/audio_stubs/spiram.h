#pragma once
#include <stdint.h>
uint8_t SpiRamInitGetSize(void);
uint8_t SpiRamReadU8(uint8_t,uint16_t);
void SpiRamWriteFrom(uint8_t,uint16_t,void *,uint16_t);
void SpiRamSeqReadStart(uint8_t,uint16_t);
uint8_t SpiRamSeqReadU8(void);
void SpiRamSeqReadEnd(void);
void SpiRamSeqWriteStart(uint8_t,uint16_t);
void SpiRamSeqWriteU8(uint8_t);
void SpiRamSeqWriteEnd(void);

void SpiRamReadInto(uint8_t bank,uint16_t addr,void *dst,uint16_t len);
