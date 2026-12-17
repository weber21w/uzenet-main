/*
 * bootlite.h - minimal Bootloader5-only filesystem interface for Oregon Trail
 *
 * This intentionally does not provide bootlib's legacy SD/FAT fallback.
 * A compatible Uzebox Bootloader5 (5.0.06 or later) is required.
 */
#ifndef OREGON_BOOTLITE_H
#define OREGON_BOOTLITE_H

#include <stdint.h>

#define SDC_FLAGS_INIT    0x01U
#define SDC_FLAGS_SDHC    0x02U
#define SDC_FLAGS_FAT32   0x04U
#define SDC_FLAGS_CRCOFF  0x10U

/* Outside stock FS_Init()'s 1..7 error range. */
#define BOOTLITE_ERR_BOOTLOADER_REQUIRED 0x80U

typedef struct {
    uint8_t  flags;
    uint8_t *bufp;
    uint8_t  csize;
    uint16_t fatp;
    uint32_t datap;
    uint32_t rootp;
    uint32_t fclus;
    uint32_t cclus;
    uint8_t  csec;
} sdc_struct_t;

uint8_t  FS_Init(sdc_struct_t *sds);
uint8_t  FS_Read_Sector(sdc_struct_t *sds);
uint8_t  FS_Next_Sector(sdc_struct_t *sds);
void     FS_Select_Cluster(sdc_struct_t *sds, uint32_t cluster);
uint32_t FS_Find(sdc_struct_t *sds,
                 uint16_t ch01, uint16_t ch23, uint16_t ch45, uint16_t ch67,
                 uint16_t ex01, uint16_t ex2x);

/* Program the image at the current sector through Bootloader5. Success never
 * returns; an unavailable loader returns BOOTLITE_ERR_BOOTLOADER_REQUIRED.
 * Disable the SPI renderer and prepare/validate the image before calling. */
uint8_t Bootld_Request(sdc_struct_t *sds);

#endif
