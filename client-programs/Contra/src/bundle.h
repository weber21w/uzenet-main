/* One CONTRA.UZE holds the launcher (record 0), one program per level, and
 * their asset payloads. Bootloader 5.0.06+ supplies SD/FAT access and flashes
 * the selected record. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
#include <bootlib.h>
#define BUNDLE_RECORD_SECTORS 121u      /* 512-byte header + 60 KiB program */
/* Handoff record at the top of 128 KiB SPI RAM. SPI RAM survives the reflash;
 * SpiRamInit's presence probe does not touch these addresses. */
#define BUNDLE_MAILBOX 0xffc0u
typedef struct {
    uint8_t magic[4];   /* "CTR1" */
    uint8_t target;     /* record this handoff is for: 0 launcher, 1.. levels */
    uint8_t choice;     /* 0 one player, 1 two local, 2 two Uzenet */
    uint8_t result;     /* level to launcher: 0 left, 1 cleared (go on with
                         * level 2), 2 game over, 3 back from level 2 */
    uint8_t reserved[8];/* lives, weapons and score once levels are joined */
    sdc_struct_t card;  /* mounted card, cursor at the start of CONTRA.UZE */
    uint8_t check;      /* XOR of the preceding bytes */
} BundleMailbox;
/* Jungle leaves its whole game record here, for the lives and weapons of the
 * next level (bank 1). Valid only with result 1. */
#define BUNDLE_CARRY 0xfe00u
/* Link-time values: payload position (512-byte sectors) and this record. */
extern const uint8_t bundle_level_sector[],bundle_level_sectors[],bundle_this_record[];
extern uint8_t bundle_start,bundle_choice,bundle_launched;
extern uint8_t bundle_result;       /* not in Jungle */
/* Errors: 1 bootloader missing, 2 SD/FAT, 3 SPI RAM, 4 file, 5 seek, 6 read,
 * 7 record header. Zero is success. */
uint8_t BundleAttach(void);
uint8_t BundleLoadLevel(uint8_t *sector);
uint8_t BundleBoot(uint8_t target,uint8_t choice,uint8_t result,uint8_t *sector);
/* Level programs: go back to the launcher once the local menu is reached. */
void BundleReturn(uint8_t *sector);
