#pragma once
#include "bootlite.h"

enum {
    OREGON_STAGE_OK=0,
    OREGON_STAGE_NOT_FOUND=1,
    OREGON_STAGE_IO=2,
    OREGON_STAGE_FORMAT=3,
    OREGON_STAGE_BOUNDS=4,
    OREGON_STAGE_CHECKSUM=5
};

/* After FS_Init, with SPI rendering disabled, locate and validate an embedded
 * stage in OREGON85.UZE. Stage 0 is the outer program. Other stages are listed
 * in a checksummed directory in the last dependency sector. Success positions
 * sds at the target header for Bootld_Request; failure never requests a flash.
 * buffer must hold 512 bytes. All file traversal uses Bootloader5's FAT API. */
uint8_t OregonStagePrepare(sdc_struct_t *sds, uint8_t *buffer, uint8_t stage);
