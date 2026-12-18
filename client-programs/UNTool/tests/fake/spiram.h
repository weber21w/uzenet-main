#ifndef SPIRAM_H
#define SPIRAM_H

#include "uzebox.h"

u8 SpiRamInitGetSize(void);
u8 SpiRamInit(void);
u8 SpiRamReadU8(u8 bank,u16 addr);
void SpiRamWriteU8(u8 bank,u16 addr,u8 value);
void SpiRamReadInto(u8 bank,u16 addr,void* dst,u16 len);
void SpiRamWriteFrom(u8 bank,u16 addr,void* src,u16 len);
void SpiRamSeqReadStart(u8 bank,u16 addr);
u8 SpiRamSeqReadU8(void);
void SpiRamSeqReadEnd(void);
void SpiRamSeqWriteStart(u8 bank,u16 addr);
void SpiRamSeqWriteU8(u8 value);
void SpiRamSeqWriteEnd(void);

#endif
