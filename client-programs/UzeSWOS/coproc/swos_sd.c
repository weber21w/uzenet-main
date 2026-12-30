/*
 * swos_sd.c - Standalone SDv1/SDv2/SDHC + FAT16/FAT32 + UZFILES1 pack loader
 *             and TeamDb_* implementation for UzeSWOS 16-Color Coprocessor Edition.
 *
 * Reuses g_shared_scratch[0..511] as its 512-byte sector buffer (0 B extra sector RAM).
 * Zero SD access ever occurs during match play: tactics + directory live in SPI RAM,
 * and the active 162-byte match skill/order hot cache stays resident in AVR SRAM.
 */
#include "swos_sd.h"
#include "swos_config.h"
#include "swos_coproc.h"
#include "spiram.h"
#include "../teamdb.h"
#include "../team_assets.h"
#include "../tactics_assets.h"
#include "../uzeswos_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

/* 162-byte match hot cache: 128 B skills (2*16*4) + 2 B goalie + 32 B order */
#define LOGIC_SKILL_BYTES   128u
#define LOGIC_GOALIE_OFS    128u
#define LOGIC_ORDER_OFS     130u
#define LOGIC_CACHE_BYTES   162u

static uint8_t  g_logic_cache[LOGIC_CACHE_BYTES];
static uint8_t  g_tactic_cache[20];
static uint8_t  g_tactic_valid = 0u;
static uint8_t  g_tactic_key[4]; /* id0, q0, id1, q1 */
static uint8_t  g_selected_tactic[2] = { 0u, 4u };
static char     g_team_names[2][17];
static uint16_t g_team_count = 0u;
static uint8_t  g_pack_ready = 0u;
static uint8_t  g_match_ready = 0u;

typedef struct {
    uint8_t  ready;
    uint8_t  sdhc;
    uint8_t  is_fat32;
    uint8_t  spc;
    uint32_t fat_lba;
    uint32_t data_lba;
    uint32_t root_lba;
    uint16_t root_sectors;
    uint32_t file_start_clus;
    uint32_t file_size;
    uint32_t pack_base_ofs;
    uint32_t cur_clus;
    uint16_t cur_clus_idx;
    SwosCoprocPackHdr hdr;
} SwosSdState;

static SwosSdState g_sd;

static inline uint16_t rd16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t mem_eq_pstr(const uint8_t *a, const char *b_pgm, uint8_t n) {
    for (uint8_t i = 0u; i < n; i++) {
        if (a[i] != pgm_read_byte(b_pgm + i)) return 0u;
    }
    return 1u;
}

static inline void sd_cs_low(void)  { SD_CS_PORT &= (uint8_t)~(1 << SD_CS_BIT); }
static inline void sd_cs_high(void) { SD_CS_PORT |=  (1 << SD_CS_BIT); }

static uint8_t spi_tx(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static uint8_t g_saved_video_en = 0u;

static void spi_begin_sd_mode(uint8_t slow) {
    g_saved_video_en = g_video_spi_enable;
    if (g_saved_video_en) {
        spiram_wait_main_safe();
        g_video_spi_enable = 0u;
    }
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
    g_video_spi_enable = g_saved_video_en;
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
        r = sd_send_cmd(1u, 0UL); sd_cs_high(); spi_tx(0xFFu);
        if (r == 0x00u) break;
        _delay_ms(2);
    }
    if (r != 0x00u) return 0u;
    r = sd_send_cmd(16u, 512UL);
    sd_cs_high(); spi_tx(0xFFu);
    return (r == 0x00u) ? 1u : 0u;
}

static uint8_t sd_read_sector(uint32_t lba, uint8_t *buf512) {
    uint32_t addr = g_sd.sdhc ? lba : (lba << 9);
    uint8_t r = sd_send_cmd(17u, addr);
    if (r != 0x00u) { sd_cs_high(); spi_tx(0xFFu); return 0u; }
    uint16_t wait = 0u;
    do { r = spi_tx(0xFFu); } while (r == 0xFFu && ++wait < 40000u);
    if (r != 0xFEu) { sd_cs_high(); spi_tx(0xFFu); return 0u; }
    for (uint16_t i = 0u; i < 512u; i++) buf512[i] = spi_tx(0xFFu);
    (void)spi_tx(0xFFu);
    (void)spi_tx(0xFFu);
    sd_cs_high();
    spi_tx(0xFFu);
    return 1u;
}

static uint8_t fat_mount(void) {
    uint8_t *sec = g_shared_scratch;
    if (!sd_read_sector(0UL, sec)) return 0u;
    if (sec[510] != 0x55u || sec[511] != 0xAAu) return 0u;

    uint32_t part_lba = 0UL;
    if (sec[0] != 0xEBu && sec[0] != 0xE9u) {
        part_lba = rd32(&sec[454]);
        if (part_lba == 0UL || !sd_read_sector(part_lba, sec)) return 0u;
        if (sec[510] != 0x55u || sec[511] != 0xAAu) return 0u;
    }

    uint16_t bps = rd16(&sec[11]);
    uint8_t  spc = sec[13];
    uint16_t rsvd = rd16(&sec[14]);
    uint8_t  nfats = sec[16];
    uint16_t root_ents = rd16(&sec[17]);
    uint32_t spf = rd16(&sec[22]);
    if (spf == 0UL) spf = rd32(&sec[36]);
    if (bps != 512u || spc == 0u || nfats == 0u || spf == 0UL) return 0u;

    g_sd.spc = spc;
    g_sd.fat_lba = part_lba + rsvd;
    uint32_t root_start = g_sd.fat_lba + (uint32_t)nfats * spf;
    if (root_ents == 0u) {
        g_sd.is_fat32 = 1u;
        g_sd.data_lba = root_start;
        g_sd.root_lba = rd32(&sec[44]); /* root cluster */
        g_sd.root_sectors = 0u;
    } else {
        g_sd.is_fat32 = 0u;
        g_sd.root_lba = root_start;
        g_sd.root_sectors = (uint16_t)(((uint32_t)root_ents * 32UL + 511UL) >> 9);
        g_sd.data_lba = root_start + g_sd.root_sectors;
    }
    return 1u;
}

static inline uint32_t clus_to_lba(uint32_t c) {
    return g_sd.data_lba + (c - 2UL) * g_sd.spc;
}

static uint32_t fat_next_cluster(uint32_t clus) {
    uint8_t *sec = g_shared_scratch;
    if (g_sd.is_fat32) {
        uint32_t off = clus << 2;
        if (!sd_read_sector(g_sd.fat_lba + (off >> 9), sec)) return 0x0FFFFFFFUL;
        return rd32(&sec[off & 511u]) & 0x0FFFFFFFUL;
    }
    uint32_t off = clus << 1;
    if (!sd_read_sector(g_sd.fat_lba + (off >> 9), sec)) return 0x0FFFFFFFUL;
    uint16_t v = rd16(&sec[off & 511u]);
    return (v >= 0xFFF8u) ? 0x0FFFFFFFUL : (uint32_t)v;
}

static uint8_t fat_find_root_file_pstr(const char *name11_pgm, uint32_t *out_clus, uint32_t *out_size) {
    uint8_t *sec = g_shared_scratch;
    if (!g_sd.is_fat32) {
        for (uint16_t s = 0u; s < g_sd.root_sectors; s++) {
            if (!sd_read_sector(g_sd.root_lba + s, sec)) return 0u;
            for (uint16_t o = 0u; o < 512u; o += 32u) {
                if (sec[o] == 0x00u) return 0u;
                if (sec[o] == 0xE5u || (sec[o + 11u] & 0x18u)) continue;
                if (mem_eq_pstr(&sec[o], name11_pgm, 11u)) {
                    *out_clus = rd16(&sec[o + 26u]);
                    *out_size = rd32(&sec[o + 28u]);
                    return 1u;
                }
            }
        }
        return 0u;
    }
    uint32_t clus = g_sd.root_lba;
    while (clus >= 2UL && clus < 0x0FFFFFF8UL) {
        uint32_t lba0 = clus_to_lba(clus);
        for (uint8_t s = 0u; s < g_sd.spc; s++) {
            if (!sd_read_sector(lba0 + s, sec)) return 0u;
            for (uint16_t o = 0u; o < 512u; o += 32u) {
                if (sec[o] == 0x00u) return 0u;
                if (sec[o] == 0xE5u || (sec[o + 11u] & 0x18u)) continue;
                if (mem_eq_pstr(&sec[o], name11_pgm, 11u)) {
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

uint8_t swos_sd_init(void) {
    g_sd.ready = 0u;
    g_pack_ready = 0u;
    g_match_ready = 0u;
    g_team_count = 0u;
    g_tactic_valid = 0u;

    /* Default team names until loaded */
    g_team_names[0][0] = 'B'; g_team_names[0][1] = 'L'; g_team_names[0][2] = 'U'; g_team_names[0][3] = 'E'; g_team_names[0][4] = '\0';
    g_team_names[1][0] = 'R'; g_team_names[1][1] = 'E'; g_team_names[1][2] = 'D'; g_team_names[1][3] = '\0';

    spi_begin_sd_mode(1u);
    if (!sd_hw_init()) { spi_restore_spiram_mode(); return 0u; }
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = 0u;
    if (!fat_mount()) { spi_restore_spiram_mode(); return 0u; }

    uint32_t clus = 0UL, fsize = 0UL, base_ofs = 0UL;
    if (fat_find_root_file_pstr(PSTR("SWOSCP  DAT"), &clus, &fsize)) {
        base_ofs = 0UL;
    } else if (fat_find_root_file_pstr(PSTR("UZESWOS UZE"), &clus, &fsize) && fsize > 61980UL) {
        g_sd.file_start_clus = clus;
        g_sd.file_size = fsize;
        g_sd.cur_clus = clus;
        g_sd.cur_clus_idx = 0u;
        uint8_t uzf[28];
        if (!sd_file_stream(61952UL, uzf, 0UL, 28u) ||
            !mem_eq_pstr(uzf, PSTR("UZFILES1"), 8u) ||
            !mem_eq_pstr(&uzf[12], PSTR("SWOSCP.DAT"), 10u)) {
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

    if (!sd_file_stream(base_ofs, (uint8_t *)&g_sd.hdr, 0UL, sizeof(SwosCoprocPackHdr)) ||
        !mem_eq_pstr((const uint8_t *)g_sd.hdr.magic, PSTR("SWOSCP02"), 8u) ||
        g_sd.hdr.team_count < 2u || g_sd.hdr.team_count > SPIRAM_TEAMDIR_MAX) {
        spi_restore_spiram_mode();
        return 0u;
    }

    /* Stream complete team directory and 4,200-byte tactic bank into SPI RAM */
    uint32_t dir_bytes = (uint32_t)g_sd.hdr.team_count * SWOS_TEAM_DIR_ENTRY_BYTES;
    if (!sd_file_stream(base_ofs + g_sd.hdr.dir_ofs, 0, SPIRAM_TEAMDIR_BASE, dir_bytes) ||
        !sd_file_stream(base_ofs + g_sd.hdr.tactics_ofs, 0, SPIRAM_TACTICS_BASE, 4200UL)) {
        spi_restore_spiram_mode();
        return 0u;
    }

    g_team_count = g_sd.hdr.team_count;
    g_sd.ready = 1u;
    g_pack_ready = 1u;
    spi_restore_spiram_mode();
    return 1u;
}

uint8_t swos_sd_ready(void) { return g_sd.ready; }
const SwosCoprocPackHdr *swos_sd_hdr(void) { return &g_sd.hdr; }

uint8_t swos_sd_read_pack(uint32_t rel_ofs, uint8_t *dst, uint16_t len) {
    if (!g_sd.ready) return 0u;
    spi_begin_sd_mode(0u);
    uint8_t ok = sd_file_stream(g_sd.pack_base_ofs + rel_ofs, dst, 0UL, len);
    spi_restore_spiram_mode();
    return ok;
}

void swos_team_get_name(uint8_t team_slot, char *dst, uint8_t max_bytes) {
    if (!dst || max_bytes == 0u) return;
    team_slot = team_slot ? 1u : 0u;
    uint8_t i = 0u;
    while (i + 1u < max_bytes && i < 16u && g_team_names[team_slot][i]) {
        dst[i] = g_team_names[team_slot][i];
        i++;
    }
    dst[i] = '\0';
}

/* ==================== TeamDb_* API (exact swos.c contract) ==================== */
u8 TeamDb_InitPreMatch(void) { return g_pack_ready; }
u16 TeamDb_Count(void) { return g_team_count; }

u8 TeamDb_ReadName(u16 index, char *dst, u8 maxBytes) {
    if (!dst || maxBytes == 0u || !g_pack_ready || index >= g_team_count) return 0u;
    u8 n = (u8)(maxBytes - 1u);
    if (n > SWOS_TEAM_DIR_NAME_BYTES) n = SWOS_TEAM_DIR_NAME_BYTES;
    uint32_t addr = SPIRAM_TEAMDIR_BASE + (uint32_t)index * SWOS_TEAM_DIR_ENTRY_BYTES;
    spiram_read_block(addr, (uint8_t *)dst, n);
    dst[n] = '\0';
    return 1u;
}

static void build_logic_cache_from_spiram(void) {
    uint8_t tmp[4];
    for (uint8_t team = 0u; team < 2u; team++) {
        uint32_t raw = team ? SPIRAM_RAW_AWAY_BASE : SPIRAM_RAW_HOME_BASE;
        /* Team name */
        spiram_read_block(raw + SWOS_TEAMFILE_NAME_OFS, (uint8_t *)g_team_names[team], 16u);
        g_team_names[team][16] = '\0';
        /* 16 players x 4 skill bytes */
        for (uint8_t p = 0u; p < SWOS_ROSTER_PLAYERS; p++) {
            uint32_t src = raw + SWOS_TEAMFILE_HEADER_BYTES +
                           (uint32_t)p * SWOS_PLAYERFILE_BYTES + SWOS_PLAYERFILE_SKILLS_OFS;
            spiram_read_block(src, tmp, 4u);
            uint8_t dst = (uint8_t)(team * 64u + p * 4u);
            g_logic_cache[dst + 0u] = tmp[0];
            g_logic_cache[dst + 1u] = tmp[1];
            g_logic_cache[dst + 2u] = tmp[2];
            g_logic_cache[dst + 3u] = tmp[3];
        }
        /* Goalkeeper skill from price */
        spiram_read_block(raw + SWOS_TEAMFILE_HEADER_BYTES + 32UL, tmp, 1u);
        uint8_t gk = (uint8_t)(((uint16_t)tmp[0] + 3u) / 7u + 1u);
        if (gk > 7u) gk = 7u;
        g_logic_cache[LOGIC_GOALIE_OFS + team] = gk;
        /* Player order table (offsets 60..75) */
        spiram_read_block(raw + SWOS_TEAMFILE_PLAYER_ORDER_OFS,
                          &g_logic_cache[LOGIC_ORDER_OFS + team * 16u], 16u);
        for (uint8_t p = 0u; p < 16u; p++) {
            g_logic_cache[LOGIC_ORDER_OFS + team * 16u + p] &= 15u;
        }
    }
    spiram_write_block(SPIRAM_HOTCACHE_BASE, g_logic_cache, LOGIC_CACHE_BYTES);
}

u8 TeamDb_LoadSelected(u16 homeIndex, u16 awayIndex) {
    if (!g_pack_ready || homeIndex >= g_team_count || awayIndex >= g_team_count || homeIndex == awayIndex) {
        return 0u;
    }
    uint8_t t0 = 0u, t1 = 4u;
    spiram_read_block(SPIRAM_TEAMDIR_BASE + (uint32_t)homeIndex * SWOS_TEAM_DIR_ENTRY_BYTES + SWOS_TEAM_DIR_NAME_BYTES, &t0, 1u);
    spiram_read_block(SPIRAM_TEAMDIR_BASE + (uint32_t)awayIndex * SWOS_TEAM_DIR_ENTRY_BYTES + SWOS_TEAM_DIR_NAME_BYTES, &t1, 1u);
    g_selected_tactic[0] = (t0 < 12u) ? t0 : 0u;
    g_selected_tactic[1] = (t1 < 12u) ? t1 : 0u;

    uint32_t h_ofs = g_sd.hdr.records_ofs + (uint32_t)homeIndex * SWOS_TEAMFILE_BYTES;
    uint32_t a_ofs = g_sd.hdr.records_ofs + (uint32_t)awayIndex * SWOS_TEAMFILE_BYTES;
    spi_begin_sd_mode(0u);
    uint8_t ok = sd_file_stream(g_sd.pack_base_ofs + h_ofs, 0, SPIRAM_RAW_HOME_BASE, SWOS_TEAMFILE_BYTES) &&
                 sd_file_stream(g_sd.pack_base_ofs + a_ofs, 0, SPIRAM_RAW_AWAY_BASE, SWOS_TEAMFILE_BYTES);
    spi_restore_spiram_mode();
    if (!ok) return 0u;

    build_logic_cache_from_spiram();
    g_match_ready = 1u;
    g_tactic_valid = 0u;
    return 1u;
}

void TeamDb_EndPreMatch(void) { }
u8 TeamDb_MatchReady(void) { return g_match_ready; }
u8 TeamDb_Tactic(u8 team) {
    team = team ? 1u : 0u;
    return g_match_ready ? g_selected_tactic[team] : 0u;
}

void TeamDb_PrepareLogicCache(void) {
    /* Already resident in AVR SRAM (g_logic_cache) — zero SPI traffic per tick! */
}

void TeamDb_PrepareTacticCache(u8 id0, u8 q0, u8 id1, u8 q1) {
    if (!g_match_ready) return;
    if (id0 >= SWOS_TACTIC_COUNT) id0 = 0u;
    if (id1 >= SWOS_TACTIC_COUNT) id1 = 0u;
    if (q0 >= SWOS_TACTIC_BALL_QUADRANTS) q0 = 0u;
    if (q1 >= SWOS_TACTIC_BALL_QUADRANTS) q1 = 0u;
    if (g_tactic_valid && g_tactic_key[0] == id0 && g_tactic_key[1] == q0 &&
        g_tactic_key[2] == id1 && g_tactic_key[3] == q1) {
        return;
    }
    spiram_read_block(SPIRAM_TACTICS_BASE + (uint32_t)id0 * 350UL + (uint32_t)q0 * 10UL, &g_tactic_cache[0], 10u);
    spiram_read_block(SPIRAM_TACTICS_BASE + (uint32_t)id1 * 350UL + (uint32_t)q1 * 10UL, &g_tactic_cache[10], 10u);
    g_tactic_key[0] = id0; g_tactic_key[1] = q0;
    g_tactic_key[2] = id1; g_tactic_key[3] = q1;
    g_tactic_valid = 1u;
}

u8 TeamDb_TacticCached(u8 team, u8 role) {
    if (role < 1u || role > 10u) return 0u;
    if (g_match_ready && g_tactic_valid) {
        return g_tactic_cache[(team ? 10u : 0u) + (role - 1u)];
    }
    return 0u;
}

u8 TeamDb_TacticByte(u8 id, u8 role, u8 q) {
    if (!g_match_ready || role < 1u || role > 10u) return 0u;
    if (id >= SWOS_TACTIC_COUNT) id = 0u;
    if (q >= SWOS_TACTIC_BALL_QUADRANTS) q = 0u;
    uint8_t v = 0u;
    spiram_read_block(SPIRAM_TACTICS_BASE + (uint32_t)id * 350UL + (uint32_t)q * 10UL + (role - 1u), &v, 1u);
    return v;
}

u8 TeamDb_PlayerSkillByte(u8 team, u8 local, u8 byteNo) {
    team = team ? 1u : 0u;
    if (local >= SWOS_ROSTER_PLAYERS) local = 0u;
    if (byteNo >= SWOS_PLAYER_SKILL_BYTES) byteNo = 0u;
    if (g_match_ready) {
        return g_logic_cache[(uint8_t)(team * 64u + local * 4u + byteNo)];
    }
    return 0x44u;
}

u8 TeamDb_GoalieSkill(u8 team) {
    team = team ? 1u : 0u;
    if (g_match_ready) return g_logic_cache[LOGIC_GOALIE_OFS + team];
    return 5u;
}

u8 TeamDb_InitialRosterLocal(u8 team, u8 orderPos) {
    team = team ? 1u : 0u;
    if (orderPos >= SWOS_ROSTER_PLAYERS) return 0u;
    if (g_match_ready) return g_logic_cache[LOGIC_ORDER_OFS + team * 16u + orderPos];
    return orderPos;
}

u8 TeamDb_RosterOrder(u8 team, u8 orderPos) {
    return TeamDb_InitialRosterLocal(team, orderPos);
}

/* Unused legacy TeamDb stubs (required only by teamdb.h declarations) */
u8 TeamDb_PitchReady(void) { return 0u; }
u8 TeamDb_DrawPitchWindow(u16 x, u16 y) { (void)x; (void)y; return 0u; }
u8 TeamDb_DrawPitchRows(u16 x, u16 y, u8 r0, u8 rc) { (void)x; (void)y; (void)r0; (void)rc; return 0u; }
u8 TeamDb_ReadPlayerSpriteFrame(u8 f, u8 *d) { (void)f; (void)d; return 0u; }
u8 TeamDb_ReadGoalkeeperSpriteFrame(u8 f, u8 *d) { (void)f; (void)d; return 0u; }
u8 TeamDb_DebugState(void) { return (uint8_t)((g_pack_ready ? 1u : 0u) | (g_match_ready ? 2u : 0u)); }
u8 TeamDb_DebugPackReadyRaw(void) { return g_pack_ready; }
u8 TeamDb_DebugMatchReadyRaw(void) { return g_match_ready; }
u8 TeamDb_DebugPitchReadyRaw(void) { return 0u; }
u16 TeamDb_DebugPitchReadyAddr(void) { return 0u; }
u16 TeamDb_DebugMatchReadyAddr(void) { return 0u; }
u16 TeamDb_DebugPackReadyAddr(void) { return 0u; }
