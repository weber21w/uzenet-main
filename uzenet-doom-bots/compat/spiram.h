#ifndef DOOM_HOST_SPIRAM_H
#define DOOM_HOST_SPIRAM_H
#include <stdint.h>
uint8_t SpiRamReadU8(uint8_t bank,uint16_t address);
uint16_t SpiRamReadU16(uint8_t bank,uint16_t address);
void SpiRamWriteU8(uint8_t bank,uint16_t address,uint8_t value);
void SpiRamWriteU16(uint8_t bank,uint16_t address,uint16_t value);
void SpiRamReadInto(uint8_t bank,uint16_t address,void *data,uint16_t length);
void SpiRamWriteFrom(uint8_t bank,uint16_t address,void *data,uint16_t length);
void SpiRamSeqReadStart(uint8_t bank,uint16_t address);
uint8_t SpiRamSeqReadU8(void);
void SpiRamSeqReadEnd(void);
#endif
