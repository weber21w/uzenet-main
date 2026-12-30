/*
 * ft_sd_pack.c - Standalone SDv1/SDv2/SDHC + FAT16/FAT32 + UZFILES1 pack loader
 *                for FreeTennis Coprocessor Edition (FREETEN.DAT / FreeTennis.uze).
 *
 * Streams the 7,952-byte 16-color sprite sheet into SPIRAM_SPRITE_BASE on init
 * and streams IMA ADPCM soundtracks on demand into SPIRAM_MUSIC_BASE.
 * Reuses g_shared_scratch[0..511] as its 512-byte sector buffer (0 B extra SRAM).
 */
#include "ft_sd_pack.h"
#include "ft_config.h"
#include "spiram.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#endif

extern uint8_t           g_shared_scratch[768];
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

#define FT_MAX_TRACKS 4u

typedef struct __attribute__((packed)) {
    uint32_t offset;
    uint32_t size;
    uint8_t  div;
    uint8_t  pad[3];
} FtMusicEntry;

typedef struct __attribute__((packed)) {
    char     magic[8];     /* "FTCPPAK1" */
    uint16_t version;
    uint16_t music_count;
    uint32_t sprite_ofs;
    uint32_t sprite_size;
    uint32_t sprite_crc32;
    uint32_t reserved;
} FtPackHeader;

#ifdef __AVR__
typedef struct {
    uint8_t      ready;
    uint8_t      sdhc;
    uint8_t      is_fat32;
    uint8_t      spc;
    uint32_t     fat_lba;
    uint32_t     data_lba;
    uint32_t     root_lba;
    uint16_t     root_sectors;
    uint32_t     file_start_clus;
    uint32_t     file_size;
    uint32_t     pack_base_ofs;
    uint16_t     sprite_bytes;
    uint8_t      music_count;
    uint8_t      loaded_track;
    uint32_t     loaded_track_len;
    uint8_t      loaded_track_div;
    FtMusicEntry tracks[FT_MAX_TRACKS];
    uint32_t     cur_clus;
    uint16_t     cur_clus_idx;
} FtSdState;

static FtSdState g_sd;

static inline void sd_cs_low(void)  { SD_CS_PORT &= (uint8_t)~(1 << SD_CS_BIT); }
static inline void sd_cs_high(void) { SD_CS_PORT |=  (1 << SD_CS_BIT); }

static uint8_t spi_tx(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static void spi_begin_sd_mode(uint8_t slow) {
    spiram_wait_main_safe();
    g_video_spi_enable = 0u;
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    SD_CS_PORT     |= (1 << SD_CS_BIT);
    if (slow) {
        SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR1) | (1 << SPR0);
        SPSR = 0u;
    } else {
        SPCR = (1 << SPE) | (1 << MSTR);
        SPSR = 0u;
    }
    (void)SPSR; (void)SPDR;
}

static void spi_restore_spiram_mode(void) {
    sd_cs_high();
    spi_tx(0xFFu);
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);
    SPIRAM_CS_PORT &= (uint8_t)~(1 << SPIRAM_CS_BIT);
    spi_tx(SPIRAM_CMD_WRMR);
    spi_tx(SPIRAM_MODE_SEQ);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    g_video_spi_enable = 1u;
}

static uint8_t sd_wait_ready(void) {
    for (uint16_t i = 0u; i < 60000u; i++) {
        if (spi_tx(0xFFu) == 0xFFu) return 1u;
    }
    return 0u;
}

static uint8_t sd_send_cmd(uint8_t cmd, uint32_t arg) {
    if (cmd != 0u) {
        sd_cs_high(); spi_tx(0xFFu); sd_cs_low();
        if (!sd_wait_ready()) { sd_cs_high(); return 0xFFu; }
    } else {
        sd_cs_low();
    }
    spi_tx((uint8_t)(0x40u | cmd));
    spi_tx((uint8_t)(arg >> 24));
    spi_tx((uint8_t)(arg >> 16));
    spi_tx((uint8_t)(arg >> 8));
    spi_tx((uint8_t)(arg & 0xFFu));
    uint8_t crc = (cmd == 0u) ? 0x95u : (cmd == 8u ? 0x87u : 0x01u);
    spi_tx(crc);
    uint8_t r = 0xFFu;
    for (uint8_t n = 0u; n < 16u; n++) {
        r = spi_tx(0xFFu);
        if (!(r & 0x80u)) break;
    }
    return r;
}

static uint8_t sd_hw_init(void) {
    g_sd.sdhc = 0u;
    sd_cs_high();
    for (uint8_t i = 0u; i < 12u; i++) spi_tx(0xFFu);
    uint8_t r = 0xFFu;
    for (uint8_t tries = 0u; tries < 8u; tries++) {
        r = sd_send_cmd(0u, 0UL);
        sd_cs_high(); spi_tx(0xFFu);
        if (r == 0x01u) break;
    }
    if (r != 0x01u) return 0u;

    r = sd_send_cmd(8u, 0x000001AAUL);
    uint8_t ocr[4] = {0, 0, 0, 0};
    if (r == 0x01u) {
        for (uint8_t i = 0u; i < 4u; i++) ocr[i] = spi_tx(0xFFu);
        sd_cs_high(); spi_tx(0xFFu);
        if (ocr[2] == 0x01u && ocr[3] == 0xAAu) {
            for (uint16_t t = 0u; t < 400u; t++) {
                r = sd_send_cmd(55u, 0UL); sd_cs_high(); spi_tx(0xFFu);
                r = sd_send_cmd(41u, 0x40000000UL); sd_cs_high(); spi_tx(0xFFu);
                if (r == 0x00u) break;
                _delay_ms(2);
            }
            if (r != 0x00u) return 0u;
            r = sd_send_cmd(58u, 0UL);
            if (r == 0x00u) {
                for (uint8_t i = 0u; i < 4u; i++) ocr[i] = spi_tx(0xFFu);
                if (ocr[0] & 0x40u) g_sd.sdhc = 1u;
            }
            sd_cs_high(); spi_tx(0xFFu);
            return 1u;
        }
    } else {
        sd_cs_high(); spi_tx(0xFFu);
    }

    for (uint16_t t = 0u; t < 400u; t++) {
        r = sd_send_cmd(55u, 0UL); sd_cs_high(); spi_tx(0xFFu);
        r = sd_send_cmd(41u, 0UL); sd_cs_high(); spi_tx(0xFFu);
        if (r == 0x00u) break;
        _delay_ms(2);
    }
    if (r != 0x00u) return 0u;
    r = sd_send_cmd(16u, 512UL);
    sd_cs_high(); spi_tx(0xFFu);
    return (r == 0x00u) ? 1u : 0u;
}

static uint8_t sd_read_sector(uint32_t lba, uint8_t *dst) {
    uint32_t addr = g_sd.sdhc ? lba : (lba << 9);
    if (sd_send_cmd(17u, addr) != 0x00u) { sd_cs_high(); spi_tx(0xFFu); return 0u; }
    uint8_t tok = 0xFFu;
    for (uint16_t t = 0u; t < 60000u; t++) {
        tok = spi_tx(0xFFu);
        if (tok != 0xFFu) break;
    }
    if (tok != 0xFEu) { sd_cs_high(); spi_tx(0xFFu); return 0u; }
    for (uint16_t i = 0u; i < 512u; i++) dst[i] = spi_tx(0xFFu);
    (void)spi_tx(0xFFu); (void)spi_tx(0xFFu);
    sd_cs_high(); spi_tx(0xFFu);
    return 1u;
}

static uint16_t rd16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint8_t mem_eq(const uint8_t *a, const char *b, uint8_t n) {
    for (uint8_t i = 0u; i < n; i++) if (a[i] != (uint8_t)b[i]) return 0u;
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
    }
    uint16_t v = rd16(&g_shared_scratch[off]);
    return (v >= 0xFFF8u) ? 0x0FFFFFFFUL : (uint32_t)v;
}

static uint32_t clus_to_lba(uint32_t clus) {
    return g_sd.data_lba + (clus - 2UL) * (uint32_t)g_sd.spc;
}

static uint8_t fat_mount(void) {
    uint8_t *sec = g_shared_scratch;
    if (!sd_read_sector(0UL, sec) || rd16(&sec[510]) != 0xAA55u) return 0u;
    uint32_t vbr_lba = 0UL;
    uint8_t looks_vbr = (rd16(&sec[11]) == 512u && sec[13] != 0u &&
                         (mem_eq(&sec[54], "FAT", 3u) || mem_eq(&sec[82], "FAT32", 5u)));
    if (!looks_vbr) {
        for (uint8_t p = 0u; p < 4u; p++) {
            const uint8_t *pe = &sec[446u + p * 16u];
            if (pe[4] != 0u && rd32(&pe[8]) != 0UL) { vbr_lba = rd32(&pe[8]); break; }
        }
        if (vbr_lba == 0UL || !sd_read_sector(vbr_lba, sec) || rd16(&sec[510]) != 0xAA55u) return 0u;
    }
    if (rd16(&sec[11]) != 512u || sec[13] == 0u) return 0u;
    g_sd.spc = sec[13];
    uint16_t rsvd = rd16(&sec[14]);
    uint8_t nfats = sec[16];
    uint16_t root_en = rd16(&sec[17]);
    uint16_t fsz16 = rd16(&sec[22]);
    uint32_t fsz = fsz16 ? (uint32_t)fsz16 : rd32(&sec[36]);
    g_sd.fat_lba = vbr_lba + (uint32_t)rsvd;
    if (root_en == 0u && fsz16 == 0u) {
        g_sd.is_fat32 = 1u;
        g_sd.root_sectors = 0u;
        g_sd.root_lba = rd32(&sec[44]);
        g_sd.data_lba = g_sd.fat_lba + (uint32_t)nfats * fsz;
    } else {
        g_sd.is_fat32 = 0u;
        g_sd.root_lba = g_sd.fat_lba + (uint32_t)nfats * fsz;
        g_sd.root_sectors = (uint16_t)(((uint32_t)root_en * 32UL + 511UL) >> 9);
        g_sd.data_lba = g_sd.root_lba + (uint32_t)g_sd.root_sectors;
    }
    return 1u;
}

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
            for (uint16_t i = 0u; i < chunk; i++) dst_ram[i] = g_shared_scratch[sec_off + i];
            dst_ram += chunk;
        } else {
            SPSR = (1 << SPI2X);
            SPIRAM_CS_PORT &= (uint8_t)~(1 << SPIRAM_CS_BIT);
            spi_tx(SPIRAM_CMD_WRITE);
            spi_tx((uint8_t)((spiram_dst >> 16) & 0x01u));
            spi_tx((uint8_t)((spiram_dst >> 8) & 0xFFu));
            spi_tx((uint8_t)(spiram_dst & 0xFFu));
            for (uint16_t i = 0u; i < chunk; i++) spi_tx(g_shared_scratch[sec_off + i]);
            SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
            SPSR = 0u;
            spiram_dst += chunk;
        }
        fpos += chunk;
        len  -= chunk;
    }
    return 1u;
}

static uint8_t fat_find_root_file(const char *name11, uint32_t *out_clus, uint32_t *out_size) {
    uint8_t *sec = g_shared_scratch;
    if (!g_sd.is_fat32) {
        for (uint16_t s = 0u; s < g_sd.root_sectors; s++) {
            if (!sd_read_sector(g_sd.root_lba + s, sec)) return 0u;
            for (uint16_t o = 0u; o < 512u; o += 32u) {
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
    for (uint16_t guard = 0u; guard < 128u && clus >= 2UL && clus < 0x0FFFFFF8UL; guard++) {
        uint32_t base = clus_to_lba(clus);
        for (uint8_t s = 0u; s < g_sd.spc; s++) {
            if (!sd_read_sector(base + s, sec)) return 0u;
            for (uint16_t o = 0u; o < 512u; o += 32u) {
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

static uint8_t probe_uze_trailer(uint32_t clus, uint32_t fsize, uint32_t *out_base) {
    if (fsize <= 61980UL) return 0u;
    g_sd.file_start_clus = clus;
    g_sd.file_size = fsize;
    g_sd.cur_clus = clus;
    g_sd.cur_clus_idx = 0u;
    uint8_t uzf[28];
    if (!sd_file_stream(61952UL, uzf, 0UL, 28u)) return 0u;
    if (!mem_eq(uzf, "UZFILES1", 8u) || !mem_eq(&uzf[12], "FREETEN.DAT", 11u)) return 0u;
    *out_base = 61952UL + 28UL;
    return 1u;
}

static uint8_t fat_find_any_freeten_uze(uint32_t *out_clus, uint32_t *out_size, uint32_t *out_base) {
    /* Scan root dir for any .UZE file carrying our UZFILES1 "FREETEN.DAT" trailer. */
    uint8_t entry_buf[32];
    if (!g_sd.is_fat32) {
        for (uint16_t s = 0u; s < g_sd.root_sectors; s++) {
            for (uint16_t o = 0u; o < 512u; o += 32u) {
                if (!sd_read_sector(g_sd.root_lba + s, g_shared_scratch)) return 0u;
                for (uint8_t k = 0u; k < 32u; k++) entry_buf[k] = g_shared_scratch[o + k];
                if (entry_buf[0] == 0x00u) return 0u;
                if (entry_buf[0] == 0xE5u || (entry_buf[11] & 0x18u)) continue;
                if (mem_eq(&entry_buf[8], "UZE", 3u)) {
                    uint32_t c = (uint32_t)rd16(&entry_buf[26]);
                    uint32_t sz = rd32(&entry_buf[28]);
                    if (probe_uze_trailer(c, sz, out_base)) {
                        *out_clus = c; *out_size = sz;
                        return 1u;
                    }
                }
            }
        }
        return 0u;
    }
    uint32_t clus = g_sd.root_lba;
    for (uint16_t guard = 0u; guard < 64u && clus >= 2UL && clus < 0x0FFFFFF8UL; guard++) {
        uint32_t base = clus_to_lba(clus);
        for (uint8_t s = 0u; s < g_sd.spc; s++) {
            for (uint16_t o = 0u; o < 512u; o += 32u) {
                if (!sd_read_sector(base + s, g_shared_scratch)) return 0u;
                for (uint8_t k = 0u; k < 32u; k++) entry_buf[k] = g_shared_scratch[o + k];
                if (entry_buf[0] == 0x00u) return 0u;
                if (entry_buf[0] == 0xE5u || (entry_buf[11] & 0x18u)) continue;
                if (mem_eq(&entry_buf[8], "UZE", 3u)) {
                    uint32_t c = ((uint32_t)rd16(&entry_buf[20]) << 16) | (uint32_t)rd16(&entry_buf[26]);
                    uint32_t sz = rd32(&entry_buf[28]);
                    if (probe_uze_trailer(c, sz, out_base)) {
                        *out_clus = c; *out_size = sz;
                        return 1u;
                    }
                }
            }
        }
        clus = fat_next_cluster(clus);
    }
    return 0u;
}

uint8_t ft_sd_pack_init(void) {
    g_sd.ready = 0u;
    g_sd.music_count = 0u;
    g_sd.sprite_bytes = 0u;
    g_sd.loaded_track = 0xFFu;
    g_sd.loaded_track_len = 0UL;
    g_sd.loaded_track_div = 2u;

    spi_begin_sd_mode(1u);
    if (!sd_hw_init()) { spi_restore_spiram_mode(); return 0u; }
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = 0u;
    if (!fat_mount()) { spi_restore_spiram_mode(); return 0u; }

    uint32_t clus = 0UL, fsize = 0UL, base_ofs = 0UL;
    uint8_t found = 0u;
    if (fat_find_root_file("FREETEN DAT", &clus, &fsize)) {
        base_ofs = 0UL;
        found = 1u;
    } else if (fat_find_root_file("FREETEN UZE", &clus, &fsize) && probe_uze_trailer(clus, fsize, &base_ofs)) {
        found = 1u;
    } else if (fat_find_any_freeten_uze(&clus, &fsize, &base_ofs)) {
        found = 1u;
    }
    if (!found) { spi_restore_spiram_mode(); return 0u; }

    g_sd.file_start_clus = clus;
    g_sd.file_size       = fsize;
    g_sd.pack_base_ofs   = base_ofs;
    g_sd.cur_clus        = clus;
    g_sd.cur_clus_idx    = 0u;

    FtPackHeader ph;
    if (!sd_file_stream(base_ofs, (uint8_t *)&ph, 0UL, sizeof(ph)) ||
        !mem_eq((const uint8_t *)ph.magic, "FTCPPAK1", 8u) ||
        ph.sprite_size == 0UL || ph.sprite_size > 8192UL) {
        spi_restore_spiram_mode();
        return 0u;
    }

    uint8_t mcnt = (ph.music_count > FT_MAX_TRACKS) ? FT_MAX_TRACKS : (uint8_t)ph.music_count;
    if (mcnt > 0u) {
        if (!sd_file_stream(base_ofs + sizeof(ph), (uint8_t *)g_sd.tracks, 0UL,
                            (uint32_t)mcnt * sizeof(FtMusicEntry))) {
            mcnt = 0u;
        }
    }

    /* Stream the 7,952-byte 16-color sprite sheet straight into SPIRAM_SPRITE_BASE */
    if (!sd_file_stream(base_ofs + ph.sprite_ofs, 0, SPIRAM_SPRITE_BASE, ph.sprite_size)) {
        spi_restore_spiram_mode();
        return 0u;
    }

    g_sd.sprite_bytes = (uint16_t)ph.sprite_size;
    g_sd.music_count  = mcnt;
    g_sd.ready        = 1u;
    spi_restore_spiram_mode();
    return 1u;
}

uint8_t ft_sd_pack_ready(void) { return g_sd.ready; }
uint8_t ft_sd_pack_music_count(void) { return g_sd.ready ? g_sd.music_count : 0u; }
uint16_t ft_sd_pack_sprite_bytes(void) { return g_sd.ready ? g_sd.sprite_bytes : 0u; }

uint8_t ft_sd_pack_load_music(uint8_t track_idx, uint32_t *out_bytes, uint8_t *out_div) {
    if (!g_sd.ready || g_sd.music_count == 0u) return 0u;
    if (track_idx >= g_sd.music_count) track_idx = (uint8_t)(track_idx % g_sd.music_count);
    if (g_sd.loaded_track == track_idx && g_sd.loaded_track_len > 0UL) {
        if (out_bytes) *out_bytes = g_sd.loaded_track_len;
        if (out_div)   *out_div   = g_sd.loaded_track_div;
        return 1u;
    }
    const FtMusicEntry *me = &g_sd.tracks[track_idx];
    if (me->size == 0UL || me->size > SPIRAM_MUSIC_MAX) return 0u;

    spi_begin_sd_mode(0u);
    uint8_t ok = sd_file_stream(g_sd.pack_base_ofs + me->offset, 0, SPIRAM_MUSIC_BASE, me->size);
    spi_restore_spiram_mode();
    if (!ok) return 0u;

    g_sd.loaded_track     = track_idx;
    g_sd.loaded_track_len = me->size;
    g_sd.loaded_track_div = me->div ? me->div : 2u;
    if (out_bytes) *out_bytes = g_sd.loaded_track_len;
    if (out_div)   *out_div   = g_sd.loaded_track_div;
    return 1u;
}
#else
uint8_t  ft_sd_pack_init(void) { return 0u; }
uint8_t  ft_sd_pack_ready(void) { return 0u; }
uint8_t  ft_sd_pack_music_count(void) { return 0u; }
uint16_t ft_sd_pack_sprite_bytes(void) { return 0u; }
uint8_t  ft_sd_pack_load_music(uint8_t t, uint32_t *b, uint8_t *d) { (void)t; (void)b; (void)d; return 0u; }
#endif
