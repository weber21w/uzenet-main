#ifndef MEGALEMMINGS_BOOTSTREAM_H
#define MEGALEMMINGS_BOOTSTREAM_H

#include <stdint.h>

/* Minimal Bootloader5 (brown interface) state layout.  Offsets deliberately
 * match kernel/bootlib.h / Bootloader5 >= 5.0.06.  The 512-byte bufp is used
 * only during the one-time FAT init/root lookup; steady-state reads are
 * partial-sector CMD17 transfers into the caller's tiny buffer. */
typedef struct __attribute__((packed)) {
    uint8_t  flags;
    uint8_t *bufp;
    uint8_t  csize;
    uint16_t fatp;
    uint32_t datap;
    uint32_t rootp;
    uint32_t fclus;
    uint32_t cclus;
    uint8_t  csec;
} MlBootFs;

#define ML_BOOT_FLAG_INIT   0x01u
#define ML_BOOT_FLAG_SDHC   0x02u
#define ML_BOOT_FLAG_FAT32  0x04u
#define ML_BOOT_ERR_REQUIRED 0x80u

uint8_t MlBoot_Init(MlBootFs *fs);
uint32_t MlBoot_FindMega(MlBootFs *fs);
/* Boolean result: 1 = success, 0 = read/command failure. */
uint8_t MlBoot_ReadPart(const MlBootFs *fs, uint32_t sector, uint16_t offset,
                        void *dst, uint16_t bytes);

#endif
