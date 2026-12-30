#ifndef UPETEM_H
#define UPETEM_H

#include "Emulation.h"

#ifdef __cplusplus
extern "C" {
#endif

void PetUzeboxInit(void);
void PetUzeboxFrame(void);
PetEmu* PetUzeboxGetEmu(void);

u8 PetUzeboxSpiRamInit(u8* bank_count_out);

#ifdef PET_USE_PFF
u8 PetUzeboxStorageInit(FATFS* fs, u8 mount_retries, u8* bank_count_out);
u8 PetUzeboxLoadD64FirstPrgPff(const char* path, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out);
u8 PetUzeboxLoadD64PrgByIndexPff(const char* path, u8 index, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out);
u8 PetUzeboxLoadD64PrgByNamePff(const char* path, const char* name, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out);
#endif

#ifdef __cplusplus
}
#endif

#endif
