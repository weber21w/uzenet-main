#ifndef DOOM_BOOTFS_H
#define DOOM_BOOTFS_H

#include <stdint.h>
#include <bootlib.h>


uint8_t DoomBootHasV5(void);
uint8_t DoomBootFSInit(sdc_struct_t *sds);
uint8_t DoomBootFSReadSector(sdc_struct_t *sds);
uint8_t DoomBootFSNextSector(sdc_struct_t *sds);
void DoomBootFSSelectRoot(sdc_struct_t *sds);
void DoomBootFSSelectCluster(sdc_struct_t *sds, uint32_t cluster);
uint32_t DoomBootFSGetFileCluster(sdc_struct_t *sds, uint8_t *fdesc);
void DoomBootSDRelease(void);
void DoomBootRequest(sdc_struct_t *sds) __attribute__((noreturn));

#endif
