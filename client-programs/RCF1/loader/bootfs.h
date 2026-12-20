#pragma once
#include <stdint.h>

#define RCP_BOOTFS_DIAG_OK            0u
#define RCP_BOOTFS_DIAG_NO_LOADER     1u
#define RCP_BOOTFS_DIAG_SPIRAM        2u
#define RCP_BOOTFS_DIAG_FILE          3u
#define RCP_BOOTFS_DIAG_READ          4u
#define RCP_BOOTFS_DIAG_VERIFY        5u
#define RCP_BOOTFS_DIAG_SOURCE        6u
#define RCP_BOOTFS_DIAG_SPICOPY       7u
#define RCP_BOOTFS_DIAG_FS_BASE       0x20u
#define RCP_BOOTFS_DIAG_FS_ERR(e)     ((uint8_t)(RCP_BOOTFS_DIAG_FS_BASE + (e)))

#define RCP_LOAD_ERROR 0u
#define RCP_LOAD_BUSY  1u
#define RCP_LOAD_DONE  2u

uint8_t BootFsInit(void);
uint8_t BootFsSpiRamBanks(void);
uint8_t BootFsLoaderSignatureOk(void);
uint8_t BootFsDiag(void);
uint8_t BootFsLoadBegin(void);
uint8_t BootFsLoadStep(void);
uint16_t BootFsLoadDone(void);
uint16_t BootFsLoadTotal(void);
uint8_t BootFsBootGame(void);
