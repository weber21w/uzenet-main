/* Byte reads and reserved-sector saves using resident Bootloader 5.0.6+.
 * The normal build's single FATFS lives at s240_workspace; mount that address.
 * State and sector storage borrow the inactive video workspace. */
#pragma once
#include "asset-catalog.h"
#ifndef GAUNTLET_BL5
#define GAUNTLET_BL5 1
#endif
#if GAUNTLET_BL5
#include <stdint.h>
#include <bootlib.h>
typedef uint16_t UINT;
typedef uint32_t DWORD;
typedef uint8_t FRESULT;
enum {FR_OK,FR_DISK_ERR,FR_NOT_READY,FR_NO_FILE,FR_NOT_OPENED,FR_NOT_ENABLED,FR_NO_FILESYSTEM};
typedef struct {
    sdc_struct_t sd;
    uint32_t fsize;
    /* The single-file catalog is limited to 65535 sectors (32 MiB).
     * Reserved high words retain the shared 41-byte loader workspace ABI. */
    uint16_t base,reserved_base;
    uint32_t fptr;
    uint16_t sector,reserved_sector;
    uint8_t valid,opened;
} FATFS;
uint8_t BootFsAvailable(void);
FRESULT pf_mount(FATFS *fs);
FRESULT pf_open(const char *path);
FRESULT BootFsOpen(uint8_t index);
FRESULT pf_read(void *buffer,UINT count,UINT *read);
FRESULT pf_lseek(DWORD offset);
/* Whole-sector save I/O. Seek first, then fill the shared buffer before write. */
FRESULT BootFsReadSector(void);
FRESULT BootFsWriteSector(void);
#else
/* Oversize emulator-only TAS builds retain their original reference reader. */
#include <petitfatfs/pff.h>
#endif

#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
#define OpenAsset(index,buffer,name) BootFsOpen(index)
#else
#define OpenAsset(index,buffer,name) (strcpy_P((char *)(buffer),PSTR(name)),pf_open((char *)(buffer)))
#endif
