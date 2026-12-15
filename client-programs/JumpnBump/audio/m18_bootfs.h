#pragma once
#include <stdint.h>

typedef struct {
    uint32_t fat_start;
    uint32_t data_start;
    uint32_t root_start;
    uint32_t root_cluster;
    uint32_t current_cluster;
    uint32_t current_lba;
    uint16_t root_sectors;
    uint8_t sectors_per_cluster;
    uint8_t sector_in_cluster;
    uint8_t fat_type;
} M18FsState;

/* Pass210: tiny read-only FAT16/FAT32 layer built on the Uzebox kernel's
 * tested petitfatfs/diskio.c SD transport.  No pff.c is linked. */
uint8_t M18BootFsMount(M18FsState *fs);
uint8_t M18BootFsOpenSelf(M18FsState *fs);
uint8_t M18BootFsSkipSectors(M18FsState *fs,uint16_t sectors);
uint8_t M18FSReadSector(M18FsState *fs);
uint8_t M18FSNextSector(M18FsState *fs);
void M18BootFsSharedSpiIdle(void);
void M18BootFsSpiRamEarlySetup(void);
