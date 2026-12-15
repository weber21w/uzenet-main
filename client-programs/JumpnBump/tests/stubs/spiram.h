#ifndef SPIRAM_H
#define SPIRAM_H
#include <stdint.h>
void SpiRamWriteU8(uint8_t bank,uint16_t addr,uint8_t value);
uint8_t SpiRamReadU8(uint8_t bank,uint16_t addr);
void SpiRamSeqWriteStart(uint8_t bank,uint16_t addr);
void SpiRamSeqWriteU8(uint8_t value);
void SpiRamSeqWriteEnd(void);
void SpiRamSeqReadStart(uint8_t bank,uint16_t addr);
uint8_t SpiRamSeqReadU8(void);
void SpiRamSeqReadEnd(void);
#endif
