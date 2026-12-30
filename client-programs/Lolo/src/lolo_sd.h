#pragma once
#include <string.h>
#include <uzebox.h>
#include <bootlib.h>
#include <spiram.h>
#include "lolo_types.h"

/* =========================================================================
 * Mandatory 128 KB SPI RAM Asset Engine (Zero Runtime SD I/O!)
 *
 * At boot, Boot_InitStorage():
 *   1. Clocks SD card into idle (FS_Init) so SD MISO never interferes on SPI
 *   2. Probes 128 KB SPI RAM (SpiRamInit); returns BOOT_ERR_NO_SPIRAM -> HALTS
 *      cleanly on "ERR: NO SPI RAM" if absent (zero SD fallback code!)
 *   3. Streams the ENTIRE ADV_LOLO.DAT v4 pack (<=256 sectors = <=128 KB:
 *      Header + all 429 rooms + Banners + BRR4 + all 8 BGM + SFX + UI scripts)
 *      linearly into SPI RAM 0x00000..0x1FFFF once at boot!
 *   4. Discards stack-local sdc_struct_t (0 B .bss!) and NEVER touches SD again!
 *
 * Runtime reads stream straight from 14.3 MHz SPI RAM:
 *   - 32 B BGM/SFX refill : ~0.35 scanlines (0 AUDIO_SD_BUF / RAM-tile overlap!)
 *   - 144 B room load     : ~1.5  scanlines (instant Level Select browsing!)
 *   - UI script draw      : ~0.1  scanlines (zero SRAM buffer!)
 * ========================================================================= */

// Boot-only / transition scratch buffer reusing Mode 74 RAM tile pool (0x0800..0x09FF).
// Runtime BGM/SFX/UI reads stream directly from SPI RAM and NEVER touch M74_RAMTILES_OFF!
#define SD_BUF       ((uint8_t *)M74_RAMTILES_OFF)
#define AUDIO_SD_BUF ((uint8_t *)(M74_RAMTILES_OFF + 0x0400u))

// packrom pads the .uze file to HEADER_SIZE (512) + MAX_PROG_SIZE (61440) = 61952 bytes = 121 sectors
// before appending the dependency= data pack directly onto the end of ADV_LOLO.UZE.
#define UZE_DEP_START_SECTOR 121u
#define BOOT_ERR_NO_SPIRAM   0xFFu
#define ROOM_REC_SIZE        144u

static inline uint16_t RdU16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t RdU32(const uint8_t *p) {
    return (uint32_t)RdU16(p) | ((uint32_t)RdU16(p + 2u) << 16);
}

static void __attribute__((noinline)) SpiRam_SeqStart(uint32_t addr) {
    SpiRamSeqReadStart((uint8_t)(addr >> 16), (uint16_t)addr);
}

static void __attribute__((noinline)) SpiRam_ReadBytes(uint32_t addr, void *dst, uint16_t len) {
    if (len == 0u) return;
    SpiRam_SeqStart(addr);
    SpiRamSeqReadInto(dst, len);
    SpiRamSeqReadEnd();
}

static void __attribute__((noinline)) SpiRam_ReadToRing(
    uint32_t addr, uint8_t len, uint8_t *ring, uint8_t wr, uint8_t mask)
{
    if (len == 0u) return;
    SpiRam_SeqStart(addr);
    while (len--) {
        ring[wr] = SpiRamSeqReadU8();
        wr = (uint8_t)((wr + 1u) & mask);
    }
    SpiRamSeqReadEnd();
}

static uint16_t __attribute__((noinline)) SpiRam_ReadU16At(uint32_t addr) {
    return SpiRamReadU16((uint8_t)(addr >> 16), (uint16_t)addr);
}

static bool SD_CheckMagicV4(const uint8_t *buf) {
    return (buf[0] == 'A' && buf[1] == 'D' && buf[2] == 'V' && buf[3] == 'O' &&
            RdU16(&buf[4]) == 4u);
}

static uint32_t __attribute__((noinline)) SD_FindPackFile(sdc_struct_t *sds, uint16_t ext0, uint16_t ext1) {
    return FS_Find(sds,
        ((uint16_t)'A' << 8) | 'D',
        ((uint16_t)'V' << 8) | '_',
        ((uint16_t)'L' << 8) | 'O',
        ((uint16_t)'L' << 8) | 'O',
        ext0, ext1);
}

/* Boot-only loader: probes mandatory 128 KB SPI RAM, then streams entire ADV_LOLO.DAT into SPI RAM! */
static uint8_t __attribute__((noinline)) SD_InitPack(void) {
    sdc_struct_t sds;
    sds.bufp = SD_BUF;

    /* 1. Initialize/clock SD card first so its MISO line releases SPI bus cleanly before SPI RAM probe */
    uint8_t sd_err = FS_Init(&sds);

    /* 2. Mandatory 128 KB SPI RAM probe — halt cleanly on "ERR: NO SPI RAM" if absent! */
    if (!SpiRamInit()) return BOOT_ERR_NO_SPIRAM;
    if (sd_err != 0u)  return sd_err;

    bool found = false;

    /* 3. Primary path: single-file "ADV_LOLO.UZE" (seek forward 121 sectors to appended pack) */
    uint32_t dat_cluster = SD_FindPackFile(&sds, ((uint16_t)'U' << 8) | 'Z', ((uint16_t)'E' << 8) | ' ');
    if (dat_cluster != 0u) {
        FS_Select_Cluster(&sds, dat_cluster);
        bool ok = true;
        for (uint16_t s = 0; s < UZE_DEP_START_SECTOR; s++) {
            if (FS_Next_Sector(&sds) != 0u) {
                ok = false;
                break;
            }
        }
        if (ok && FS_Read_Sector(&sds) == 0u && SD_CheckMagicV4(SD_BUF)) {
            found = true;
        }
    }

    /* 4. Fallback path: standalone "ADV_LOLO.DAT" (raw .hex dev runs) */
    if (!found) {
        dat_cluster = SD_FindPackFile(&sds, ((uint16_t)'D' << 8) | 'A', ((uint16_t)'T' << 8) | ' ');
        if (dat_cluster == 0u) return 10u;
        FS_Select_Cluster(&sds, dat_cluster);
        if (FS_Read_Sector(&sds) != 0u) return 11u;
        if (!SD_CheckMagicV4(SD_BUF)) return 12u;
    }

    g_total_rooms   = RdU16(&SD_BUF[6]);
    g_title_sector  = RdU16(&SD_BUF[8]);
    g_ending_sector = RdU16(&SD_BUF[10]);
    for (uint8_t i = 0; i < 4u; i++) {
        uint8_t off = (uint8_t)(12u + i * 4u);
        camp_info[i].start_room = RdU16(&SD_BUF[off + 0]);
        camp_info[i].count      = RdU16(&SD_BUF[off + 2]);
    }
    camp_info[4].start_room = RdU16(&SD_BUF[292]);
    camp_info[4].count      = RdU16(&SD_BUF[294]);
    g_brr_sector    = RdU16(&SD_BUF[28]);
    g_brr_bytes     = RdU16(&SD_BUF[30]);
    g_sfx_base_addr = RdU32(&SD_BUF[296]);
    g_num_songs     = (uint8_t)RdU16(&SD_BUF[64]);
    g_dat_sectors   = RdU16(&SD_BUF[66]);
    if (g_dat_sectors == 0u || g_dat_sectors > 256u) return 13u;

    /* 5. Stream EVERY sector of ADV_LOLO.DAT linearly into 128 KB SPI RAM (0x00000..0x1FFFF).
     *    FS_Next_Sector/FS_Read_Sector manage SPI_Set_SD() on entry and SPI_Set_Max() on return.
     *    After this loop finishes, the SD card is NEVER touched again! */
    for (uint16_t s = 0; s < g_dat_sectors; s++) {
        if (s > 0u) {
            if (FS_Next_Sector(&sds) != 0u || FS_Read_Sector(&sds) != 0u) return 14u;
        }
        uint32_t dst = (uint32_t)s << 9;
        SpiRamSeqWriteStart((uint8_t)(dst >> 16), (uint16_t)dst);
        SpiRamSeqWriteFrom(SD_BUF, 512u);
        SpiRamSeqWriteEnd();
    }
    return 0u;
}

/* Load 32 4bpp RAM tiles (1024 B = 24 banner + 4 Snakey + 4 Gol) directly from SPI RAM into M74_RAMTILES_OFF */
static void SD_LoadBannerTiles(uint16_t start_sector) {
    SpiRam_ReadBytes((uint32_t)start_sector << 9, (void *)M74_RAMTILES_OFF, 1024u);
}

static void SD_ReadSfxPackBytes(uint16_t rel_off, uint8_t len, uint8_t *dst) {
    SpiRam_ReadBytes(g_sfx_base_addr + (uint32_t)rel_off, dst, len);
}

/* Read flat 32-bit SPI RAM song metadata directly from SPI RAM header (0 B scratch!) */
typedef struct {
    uint32_t start_addr;
    uint32_t loop_addr;
    uint8_t  flags;
} SongMeta;

static bool SD_LoadSongMeta(uint8_t idx, SongMeta *out) {
    if (idx >= g_num_songs) return false;
    uint8_t raw[9];
    SpiRam_ReadBytes(68u + (uint16_t)idx * 12u, raw, 9u);
    out->start_addr = RdU32(&raw[0]);
    out->loop_addr  = RdU32(&raw[4]);
    out->flags      = raw[8];
    return true;
}

// ---------------------------------------------------------------------------
// Alter Ego Shared EEPROM Block (AE_EEPROM_ID = 0x45, spare bytes data[16..24])
// Preserves Alter Ego's 16 episode progress bytes in data[0..15] untouched!
// Reads both v1 ('L','1': 4 campaigns) and v2 ('L','2': 5 campaigns incl. Co-op 2P).
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) Save_Load(void) {
    struct EepromBlockStruct blk;
    memset(&save_data, 0, sizeof(save_data));
    if (EepromReadBlock(AE_EEPROM_ID, &blk) != 0) return;
    uint8_t *d = &blk.data[LOLO_EEP_OFF];
    if (d[0] != LOLO_EEP_MAGIC0 || (d[1] != LOLO_EEP_MAGIC1 && d[1] != LOLO_EEP_MAGIC1_V1)) return;
    bool is_v2 = (d[1] == LOLO_EEP_MAGIC1);
    for (uint8_t i = 0; i < NUM_CAMPAIGNS; i++) {
        uint8_t v = (i < 4u) ? d[2u + i] : (is_v2 ? d[8] : 0u);
        uint8_t cnt = (uint8_t)camp_info[i].count;
        save_data.max_room[i] = (v > cnt) ? cnt : v;
    }
    uint8_t fl = d[6];
    if (is_v2) {
        save_data.last_campaign = (uint8_t)(fl & 0x07u);
        save_data.bgm_mode      = (uint8_t)((fl >> 3) & 0x07u);
        save_data.prefer_2a03   = (uint8_t)((fl >> 6) & 0x01u);
    } else {
        save_data.last_campaign = (uint8_t)(fl & 0x03u);
        save_data.bgm_mode      = (uint8_t)((fl >> 2) & 0x07u);
        save_data.prefer_2a03   = (uint8_t)((fl >> 5) & 0x01u);
    }
    if (save_data.last_campaign >= NUM_CAMPAIGNS) save_data.last_campaign = 0;
    if (save_data.bgm_mode > 6u) save_data.bgm_mode = 0;
    save_data.last_room_rel = d[7];
    uint8_t cnt = (uint8_t)camp_info[save_data.last_campaign].count;
    if (cnt > 0 && save_data.last_room_rel >= cnt) save_data.last_room_rel = (uint8_t)(cnt - 1u);
}

static void __attribute__((noinline)) Save_Store(void) {
    struct EepromBlockStruct blk;
    if (EepromReadBlock(AE_EEPROM_ID, &blk) != 0) {
        memset(&blk, 0, sizeof(blk));
        blk.id = AE_EEPROM_ID;
    }
    uint8_t *d = &blk.data[LOLO_EEP_OFF];
    d[0] = LOLO_EEP_MAGIC0;
    d[1] = LOLO_EEP_MAGIC1;
    for (uint8_t i = 0; i < 4u; i++) d[2u + i] = save_data.max_room[i];
    d[6] = (uint8_t)((save_data.last_campaign & 0x07u)
         | ((save_data.bgm_mode & 0x07u) << 3)
         | ((save_data.prefer_2a03 & 0x01u) << 6));
    d[7] = save_data.last_room_rel;
    d[8] = save_data.max_room[4];
    EepromWriteBlock(&blk);
}
