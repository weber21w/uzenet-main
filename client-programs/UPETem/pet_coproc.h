#ifndef PET_COPROC_H
#define PET_COPROC_H

#include "Emulation.h"

#ifdef __cplusplus
extern "C" {
#endif

u8 PetCoprocInit(PetEmu* emu);
u8 PetCoprocResetPet(PetEmu* emu);
u8 PetCoprocIsReady(void);
void PetCoprocMarkKeyrowsDirty(void);
u8 PetCoprocReadByte(u16 addr);
void PetCoprocWriteByte(u16 addr, u8 value);
void PetCoprocWriteBlock(u16 addr, const u8* src, u16 len);
void PetCoprocSyncVram(u8 force_all);
void PetCoprocSetIeeeDisk(PetD64* d64);
void PetCoprocRunVBlank(PetEmu* emu);

#ifdef __cplusplus
}
#endif

#endif
