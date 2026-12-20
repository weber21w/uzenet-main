#pragma once
#include <stdint.h>
#include "uos_vfs_format.h"

/* First-stage parser API. Runtime SD mounting is intentionally separated from
 * the format: UNOS owns the SD/SPI scheduler and will supply sectors to this
 * parser in the next storage pass. */
uint8_t UosVfsValidateSuper(const uint8_t sector[UOS_VFS_SECTOR_BYTES]);
uint16_t UosVfsRootEntryOffset(uint8_t entry);
