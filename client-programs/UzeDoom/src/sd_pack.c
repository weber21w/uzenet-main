/*
 * sd_pack.c - Standalone, low-SRAM SDv1/SDv2/SDHC + FAT16/FAT32 loader for UZEDOOM.DAT.
 *
 * Reuses g_shared_scratch[0..511] as its 512-byte sector buffer (0 B extra sector RAM!).
 * Always pauses video SPI scanout (g_video_spi_enable = 0) during SD transactions so
 * SPI RAM (PA4) and SD card (PD6) never collide on the shared AVR SPI bus.
 */
#include "sd_pack.h"
#include "uzedoom_config.h"
#include "spiram.h"
#include "coproc_link.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#endif

extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

#ifdef __AVR__

typedef struct {
    uint8_t  ready;
    uint8_t  sdhc;
    uint8_t  is_fat32;
    uint8_t  spc;          /* sectors per cluster */
    uint32_t fat_lba;
    uint32_t data_lba;
    uint32_t root_lba;     /* FAT16 root dir LBA (or FAT32 root cluster) */
    uint16_t root_sectors; /* FAT16 only */
    /* Opened pack file (UZEDOOM.DAT or UZEDOOM.UZE) */
    uint32_t file_start_clus;
    uint32_t file_size;
    uint32_t pack_base_ofs; /* 0 for UZEDOOM.DAT, or 61952+28 for UZFILES1 in UZEDOOM.UZE */
    uint8_t  map_count;
    uint8_t  music_count;
    uint8_t  loaded_track;
    uint32_t loaded_track_len;
    uint8_t  loaded_track_div;
    /* Cached cluster cursor for O(1) sequential reads */
    uint32_t cur_clus;
    uint16_t cur_clus_idx;
} SdPackState;

static SdPackState g_sd;

static inline void sd_cs_low(void)  { SD_CS_PORT &= ~(1 << SD_CS_BIT); }
static inline void sd_cs_high(void) { SD_CS_PORT |=  (1 << SD_CS_BIT); }

static uint8_t spi_tx(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static void spi_begin_sd_mode(uint8_t slow) {
    g_video_spi_enable = 0u;
    /* Wait for any active scanline ISR SPI read to finish cleanly */
    uint16_t s0 = g_scanline;
    uint8_t waited = 0u;
    while (waited < 3u) {
        uint16_t s1 = g_scanline;
        if (s1 != s0) { s0 = s1; waited++; }
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    SD_CS_PORT     |= (1 << SD_CS_BIT);
    if (slow) {
        /* F_CPU / 128 = 223 kHz for SD card initialization */
        SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR1) | (1 << SPR0);
        SPSR = 0u;
    } else {
        /* F_CPU / 4 = 7.16 MHz for reliable high-speed SD reads */
        SPCR = (1 << SPE) | (1 << MSTR);
        SPSR = 0u;
    }
    (void)SPSR;
    (void)SPDR;
}

static void spi_restore_spiram_mode(void) {
    sd_cs_high();
    spi_tx(0xFFu); /* release SD MISO */
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);
    /* Re-ensure sequential mode on 23LC1024 SPI RAM */
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_tx(SPIRAM_CMD_WRMR);
    spi_tx(SPIRAM_MODE_SEQ);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    g_video_spi_enable = 1u;
}

static uint8_t sd_wait_ready(void) {
    for (uint16_t i = 0; i < 60000u; i++) {
        if (spi_tx(0xFFu) == 0xFFu) return 1u;
    }
    return 0u;
}

static uint8_t sd_send_cmd(uint8_t cmd, uint32_t arg) {
    if (cmd != 0u) {
        sd_cs_high();
        spi_tx(0xFFu);
        sd_cs_low();
        if (!sd_wait_ready()) { sd_cs_high(); return 0xFFu; }
    } else {
        sd_cs_low();
    }
    spi_tx((uint8_t)(0x40u | cmd));
    spi_tx((uint8_t)(arg >> 24));
    spi_tx((uint8_t)(arg >> 16));
    spi_tx((uint8_t)(arg >> 8));
    spi_tx((uint8_t)(arg & 0xFFu));
    uint8_t crc = 0x01u;
    if (cmd == 0u) crc = 0x95u;
    else if (cmd == 8u) crc = 0x87u;
    spi_tx(crc);

    uint8_t r = 0xFFu;
    for (uint8_t n = 0; n < 16u; n++) {
        r = spi_tx(0xFFu);
        if (!(r & 0x80u)) break;
    }
    return r;
}

static uint8_t sd_hw_init(void) {
    g_sd.sdhc = 0u;
    sd_cs_high();
    for (uint8_t i = 0; i < 12u; i++) spi_tx(0xFFu);

    uint8_t r = 0xFFu;
    for (uint8_t tries = 0; tries < 8u; tries++) {
        r = sd_send_cmd(0u, 0UL);
        sd_cs_high();
        spi_tx(0xFFu);
        if (r == 0x01u) break;
    }
    if (r != 0x01u) return 0u;

    /* CMD8: check SDv2 */
    r = sd_send_cmd(8u, 0x000001AAUL);
    uint8_t ocr[4] = {0, 0, 0, 0};
    if (r == 0x01u) {
        for (uint8_t i = 0; i < 4u; i++) ocr[i] = spi_tx(0xFFu);
        sd_cs_high();
        spi_tx(0xFFu);
        if (ocr[2] == 0x01u && ocr[3] == 0xAAu) {
            /* ACMD41 with HCS bit */
            for (uint16_t t = 0; t < 400u; t++) {
                r = sd_send_cmd(55u, 0UL);
                sd_cs_high(); spi_tx(0xFFu);
                r = sd_send_cmd(41u, 0x40000000UL);
                sd_cs_high(); spi_tx(0xFFu);
                if (r == 0x00u) break;
                _delay_ms(2);
            }
            if (r != 0x00u) return 0u;
            /* CMD58: read CCS (SDHC/SDXC block addressing) */
            r = sd_send_cmd(58u, 0UL);
            if (r == 0x00u) {
                for (uint8_t i = 0; i < 4u; i++) ocr[i] = spi_tx(0xFFu);
                if (ocr[0] & 0x40u) g_sd.sdhc = 1u;
            }
            sd_cs_high(); spi_tx(0xFFu);
            if (!g_sd.sdhc) {
                (void)sd_send_cmd(16u, 512UL);
                sd_cs_high(); spi_tx(0xFFu);
            }
            return 1u;
        }
    } else {
        sd_cs_high(); spi_tx(0xFFu);
    }

    /* SDv1 / MMC fallback */
    for (uint16_t t = 0; t < 400u; t++) {
        r = sd_send_cmd(55u, 0UL);
        sd_cs_high(); spi_tx(0xFFu);
        r = sd_send_cmd(41u, 0UL);
        sd_cs_high(); spi_tx(0xFFu);
        if (r == 0x00u) break;
        _delay_ms(2);
    }
    if (r != 0x00u) return 0u;
    /* Set 512-byte block length for SDSC */
    r = sd_send_cmd(16u, 512UL);
    sd_cs_high(); spi_tx(0xFFu);
    return (r == 0x00u) ? 1u : 0u;
}

static uint8_t sd_read_sector(uint32_t lba, uint8_t *dst) {
    uint32_t addr = g_sd.sdhc ? lba : (lba << 9);
    uint8_t r = sd_send_cmd(17u, addr);
    if (r != 0x00u) { sd_cs_high(); spi_tx(0xFFu); return 0u; }

    uint8_t tok = 0xFFu;
    for (uint16_t t = 0; t < 60000u; t++) {
        tok = spi_tx(0xFFu);
        if (tok != 0xFFu) break;
    }
    if (tok != 0xFEu) { sd_cs_high(); spi_tx(0xFFu); return 0u; }

    for (uint16_t i = 0; i < 512u; i++) dst[i] = spi_tx(0xFFu);
    (void)spi_tx(0xFFu); /* CRC16 */
    (void)spi_tx(0xFFu);
    sd_cs_high();
    spi_tx(0xFFu);
    return 1u;
}

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t mem_eq(const uint8_t *a, const char *b, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) {
        if (a[i] != (uint8_t)b[i]) return 0u;
    }
    return 1u;
}

static uint32_t fat_next_cluster(uint32_t clus) {
    uint32_t fat_off = g_sd.is_fat32 ? (clus << 2) : (clus << 1);
    uint32_t sec = g_sd.fat_lba + (fat_off >> 9);
    uint16_t off = (uint16_t)(fat_off & 511u);
    if (!sd_read_sector(sec, g_shared_scratch)) return 0x0FFFFFFFUL;
    if (g_sd.is_fat32) {
        uint32_t v = rd32(&g_shared_scratch[off]) & 0x0FFFFFFFUL;
        return (v >= 0x0FFFFFF8UL) ? 0x0FFFFFFFUL : v;
    } else {
        uint16_t v = rd16(&g_shared_scratch[off]);
        return (v >= 0xFFF8u) ? 0x0FFFFFFFUL : (uint32_t)v;
    }
}

static uint32_t clus_to_lba(uint32_t clus) {
    return g_sd.data_lba + (clus - 2UL) * (uint32_t)g_sd.spc;
}

static uint8_t fat_mount(void) {
    uint8_t *sec = g_shared_scratch;
    if (!sd_read_sector(0UL, sec)) return 0u;
    if (rd16(&sec[510]) != 0xAA55u) return 0u;

    uint32_t vbr_lba = 0UL;
    /* Detect VBR directly at LBA 0 vs MBR partition table */
    uint8_t looks_vbr = (rd16(&sec[11]) == 512u && sec[13] != 0u &&
                         (mem_eq(&sec[54], "FAT", 3u) || mem_eq(&sec[82], "FAT32", 5u)));
    if (!looks_vbr) {
        /* Scan MBR partition entries 0..3 */
        for (uint8_t p = 0; p < 4u; p++) {
            const uint8_t *pe = &sec[446u + p * 16u];
            if (pe[4] != 0u && rd32(&pe[8]) != 0UL) {
                vbr_lba = rd32(&pe[8]);
                break;
            }
        }
        if (vbr_lba == 0UL || !sd_read_sector(vbr_lba, sec)) return 0u;
        if (rd16(&sec[510]) != 0xAA55u) return 0u;
    }

    if (rd16(&sec[11]) != 512u || sec[13] == 0u) return 0u;
    g_sd.spc = sec[13];
    uint16_t rsvd    = rd16(&sec[14]);
    uint8_t  nfats   = sec[16];
    uint16_t root_en = rd16(&sec[17]);
    uint16_t fsz16   = rd16(&sec[22]);
    uint32_t fsz     = fsz16 ? (uint32_t)fsz16 : rd32(&sec[36]);

    g_sd.fat_lba = vbr_lba + (uint32_t)rsvd;
    if (root_en == 0u && fsz16 == 0u) {
        g_sd.is_fat32 = 1u;
        g_sd.root_sectors = 0u;
        g_sd.root_lba = rd32(&sec[44]); /* root cluster */
        g_sd.data_lba = g_sd.fat_lba + (uint32_t)nfats * fsz;
    } else {
        g_sd.is_fat32 = 0u;
        g_sd.root_lba = g_sd.fat_lba + (uint32_t)nfats * fsz;
        g_sd.root_sectors = (uint16_t)(((uint32_t)root_en * 32UL + 511UL) >> 9);
        g_sd.data_lba = g_sd.root_lba + (uint32_t)g_sd.root_sectors;
    }
    return 1u;
}

static uint8_t fat_find_root_file(const char *name11, uint32_t *out_clus, uint32_t *out_size) {
    uint8_t *sec = g_shared_scratch;
    if (!g_sd.is_fat32) {
        for (uint16_t s = 0; s < g_sd.root_sectors; s++) {
            if (!sd_read_sector(g_sd.root_lba + s, sec)) return 0u;
            for (uint16_t o = 0; o < 512u; o += 32u) {
                if (sec[o] == 0x00u) return 0u;
                if (sec[o] == 0xE5u || (sec[o + 11u] & 0x18u)) continue;
                if (mem_eq(&sec[o], name11, 11u)) {
                    *out_clus = (uint32_t)rd16(&sec[o + 26u]);
                    *out_size = rd32(&sec[o + 28u]);
                    return 1u;
                }
            }
        }
        return 0u;
    }

    uint32_t clus = g_sd.root_lba;
    for (uint16_t guard = 0; guard < 128u && clus >= 2UL && clus < 0x0FFFFFF8UL; guard++) {
        uint32_t base = clus_to_lba(clus);
        for (uint8_t s = 0; s < g_sd.spc; s++) {
            if (!sd_read_sector(base + s, sec)) return 0u;
            for (uint16_t o = 0; o < 512u; o += 32u) {
                if (sec[o] == 0x00u) return 0u;
                if (sec[o] == 0xE5u || (sec[o + 11u] & 0x18u)) continue;
                if (mem_eq(&sec[o], name11, 11u)) {
                    *out_clus = ((uint32_t)rd16(&sec[o + 20u]) << 16) | (uint32_t)rd16(&sec[o + 26u]);
                    *out_size = rd32(&sec[o + 28u]);
                    return 1u;
                }
            }
        }
        clus = fat_next_cluster(clus);
    }
    return 0u;
}

/* Read `len` bytes from opened pack file at absolute file offset `fpos` into RAM `dst`
 * (or into SPI RAM at `spiram_dst` when `dst == 0`). Assumes SD SPI mode is active! */
static uint8_t sd_file_stream(uint32_t fpos, uint8_t *dst_ram, uint32_t spiram_dst, uint32_t len) {
    if (fpos + len > g_sd.file_size) return 0u;
    uint32_t clus_bytes = (uint32_t)g_sd.spc << 9;

    while (len > 0UL) {
        uint16_t want_cidx = (uint16_t)(fpos / clus_bytes);
        if (want_cidx < g_sd.cur_clus_idx || g_sd.cur_clus < 2UL) {
            g_sd.cur_clus = g_sd.file_start_clus;
            g_sd.cur_clus_idx = 0u;
        }
        while (g_sd.cur_clus_idx < want_cidx) {
            g_sd.cur_clus = fat_next_cluster(g_sd.cur_clus);
            g_sd.cur_clus_idx++;
            if (g_sd.cur_clus < 2UL || g_sd.cur_clus >= 0x0FFFFFF8UL) return 0u;
        }
        uint32_t in_clus = fpos - (uint32_t)want_cidx * clus_bytes;
        uint32_t lba = clus_to_lba(g_sd.cur_clus) + (in_clus >> 9);
        uint16_t sec_off = (uint16_t)(in_clus & 511u);
        uint16_t chunk = (uint16_t)(512u - sec_off);
        if ((uint32_t)chunk > len) chunk = (uint16_t)len;

        if (!sd_read_sector(lba, g_shared_scratch)) return 0u;

        if (dst_ram) {
            for (uint16_t i = 0; i < chunk; i++) dst_ram[i] = g_shared_scratch[sec_off + i];
            dst_ram += chunk;
        } else {
            /* Write chunk straight into 23LC1024 SPI RAM (SD is already deselected!) */
            SPSR = (1 << SPI2X);
            SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
            spi_tx(SPIRAM_CMD_WRITE);
            spi_tx((uint8_t)((spiram_dst >> 16) & 0x01u));
            spi_tx((uint8_t)((spiram_dst >> 8) & 0xFFu));
            spi_tx((uint8_t)(spiram_dst & 0xFFu));
            for (uint16_t i = 0; i < chunk; i++) spi_tx(g_shared_scratch[sec_off + i]);
            SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
            SPSR = 0u;
            spiram_dst += chunk;
        }
        fpos += chunk;
        len  -= chunk;
    }
    return 1u;
}

uint8_t sd_pack_init(void) {
    g_sd.ready = 0u;
    g_sd.map_count = 0u;
    g_sd.music_count = 0u;
    g_sd.loaded_track = 0xFFu;
    g_sd.loaded_track_len = 0UL;
    g_sd.loaded_track_div = 2u;

    spi_begin_sd_mode(1u);
    if (!sd_hw_init()) {
        spi_restore_spiram_mode();
        return 0u;
    }
    /* Bump to 7.16 MHz after init */
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = 0u;

    if (!fat_mount()) {
        spi_restore_spiram_mode();
        return 0u;
    }

    uint32_t clus = 0UL, fsize = 0UL;
    uint32_t base_ofs = 0UL;
    if (fat_find_root_file("UZEDOOM DAT", &clus, &fsize)) {
        base_ofs = 0UL;
    } else if (fat_find_root_file("UZEDOOM UZE", &clus, &fsize) && fsize > 61980UL) {
        /* Fallback: read bundled UZFILES1 UZEDOOM.DAT trailer inside UZEDOOM.UZE! */
        g_sd.file_start_clus = clus;
        g_sd.file_size = fsize;
        g_sd.cur_clus = clus;
        g_sd.cur_clus_idx = 0u;
        uint8_t uzf[28];
        if (!sd_file_stream(61952UL, uzf, 0UL, 28u) ||
            !mem_eq(uzf, "UZFILES1", 8u) ||
            !mem_eq(&uzf[12], "UZEDOOM.DAT", 11u)) {
            spi_restore_spiram_mode();
            return 0u;
        }
        base_ofs = 61952UL + 28UL;
    } else {
        spi_restore_spiram_mode();
        return 0u;
    }

    g_sd.file_start_clus = clus;
    g_sd.file_size       = fsize;
    g_sd.pack_base_ofs   = base_ofs;
    g_sd.cur_clus        = clus;
    g_sd.cur_clus_idx    = 0u;

    UzPackHeader ph;
    if (!sd_file_stream(base_ofs, (uint8_t *)&ph, 0UL, sizeof(ph)) ||
        !mem_eq((const uint8_t *)ph.magic, "UZDMPAK2", 8u) ||
        ph.map_count == 0u) {
        spi_restore_spiram_mode();
        return 0u;
    }
    /* Cache 6-entry UzAssetDir (48 B) into SPI RAM (SPIRAM_ASSET_DIR_BASE) to save ATmega644 SRAM! */
    uint32_t adir_ofs = base_ofs + sizeof(ph);
    UzAssetEntry adir[UZ_ASSET_COUNT];
    if (!sd_file_stream(adir_ofs, (uint8_t *)adir, 0UL, sizeof(adir)) ||
        !sd_file_stream(adir_ofs, 0, SPIRAM_ASSET_DIR_BASE, sizeof(adir))) {
        spi_restore_spiram_mode();
        return 0u;
    }
    uint8_t cnt = (ph.map_count > UZ_MAX_MAPS) ? UZ_MAX_MAPS : (uint8_t)ph.map_count;
    uint32_t map_dir_ofs = adir_ofs + sizeof(adir);
    /* Cache map directory entries into SPI RAM (SPIRAM_DIR_BASE) */
    if (!sd_file_stream(map_dir_ofs, 0, SPIRAM_DIR_BASE, (uint32_t)cnt * sizeof(UzPackEntry))) {
        spi_restore_spiram_mode();
        return 0u;
    }
    uint8_t mcnt = (uint8_t)(ph.flags & 0xFFu);
    if (mcnt > UZ_MAX_TRACKS) mcnt = UZ_MAX_TRACKS;
    if (mcnt > 0u) {
        uint32_t mdir_ofs = map_dir_ofs + (uint32_t)ph.map_count * sizeof(UzPackEntry);
        if (!sd_file_stream(mdir_ofs, 0, SPIRAM_MUS_DIR_BASE, (uint32_t)mcnt * sizeof(UzMusicEntry))) {
            mcnt = 0u;
        }
    }
    /* Load ALL 15 Freedoom SFX -> SPI RAM (SPIRAM_SFX_BASE) & ALL 8x4 weapons -> SPI RAM (SPIRAM_WEAPONS_BASE) ONCE! */
    if (adir[UZ_ASSET_SFX].size > 0UL && adir[UZ_ASSET_SFX].size <= SPIRAM_SFX_MAX) {
        (void)sd_file_stream(base_ofs + adir[UZ_ASSET_SFX].offset, 0,
                             SPIRAM_SFX_BASE, adir[UZ_ASSET_SFX].size);
    }
    if (adir[UZ_ASSET_WEAPONS].size > 0UL && adir[UZ_ASSET_WEAPONS].size <= SPIRAM_WEAPONS_MAX) {
        (void)sd_file_stream(base_ofs + adir[UZ_ASSET_WEAPONS].offset, 0,
                             SPIRAM_WEAPONS_BASE, adir[UZ_ASSET_WEAPONS].size);
    }
    g_sd.map_count = cnt;
    g_sd.music_count = mcnt;
    g_sd.ready = 1u;
    spi_restore_spiram_mode();
    return cnt;
}

uint8_t sd_pack_map_count(void) {
    return g_sd.ready ? g_sd.map_count : 0u;
}

uint8_t sd_pack_get_entry(uint8_t idx, UzPackEntry *out) {
    if (!g_sd.ready || idx >= g_sd.map_count) return 0u;
    spiram_read_block(SPIRAM_DIR_BASE + (uint32_t)idx * sizeof(UzPackEntry),
                      (uint8_t *)out, sizeof(UzPackEntry));
    return 1u;
}

uint8_t sd_pack_load_map(uint8_t idx, UzMapHeader *out_hdr) {
    UzPackEntry ent;
    if (!sd_pack_get_entry(idx, &ent)) return 0u;
    if (ent.size < sizeof(UzMapHeader) || ent.size > 32768UL) return 0u;

    spi_begin_sd_mode(0u);
    uint8_t ok = sd_file_stream(g_sd.pack_base_ofs + ent.offset, 0, SPIRAM_MAP_BASE, ent.size);
    spi_restore_spiram_mode();
    if (!ok) return 0u;

    spiram_read_block(SPIRAM_MAP_BASE, (uint8_t *)out_hdr, sizeof(UzMapHeader));
    return 1u;
}

uint8_t sd_pack_music_count(void) {
    return g_sd.ready ? g_sd.music_count : 0u;
}

uint8_t sd_pack_load_music(uint8_t track_idx, uint32_t *out_bytes, uint8_t *out_div) {
    if (!g_sd.ready || g_sd.music_count == 0u) return 0u;
    if (track_idx >= g_sd.music_count) track_idx = (uint8_t)(track_idx % g_sd.music_count);
    if (g_sd.loaded_track == track_idx && g_sd.loaded_track_len > 0UL) {
        if (out_bytes) *out_bytes = g_sd.loaded_track_len;
        if (out_div)   *out_div   = g_sd.loaded_track_div;
        return 1u;
    }
    UzMusicEntry me;
    spiram_read_block(SPIRAM_MUS_DIR_BASE + (uint32_t)track_idx * sizeof(UzMusicEntry),
                      (uint8_t *)&me, sizeof(me));
    if (me.size == 0UL || me.size > SPIRAM_MUSIC_MAX) return 0u;

    spi_begin_sd_mode(0u);
    uint8_t ok = sd_file_stream(g_sd.pack_base_ofs + me.offset, 0, SPIRAM_MUSIC_BASE, me.size);
    spi_restore_spiram_mode();
    if (!ok) return 0u;

    g_sd.loaded_track     = track_idx;
    g_sd.loaded_track_len = me.size;
    g_sd.loaded_track_div = (me.div >= 2u && me.div <= 4u) ? me.div : 2u;
    if (out_bytes) *out_bytes = g_sd.loaded_track_len;
    if (out_div)   *out_div   = g_sd.loaded_track_div;
    return 1u;
}

uint8_t sd_pack_upload_asset_to_coproc_capped(uint8_t asset_id, uint8_t slot_id,
                                              uint8_t buf_type, uint16_t max_bytes) {
    if (!g_sd.ready || asset_id >= UZ_ASSET_COUNT) return 0u;
    UzAssetEntry ae;
    spiram_read_block(SPIRAM_ASSET_DIR_BASE + (uint32_t)asset_id * sizeof(UzAssetEntry),
                      (uint8_t *)&ae, sizeof(ae));
    uint32_t total = ae.size;
    if (total == 0UL || total > 32768UL) return 0u;
    if (max_bytes > 0u && total > (uint32_t)max_bytes) total = (uint32_t)max_bytes;
    uint32_t fbase = g_sd.pack_base_ofs + ae.offset;

    /* Stream in 64 B chunks SD -> stack tmp -> UART -> ESP8266 arena (0 B Flash, 0 B SPI RAM!) */
    uint8_t tmp[64];
    uint16_t off = 0u;
    spi_begin_sd_mode(0u);
    while (off < (uint16_t)total) {
        uint16_t chunk = (uint16_t)(total - off);
        if (chunk > sizeof(tmp)) chunk = sizeof(tmp);
        if (!sd_file_stream(fbase + off, tmp, 0UL, chunk)) {
            spi_restore_spiram_mode();
            return 0u;
        }
        uint8_t is_last = (off + chunk >= (uint16_t)total) ? 1u : 0u;
        if (!coproc_link_upload_chunk(slot_id, buf_type, off, (uint16_t)total, tmp, chunk, is_last)) {
            spi_restore_spiram_mode();
            return 0u;
        }
        off += chunk;
    }
    spi_restore_spiram_mode();
    return 1u;
}

uint8_t sd_pack_upload_asset_to_coproc(uint8_t asset_id, uint8_t slot_id, uint8_t buf_type) {
    return sd_pack_upload_asset_to_coproc_capped(asset_id, slot_id, buf_type, 0u);
}

#else
uint8_t sd_pack_init(void) { return 0; }
uint8_t sd_pack_map_count(void) { return 0; }
uint8_t sd_pack_get_entry(uint8_t idx, UzPackEntry *out) { (void)idx; (void)out; return 0; }
uint8_t sd_pack_load_map(uint8_t idx, UzMapHeader *out_hdr) { (void)idx; (void)out_hdr; return 0; }
uint8_t sd_pack_music_count(void) { return 0; }
uint8_t sd_pack_load_music(uint8_t track_idx, uint32_t *out_bytes, uint8_t *out_div) {
    (void)track_idx; (void)out_bytes; (void)out_div; return 0;
}
uint8_t sd_pack_upload_asset_to_coproc(uint8_t a, uint8_t s, uint8_t t) { (void)a; (void)s; (void)t; return 0; }
#endif
