/*
 * Compact 20 B/ROM + 15-row lazy .UZE header cache + unlimited multi-page SD
 * + full-root [NET] reconciliation + FAT multi-sector dedup test suite.
 * Compiled with -DBL6_COMPACT_ROMS=1 to exercise the exact ESP8266 code paths.
 */
#include "un_boot6_host.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef BL6_COMPACT_ROMS
#error "Compile test_boot6_compact.c with -DBL6_COMPACT_ROMS=1"
#endif

typedef struct {
    UnBoot6Host host;
    uint8_t sram[0x1100];
    uint8_t eeprom[64];
    uint8_t spiram[131072];
    uint8_t app_flash[61440];
    uint8_t *sd_img;
    size_t   sd_sectors;
    uint32_t sd_read_count;
    uint32_t sd_read_data_lba_min;
    uint32_t sd_data_reads;
    uint32_t spiram_wr_count;
    uint32_t spiram_rd_count;
    uint32_t spiram_blit_count;
    uint32_t flash_spiram_count;
    uint32_t sdw_cmd_count;
    uint32_t sdw_max_burst;
    uint32_t sdw_open_lba;
    uint8_t  sdw_open_rem;
    uint8_t  sdw_fail_once_at; /* If >0, inject rc=0xFE on this 1-based block index inside open burst */
    uint8_t  sdw_blk_seen;
    uint8_t  sdw_aborts_seen;
    uint32_t lan_fail_after;   /* If >0, c_lan_read fails once offset >= lan_fail_after */
    uint8_t  avr_extra_flags;
    uint8_t  spiram_alias_64k;
    uint8_t  released;
    uint8_t  release_reason;
    uint32_t boot_sd_cluster;
    uint32_t http_req_count;
    uint8_t  tx_q[65536];
    size_t   tx_len;
    const uint8_t *http_file;
    uint32_t http_file_size;
    UnBoot6LanReq pending_lan;
    uint8_t  has_lan_req;
    const uint8_t *lan_data;
    uint32_t lan_size;
    uint8_t  lan_finished;
    uint8_t  lan_ok;
} CompactEnv;

static uint16_t rd16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)(v >> 24);
}

static void c_tx(void *ctx, const uint8_t *d, size_t n)
{
    CompactEnv *e = (CompactEnv *)ctx;
    assert(e->tx_len + n <= sizeof(e->tx_q));
    memcpy(e->tx_q + e->tx_len, d, n);
    e->tx_len += n;
}
static void c_baud(void *ctx, uint32_t b) { (void)ctx; (void)b; }
static void c_rel(void *ctx, uint8_t r)
{
    CompactEnv *e = (CompactEnv *)ctx;
    e->released = 1u;
    e->release_reason = r;
}

static bool c_lan_poll(void *ctx, UnBoot6LanReq *out)
{
    CompactEnv *e = (CompactEnv *)ctx;
    if (!e->has_lan_req) return false;
    *out = e->pending_lan;
    e->has_lan_req = 0u;
    return true;
}

static int c_lan_read(void *ctx, uint32_t offset, uint8_t *dst, size_t len)
{
    CompactEnv *e = (CompactEnv *)ctx;
    if (!e->lan_data || offset + len > e->lan_size) return -1;
    if (e->lan_fail_after > 0u && offset >= e->lan_fail_after) return -1;
    memcpy(dst, e->lan_data + offset, len);
    return (int)len;
}

static void c_lan_finish(void *ctx, bool ok, uint16_t w, uint16_t u, const char *err)
{
    CompactEnv *e = (CompactEnv *)ctx;
    (void)w; (void)u; (void)err;
    e->lan_finished = 1u;
    e->lan_ok = ok ? 1u : 0u;
}

static int c_http(void *ctx, const char *path, uint32_t offset,
                  uint8_t *dst, size_t len, uint32_t *out_total)
{
    CompactEnv *e = (CompactEnv *)ctx;
    (void)path;
    e->http_req_count++;
    if (!e->http_file) return -1;
    if (out_total) *out_total = e->http_file_size;
    if (offset >= e->http_file_size) return 0;
    size_t n = e->http_file_size - offset;
    if (n > len) n = len;
    memcpy(dst, e->http_file + offset, n);
    return (int)n;
}

static void run_avr_burst(CompactEnv *e)
{
    size_t guard = 0;
    while (e->tx_len > 0) {
        assert(++guard < 20000);
        uint8_t buf[65536];
        size_t len = e->tx_len;
        memcpy(buf, e->tx_q, len);
        e->tx_len = 0;
        size_t pos = 0;
        while (pos < len) {
            if (e->sdw_open_rem > 0u) {
                /* Inside open CMD25 OP_SD_WRITE: expect raw [512B][crc16 LE] (NO opcodes!) */
                assert(len - pos >= 514u);
                const uint8_t *sec = buf + pos; pos += 512u;
                uint16_t crc = rd16(buf + pos); pos += 2;
                e->sdw_blk_seen++;
                if (crc != un_boot6_crc16(0u, sec, 512u)) {
                    /* Host aborted mid-burst via bad-CRC -> AVR runs 0xFD Stop-Tran & returns 0xFE */
                    e->sdw_open_rem = 0u;
                    e->sdw_aborts_seen++;
                    uint8_t rsp[2] = { BL6_TICK_MAGIC, 0xFEu };
                    un_boot6_feed(&e->host, rsp, sizeof(rsp));
                    continue;
                }
                if (e->sdw_fail_once_at > 0u && e->sdw_blk_seen == e->sdw_fail_once_at) {
                    /* Simulate transient UART glitch mid-burst -> AVR exits CMD25 with 0xFE */
                    e->sdw_fail_once_at = 0u;
                    e->sdw_open_rem = 0u;
                    uint8_t rsp[2] = { BL6_TICK_MAGIC, 0xFEu };
                    un_boot6_feed(&e->host, rsp, sizeof(rsp));
                    continue;
                }
                assert(e->sdw_open_lba < e->sd_sectors);
                memcpy(e->sd_img + (size_t)e->sdw_open_lba * 512u, sec, 512u);
                e->sdw_open_lba++;
                e->sdw_open_rem--;
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
                continue;
            }
            uint8_t op = buf[pos++];
            if (op == BL6_OP_END_FRAME) return;
            if (op == BL6_OP_MEM_WRITE) {
                uint16_t addr = rd16(buf + pos); pos += 2;
                uint16_t n = rd16(buf + pos); pos += 2;
                memcpy(e->sram + addr, buf + pos, n);
                pos += n;
            } else if (op == BL6_OP_MEM_RLE) {
                uint16_t addr = rd16(buf + pos); pos += 2;
                uint16_t dst_len = rd16(buf + pos); pos += 2;
                size_t w = 0;
                while (w < dst_len) {
                    uint8_t b = buf[pos++];
                    if (b & 0x80u) {
                        size_t cnt = (size_t)(b & 0x7Fu) + 2u;
                        uint8_t v = buf[pos++];
                        while (cnt-- && w < dst_len) e->sram[addr + w++] = v;
                    } else {
                        size_t cnt = (size_t)b + 1u;
                        while (cnt-- && w < dst_len) e->sram[addr + w++] = buf[pos++];
                    }
                }
            } else if (op == BL6_OP_SD_INIT) {
                uint8_t rsp[3] = { BL6_TICK_MAGIC, 0u, 3u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_SD_READ) {
                uint32_t lba = rd32(buf + pos); pos += 4;
                e->sd_read_count++;
                if (lba >= e->sd_read_data_lba_min) e->sd_data_reads++;
                assert(lba < e->sd_sectors);
                const uint8_t *sec = e->sd_img + (size_t)lba * 512u;
                uint8_t rsp[516];
                rsp[0] = BL6_TICK_MAGIC;
                rsp[1] = 0u;
                memcpy(rsp + 2, sec, 512u);
                wr16(rsp + 514, un_boot6_crc16(0u, sec, 512u));
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_SD_WRITE) {
                uint32_t lba = rd32(buf + pos); pos += 4;
                uint8_t cnt = buf[pos++];
                assert(cnt >= 1u);
                e->sdw_cmd_count++;
                if (cnt > e->sdw_max_burst) e->sdw_max_burst = cnt;
                e->sdw_open_lba = lba;
                e->sdw_open_rem = cnt;
                /* Immediately process block 0 in the same buffer via top of loop */
                continue;
            } else if (op == BL6_OP_EEPROM_RW) {
                uint8_t rw = buf[pos++];
                uint16_t addr = rd16(buf + pos); pos += 2;
                uint8_t val = buf[pos++];
                if (rw && addr < sizeof(e->eeprom)) e->eeprom[addr] = val;
                uint8_t rsp[3] = { BL6_TICK_MAGIC, 0u, (addr < sizeof(e->eeprom)) ? e->eeprom[addr] : 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_SPIRAM_WRITE) {
                uint32_t a = (uint32_t)buf[pos] | ((uint32_t)buf[pos + 1] << 8) | ((uint32_t)buf[pos + 2] << 16);
                pos += 3;
                uint16_t n = rd16(buf + pos); pos += 2;
                assert(n >= 1u && n <= 512u);
                const uint8_t *p = buf + pos; pos += n;
                uint16_t crc = rd16(buf + pos); pos += 2;
                assert(crc == un_boot6_crc16(0u, p, n));
                uint32_t mask = e->spiram_alias_64k ? 0xFFFFu : 0x1FFFFu;
                for (uint16_t i = 0; i < n; ++i) e->spiram[(a + i) & mask] = p[i];
                e->spiram_wr_count++;
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_SPIRAM_READ) {
                uint32_t a = (uint32_t)buf[pos] | ((uint32_t)buf[pos + 1] << 8) | ((uint32_t)buf[pos + 2] << 16);
                pos += 3;
                uint16_t n = rd16(buf + pos); pos += 2;
                assert(n <= 512u);
                uint8_t rsp[516];
                rsp[0] = BL6_TICK_MAGIC;
                rsp[1] = 0u;
                uint32_t mask = e->spiram_alias_64k ? 0xFFFFu : 0x1FFFFu;
                for (uint16_t i = 0; i < n; ++i) rsp[2u + i] = e->spiram[(a + i) & mask];
                wr16(rsp + 2u + n, un_boot6_crc16(0u, rsp + 2u, n));
                e->spiram_rd_count++;
                un_boot6_feed(&e->host, rsp, (size_t)(2u + n + 2u));
            } else if (op == BL6_OP_FLASH_SPIRAM) {
                uint32_t a = (uint32_t)buf[pos] | ((uint32_t)buf[pos + 1] << 8) | ((uint32_t)buf[pos + 2] << 16);
                pos += 3;
                uint8_t np = buf[pos++];
                assert(np >= 1u && np <= BL6_MAX_FLASH_PAGES);
                for (uint32_t i = 0; i < (uint32_t)np * 256u; ++i) {
                    e->app_flash[i] = e->spiram[(a + i) & 0x1FFFFu];
                }
                e->flash_spiram_count++;
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_SPIRAM_BLIT) {
                uint32_t a = (uint32_t)buf[pos] | ((uint32_t)buf[pos + 1] << 8) | ((uint32_t)buf[pos + 2] << 16);
                pos += 3;
                uint16_t dst = rd16(buf + pos); pos += 2;
                uint16_t n = rd16(buf + pos); pos += 2;
                assert(dst >= BL6_RAM_WRITE_LO && (uint32_t)dst + n <= BL6_RAM_WRITE_HI);
                for (uint16_t i = 0; i < n; ++i) e->sram[dst + i] = e->spiram[(a + i) & 0x1FFFFu];
                e->spiram_blit_count++;
            } else if (op == BL6_OP_BOOT_SD) {
                e->boot_sd_cluster = rd32(buf + pos); pos += 4;
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
                return;
            } else if (op == BL6_OP_BOOT_APP) {
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
                return;
            } else {
                assert(0 && "unexpected opcode");
            }
        }
    }
}

static void send_tick(CompactEnv *e, uint16_t joy)
{
    uint8_t tick[BL6_TICK_LEN] = { BL6_TICK_MAGIC, (uint8_t)(BL6_FLAG_SD_OK | e->avr_extra_flags),
                                   (uint8_t)(joy & 0xFFu), (uint8_t)(joy >> 8), 0, 0, 0, 0 };
    un_boot6_feed(&e->host, tick, sizeof(tick));
    run_avr_burst(e);
}

static void vram_row_text(const UnBoot6Host *h, uint8_t row, char out[39])
{
    for (uint8_t c = 0u; c < BL6_COLS; ++c) {
        uint8_t g = h->vram[(size_t)row * BL6_COLS + c];
        out[c] = (g < 95u) ? (char)(g + 32u) : '?';
    }
    out[BL6_COLS] = '\0';
}

/* Build a multi-cluster FAT32 image with 300 .UZE files + 1 deleted 0xE5 slot at root[0]:
 *   LBA 0:      VBR (spc=4 sectors/cluster = 2 KiB, rsvd=1, nfats=2, fat_sz=4, root_clus=2)
 *   LBA 1..4:   FAT1, LBA 5..8: FAT2, LBA 9: data_lba (cluster 2)
 *   Clusters 2..6 (5 clusters = 20 sectors = 320 dir slots): FAT32 root directory!
 *     Slot 0:       0xE5 deleted slot (to also prove multi-sector dedup!)
 *     Slots 1..300: 300 .UZE files at clusters 10..309 (LBA 41..1240), where:
 *       Slot 281 (index 280, on Page 2!) = UZWB0001.UZE ("UzeNetWhiteBoard", size=1024)
 *       Slot 251 (index 250, on Page 2!) = R250.UZE     ("Game 250", size=1024)
 *       All other slots                  = R000.UZE..   ("Game 000".., size=1024) */
static uint8_t *build_fat32_300_roms(size_t *out_sectors, uint32_t *out_first_rom_lba)
{
    const uint32_t spc = 4u;
    const uint32_t fat_lba = 1u;
    const uint32_t fat_sz = 4u;
    const uint32_t data_lba = fat_lba + 2u * fat_sz; /* 9 */
    const uint32_t total_clusters = 420u;
    *out_sectors = (size_t)(data_lba + total_clusters * spc);
    *out_first_rom_lba = data_lba + (10u - 2u) * spc; /* cluster 10 = LBA 41 */

    uint8_t *img = (uint8_t *)calloc(*out_sectors, 512u);
    assert(img != NULL);

    /* VBR at LBA 0 */
    wr16(img + 11u, 512u);
    img[13] = (uint8_t)spc;
    wr16(img + 14u, (uint16_t)fat_lba);
    img[16] = 2u;
    wr16(img + 17u, 0u);
    wr16(img + 22u, 0u);
    wr32(img + 36u, fat_sz);
    wr32(img + 44u, 2u); /* root_clus = 2 */
    wr16(img + 510u, 0xAA55u);

    /* FAT1 & FAT2: root dir chain 2 -> 3 -> 4 -> 5 -> 6 -> EOF, plus clusters 10..309 -> EOF */
    for (uint32_t f = 0u; f < 2u; ++f) {
        uint8_t *fat = img + (size_t)(fat_lba + f * fat_sz) * 512u;
        wr32(fat + 0u, 0x0FFFFFF8u);
        wr32(fat + 4u, 0x0FFFFFFFu);
        for (uint32_t c = 2u; c <= 5u; ++c) wr32(fat + c * 4u, c + 1u);
        wr32(fat + 6u * 4u, 0x0FFFFFFFu);
        for (uint32_t c = 10u; c < 310u; ++c) wr32(fat + c * 4u, 0x0FFFFFFFu);
    }

    /* Root dir starts at cluster 2 (LBA 9); slot 0 = deleted 0xE5 */
    uint8_t *root = img + (size_t)data_lba * 512u;
    root[0] = 0xE5u;

    for (uint32_t i = 0u; i < 300u; ++i) {
        uint32_t clus = 10u + i;
        uint8_t *ent = root + (size_t)(i + 1u) * 32u;
        char fn[12];
        char title[32];
        if (i == 280u) {
            memcpy(fn, "UZWB0001UZE", 11u);
            snprintf(title, sizeof(title), "UzeNetWhiteBoard");
        } else {
            snprintf(fn, sizeof(fn), "R%03u    UZE", (unsigned)i);
            snprintf(title, sizeof(title), "Game %03u", (unsigned)i);
        }
        memcpy(ent, fn, 11u);
        ent[11] = 0x20u;
        wr16(ent + 20u, (uint16_t)(clus >> 16));
        wr16(ent + 26u, (uint16_t)(clus & 0xFFFFu));
        wr32(ent + 28u, 1024u);

        uint8_t *hdr = img + (size_t)(data_lba + (clus - 2u) * spc) * 512u;
        memcpy(hdr, "UZEBOX", 6u);
        wr32(hdr + 8u, 16384u); /* 16K prog_size */
        wr16(hdr + 12u, 2026u);
        memcpy(hdr + 14u, title, strlen(title));
        memcpy(hdr + 46u, "UzeNet Dev", 10u);
        if (i == 0u || i == 280u) {
            hdr[0x4Eu] = 0xFFu; /* Non-blank 16x16 icon */
        }
    }
    return img;
}

int main(void)
{
    /* Verify exact compact struct sizes & page capacity */
    assert(sizeof(UnBoot6RomEntry) == 20u);
    assert(sizeof(UnBoot6VisMeta) == 40u);
    assert(BL6_MAX_ROMS == 160u);

    CompactEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = build_fat32_300_roms(&env.sd_sectors, &env.sd_read_data_lba_min);

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = c_tx; io.set_baud = c_baud; io.on_release = c_rel;
    io.http_get_range = c_http;
    io.ctx = &env;

    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;

    /* 1. Boot scan: reads ONLY FAT dir sectors + 1 LOAD_ICON for sel_idx=0 (NOT 300 headers!) */
    send_tick(&env, 0u);
    assert(env.host.phase == BL6_PHASE_UI);
    assert(env.host.sd_total_roms == 300u);
    assert(env.host.rom_count == 160u);
    assert(env.host.sd_page_start == 0u);
    assert(env.sd_data_reads == 1u); /* ONLY sel_idx=0 header read at boot! */

    char row2[39], row3[39], row17[39];
    vram_row_text(&env.host, 2u, row2);
    vram_row_text(&env.host, 3u, row3);
    vram_row_text(&env.host, 17u, row17);
    assert(strstr(row2, "Game 000") != NULL); /* sel_idx=0 pretty title immediately! */
    assert(strstr(row3, "R001") != NULL);     /* row 1 starts with 8.3 stem before lazy load */
    assert(strstr(row17, "1/300 [ALL] STD") != NULL);
    assert(env.host.ui_ctrl[BL6_CTRL_ICON_Y] == 144u);

    /* 2. Idle ticks finish initial RAM font upload, then lazily populate rows 1..14
     *    pretty .UZE titles via LOAD_VIS_META and stop at exact 15 data reads! */
    for (int t = 0; t < 24; ++t) send_tick(&env, 0u);
    vram_row_text(&env.host, 3u, row3);
    assert(strstr(row3, "Game 001") != NULL);
    char row16[39];
    vram_row_text(&env.host, 16u, row16);
    assert(strstr(row16, "Game 014") != NULL);
    assert(env.sd_data_reads == 15u); /* Exact 15 visible headers loaded, zero extra! */

    /* 3. Seamless multi-page scrolling: Page 1 (#160) -> DOWN -> Page 2 (#161) -> UP -> Page 1 (#160) */
    env.host.sel_idx = 159u;
    send_tick(&env, BL6_BTN_DOWN);
    assert(env.host.phase == BL6_PHASE_UI);
    assert(env.host.sd_page_start == 160u);
    assert(env.host.rom_count == 140u);
    assert(env.host.sel_idx == 0u);
    vram_row_text(&env.host, 17u, row17);
    assert(strstr(row17, "161/300 [ALL] STD") != NULL);

    /* Release button, then press UP from Page 2 row 0 -> reloads Page 1 at last row (#160)! */
    send_tick(&env, 0u);
    send_tick(&env, BL6_BTN_UP);
    assert(env.host.sd_page_start == 0u);
    assert(env.host.rom_count == 160u);
    assert(env.host.sel_idx == 159u);
    vram_row_text(&env.host, 17u, row17);
    assert(strstr(row17, "160/300 [ALL] STD") != NULL);

    /* Wrap UP from Page 1 row 0 -> lands on Page 2 last row (#300)! */
    env.host.sel_idx = 0u;
    send_tick(&env, 0u);
    send_tick(&env, BL6_BTN_UP);
    assert(env.host.sd_page_start == 160u);
    assert(env.host.sel_idx == 139u);
    vram_row_text(&env.host, 17u, row17);
    assert(strstr(row17, "300/300 [ALL] STD") != NULL);

    /* Return to Page 1 (sd_page_start == 0) via DOWN wrap */
    send_tick(&env, 0u);
    send_tick(&env, BL6_BTN_DOWN);
    assert(env.host.sd_page_start == 0u && env.host.sel_idx == 0u);

    /* 4. Full-root [NET] reconcile while standing on Page 1:
     *    - UZWB0001.UZE (slot #280 on Page 2, matching size 1024) -> OK (0xFE)!
     *    - R250.UZE     (slot #250 on Page 2, size 2048 != 1024)  -> UPD (0xFE)!
     *    - NEWGAME1.UZE (absent)                                  -> NEW (0xFF)! */
    uint8_t cat[BL6_RUCAT3_HEADER_LEN + 3u * BL6_RUCAT3_RECORD_LEN];
    memset(cat, 0, sizeof(cat));
    memcpy(cat, BL6_RUCAT3_MAGIC, 8u);
    wr16(cat + 8u, 3u);
    uint8_t *c0 = cat + BL6_RUCAT3_HEADER_LEN;
    memcpy(c0, "UZWB0001", 8u); wr32(c0 + 16u, 1024u);
    memcpy(c0 + 22u, "UZWB0001.UZE", 12u); memcpy(c0 + 35u, "UzeNetWhiteBoard", 16u);
    uint8_t *c1 = c0 + BL6_RUCAT3_RECORD_LEN;
    memcpy(c1, "R2500001", 8u); wr32(c1 + 16u, 2048u);
    memcpy(c1 + 22u, "R250.UZE", 8u); memcpy(c1 + 35u, "Game 250", 8u);
    uint8_t *c2 = c1 + BL6_RUCAT3_RECORD_LEN;
    memcpy(c2, "NEWGAME1", 8u); wr32(c2 + 16u, 1024u);
    memcpy(c2 + 22u, "NEWGAME1.UZE", 12u); memcpy(c2 + 35u, "Brand New Game", 14u);

    assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 3);
    assert(env.host.net_reconcile_pending == 1u);
    /* Switch to [NET] and pump 1 tick -> triggers BL6_PHASE_SCAN_NET_RECONCILE across all 5 root clusters! */
    env.host.view_mode = BL6_VIEW_ONLINE;
    send_tick(&env, 0u);
    assert(env.host.net_reconcile_pending == 0u);
    assert(env.host.online[0].local_idx == BL6_LOCAL_IDX_OTHER_PAGE && env.host.online[0].update_avail == 0u);
    assert(env.host.online[1].local_idx == BL6_LOCAL_IDX_OTHER_PAGE && env.host.online[1].update_avail == 1u);
    assert(env.host.online[2].local_idx == 0xFFu && env.host.online[2].update_avail == 0u);

    vram_row_text(&env.host, 2u, row2);
    vram_row_text(&env.host, 3u, row3);
    char row4[39];
    vram_row_text(&env.host, 4u, row4);
    assert(strstr(row2, "UzeNetWhiteBoard") != NULL && strstr(row2, "OK ") != NULL);
    assert(strstr(row3, "Game 250") != NULL && strstr(row3, "UPD") != NULL);
    assert(strstr(row4, "Brand New Game") != NULL && strstr(row4, "NEW") != NULL);

    /* 5. X:SAVE on UZWB0001.UZE (at root slot 281 on Page 2, with 0xE5 deleted slot at root[0]!):
     *    must update slot 281 in place, leave root[0] == 0xE5, free old cluster 290, and stay OK! */
    uint8_t dl_uze[1024];
    memset(dl_uze, 0x33u, sizeof(dl_uze));
    memcpy(dl_uze, "UZEBOX", 6u);
    wr32(dl_uze + 8u, 512u);
    memcpy(dl_uze + 14u, "UzeNetWhiteBoard", 16u);
    env.http_file = dl_uze;
    env.http_file_size = sizeof(dl_uze);

    assert(un_boot6_start_online_download(&env.host, 0u, true, false));
    for (int t = 0; t < 10 && (env.host.phase != BL6_PHASE_UI || env.host.net_reconcile_pending); ++t) {
        send_tick(&env, 0u);
    }
    assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
    assert(env.host.sd_total_roms == 300u); /* Zero duplicate created! */
    uint8_t *root = env.sd_img + 9u * 512u;
    assert(root[0] == 0xE5u);
    uint8_t *slot281 = root + 281u * 32u;
    assert(memcmp(slot281, "UZWB0001UZE", 11u) == 0);
    uint32_t new_clus = (uint32_t)rd16(slot281 + 26u) | ((uint32_t)rd16(slot281 + 20u) << 16);
    assert(new_clus == 7u); /* First free cluster after root chain 2..6 */
    /* Old cluster 290 (10 + 280) freed in FAT1! */
    assert((rd32(env.sd_img + 1u * 512u + 290u * 4u) & 0x0FFFFFFFu) == 0u);
    /* Still reconciled as OK across all pages! */
    assert(env.host.online[0].local_idx == BL6_LOCAL_IDX_OTHER_PAGE && env.host.online[0].update_avail == 0u);

    /* =====================================================================
     * 6. SPI-RAM-Integral BL6 Verification:
     *    (a) Non-destructive 128 KiB probe + 64 KiB alias reject + BJOK readback
     *    (b) Warm-boot SPI RAM .UZE + icon cache (0 SD reads!) + OP_SPIRAM_BLIT
     *    (c) Automatic cache invalidation on SD VBR swap
     *    (d) Atomic Download -> SPI RAM -> CRC-32 abort (flash untouched!) & commit via OP_FLASH_SPIRAM
     *    (e) Hands-free POST /bl -> BJMB v1 @ 0x1A000 (bit-exact with bj_mailbox.h)
     * ===================================================================== */
    io.lan_poll = c_lan_poll;
    io.lan_read = c_lan_read;
    io.lan_finish = c_lan_finish;

    /* 6a. 64 KiB aliased chip must be rejected (spiram_ok == 0) */
    env.avr_extra_flags = BL6_FLAG_SPIRAM;
    env.spiram_alias_64k = 1u;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    send_tick(&env, 0u);
    assert(env.host.spiram_probed == 1u && env.host.spiram_ok == 0u);

    /* 6b. Real 128 KiB SPI RAM: non-destructive probe preserves probe bytes + reads BJOK @ 0x1A000 */
    env.spiram_alias_64k = 0u;
    memset(env.spiram, 0, sizeof(env.spiram));
    env.spiram[BL6_SPIRAM_PROBE_LO] = 0x37u;
    env.spiram[BL6_SPIRAM_PROBE_HI] = 0xC2u;
    uint8_t bjok[16];
    memset(bjok, 0, sizeof(bjok));
    memcpy(bjok, "BJOK", 4u);
    bjok[4] = 1u; bjok[5] = 0u;
    wr16(bjok + 6u, 0x6000u);
    wr32(bjok + 8u, 0xCAFEBABEu);
    wr32(bjok + 12u, un_boot6_crc32_update(0xFFFFFFFFu, bjok, 12u) ^ 0xFFFFFFFFu);
    memcpy(env.spiram + BL6_SPIRAM_BJMB_BASE, bjok, 16u);

    env.sd_data_reads = 0u;
    env.spiram_blit_count = 0u;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    send_tick(&env, 0u);
    assert(env.host.spiram_ok == 1u);
    assert(env.spiram[BL6_SPIRAM_PROBE_LO] == 0x37u && env.spiram[BL6_SPIRAM_PROBE_HI] == 0xC2u);
    assert(env.host.bjmb_status == 1u);
    assert(env.host.sp_cache_misses == 1u && env.host.sp_cache_hits == 0u);
    /* Populate all 15 visible rows into SPI RAM cache (and verify OP_SPIRAM_BLIT for icon_buf!) */
    for (int t = 0; t < 40; ++t) send_tick(&env, 0u);
    assert(env.host.sp_cache_misses == 15u);
    assert(env.sd_data_reads == 15u);
    assert(env.spiram_blit_count >= 1u);
    assert(env.sram[BL6_ADDR_ICON_BUF] == 0xFFu); /* Blitted straight from SPI RAM! */

    /* 6c. Simulated AVR reset -> warm boot hits SPI RAM cache with ZERO SD .UZE header reads! */
    env.sd_data_reads = 0u;
    env.spiram_blit_count = 0u;
    memset(env.sram, 0, sizeof(env.sram));
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    send_tick(&env, 0u);
    for (int t = 0; t < 40; ++t) send_tick(&env, 0u);
    assert(env.host.spiram_ok == 1u);
    assert(env.sd_data_reads == 0u); /* ZERO SD data reads on warm boot! */
    assert(env.host.sp_cache_hits >= 15u && env.host.sp_cache_misses == 0u);
    assert(env.spiram_blit_count >= 1u);
    assert(env.sram[BL6_ADDR_ICON_BUF] == 0xFFu);
    vram_row_text(&env.host, 2u, row2);
    vram_row_text(&env.host, 16u, row16);
    assert(strstr(row2, "Game 000") != NULL && strstr(row16, "Game 014") != NULL);

    /* 6d. Mutate SD VBR (card swap) -> O(1) vbr_fp16 invalidates warm-boot cache cleanly! */
    env.sd_img[3] ^= 0x55u;
    env.sd_data_reads = 0u;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    send_tick(&env, 0u);
    assert(env.host.sp_cache_hits == 0u && env.host.sp_cache_misses == 1u && env.sd_data_reads == 1u);
    env.sd_img[3] ^= 0x55u;

    /* 6e. Hands-free POST /bl -> stages 4,096 B AVR bootloader + signed BJMB v1 @ 0x1A000 */
    uint8_t fake_bl[4096];
    for (size_t i = 0; i < sizeof(fake_bl); ++i) fake_bl[i] = (uint8_t)((i * 29u + 7u) & 0xFFu);
    fake_bl[2] = 0xB0u; fake_bl[3] = 0x07u; fake_bl[4] = 0x10u; fake_bl[5] = 0xADu;
    fake_bl[6] = 0x60u; fake_bl[7] = 0x00u;
    uint32_t bl_crc = un_boot6_crc32_update(0xFFFFFFFFu, fake_bl, sizeof(fake_bl)) ^ 0xFFFFFFFFu;

    env.host.lan_push = 1u;
    memset(&env.pending_lan, 0, sizeof(env.pending_lan));
    env.pending_lan.size = 4096u;
    env.pending_lan.crc32 = bl_crc;
    env.pending_lan.no_boot = 1u;
    env.pending_lan.is_bl_update = 1u;
    env.has_lan_req = 1u;
    env.lan_data = fake_bl;
    env.lan_size = sizeof(fake_bl);
    env.lan_finished = 0u;
    env.lan_ok = 0u;
    for (int t = 0; t < 10 && !env.lan_finished; ++t) send_tick(&env, 0u);
    assert(env.lan_finished == 1u && env.lan_ok == 1u);
    assert(env.host.bjmb_status == 3u);
    const uint8_t *mb = env.spiram + BL6_SPIRAM_BJMB_BASE;
    assert(memcmp(mb, "BJMB", 4u) == 0 && mb[4] == 1u && mb[5] == 0x05u);
    assert(rd16(mb + 6u) == 4096u);
    assert(rd32(mb + 8u) == bl_crc && rd32(mb + 12u) == ~bl_crc);
    assert(rd32(mb + 28u) == (un_boot6_crc32_update(0xFFFFFFFFu, mb, 28u) ^ 0xFFFFFFFFu));
    assert(memcmp(mb + 32u, fake_bl, 4096u) == 0);

    /* 6f. Atomic Download -> SPI RAM -> CRC-32 mismatch aborts WITHOUT touching app_flash! */
    uint8_t atomic_uze[512u + 1024u];
    memset(atomic_uze, 0, sizeof(atomic_uze));
    memcpy(atomic_uze, "UZEBOX", 6u);
    wr32(atomic_uze + 8u, 1024u);
    for (size_t i = 0; i < 1024u; ++i) atomic_uze[512u + i] = (uint8_t)((i * 17u + 3u) & 0xFFu);
    uint32_t uze_crc = un_boot6_crc32_update(0xFFFFFFFFu, atomic_uze, sizeof(atomic_uze)) ^ 0xFFFFFFFFu;

    memset(env.app_flash, 0xCCu, sizeof(env.app_flash));
    env.flash_spiram_count = 0u;
    memset(&env.pending_lan, 0, sizeof(env.pending_lan));
    env.pending_lan.size = sizeof(atomic_uze);
    env.pending_lan.crc32 = uze_crc ^ 0x12345678u; /* Intentional bad CRC-32! */
    env.has_lan_req = 1u;
    env.lan_data = atomic_uze;
    env.lan_size = sizeof(atomic_uze);
    env.lan_finished = 0u; env.lan_ok = 0u;
    for (int t = 0; t < 10 && !env.lan_finished; ++t) send_tick(&env, 0u);
    assert(env.lan_finished == 1u && env.lan_ok == 0u);
    assert(env.flash_spiram_count == 0u);
    assert(env.app_flash[0] == 0xCCu && env.app_flash[1023] == 0xCCu); /* Flash 100% untouched! */

    /* 6g. Atomic Download -> SPI RAM -> valid CRC-32 -> OP_FLASH_SPIRAM -> OP_BOOT_APP! */
    env.pending_lan.crc32 = uze_crc;
    env.has_lan_req = 1u;
    env.lan_finished = 0u; env.lan_ok = 0u; env.released = 0u;
    for (int t = 0; t < 10 && !env.released; ++t) send_tick(&env, 0u);
    assert(env.lan_finished == 1u && env.lan_ok == 1u);
    assert(env.flash_spiram_count == 1u);
    assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_APP);
    assert(memcmp(env.app_flash, atomic_uze + 512u, 1024u) == 0);

    /* =====================================================================
     * 7. BL6_FLAG_FAST_SD Contiguous CMD25 Multi-Block SD Batching:
     *    (a) 70-sector (35,840 B) write across fragmented gap + 2 FAT32 sectors
     *        + mid-burst transient 0xFE retry -> exact FAT chain + byte match!
     *    (b) Mid-burst network drop -> clean bad-CRC Stop-Tran abort (0 desync)
     * ===================================================================== */
    env.avr_extra_flags = BL6_FLAG_SPIRAM | BL6_FLAG_FAST_SD;
    env.released = 0u;
    /* Reserve cluster 316 as occupied inside FAT sector 2 so the 70-sector (18-cluster, spc=4)
     * write MUST split across clusters 8..9 (FAT sec 0), 290 (FAT sec 2), 310..315 (24 secs!),
     * jump over 316, and continue into 317..324 (32-sector CMD25 burst!)! */
    wr32(env.sd_img + 1u * 512u + 316u * 4u, 0x0FFFFFFFu);
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    send_tick(&env, 0u);
    assert(env.host.phase == BL6_PHASE_UI);
    assert((env.host.avr_flags & BL6_FLAG_FAST_SD) != 0u);

    /* 7a. 70-sector LAN SD write (35,840 B, non-512-aligned 35,700 B tests partial tail too!) */
    uint8_t big_rom[35700];
    memset(big_rom, 0, sizeof(big_rom));
    memcpy(big_rom, "UZEBOX", 6u);
    wr32(big_rom + 8u, sizeof(big_rom) - 512u);
    memcpy(big_rom + 14u, "FastCMD25Test", 13u);
    for (size_t i = 512u; i < sizeof(big_rom); ++i) {
        big_rom[i] = (uint8_t)((i * 41u + (i >> 8) * 17u + 5u) & 0xFFu);
    }
    uint32_t big_crc = un_boot6_crc32_update(0xFFFFFFFFu, big_rom, sizeof(big_rom)) ^ 0xFFFFFFFFu;

    env.host.lan_push = 1u;
    memset(&env.pending_lan, 0, sizeof(env.pending_lan));
    env.pending_lan.size = sizeof(big_rom);
    env.pending_lan.crc32 = big_crc;
    env.pending_lan.no_boot = 1u;
    strcpy(env.pending_lan.save_name, "FAST25.UZE");
    env.has_lan_req = 1u;
    env.lan_data = big_rom;
    env.lan_size = sizeof(big_rom);
    env.lan_fail_after = 0u;
    env.lan_finished = 0u; env.lan_ok = 0u;
    env.sdw_cmd_count = 0u; env.sdw_max_burst = 0u;
    env.sdw_blk_seen = 0u; env.sdw_fail_once_at = 7u; /* Inject mid-burst 0xFE glitch at block 7! */
    for (int t = 0; t < 16 && (!env.lan_finished || env.host.phase != BL6_PHASE_UI); ++t) {
        send_tick(&env, 0u);
    }
    assert(env.lan_finished == 1u && env.lan_ok == 1u);
    assert(env.sdw_open_rem == 0u);
    assert(env.sdw_max_burst >= 16u); /* Proves multi-block CMD25 bursts actually fired! */
    assert(env.sdw_cmd_count < 25u);  /* Far fewer OP_SD_WRITE cmds than 70 sectors + FAT + dir! */

    /* Follow the committed FAT32 cluster chain for FAST25.UZE and verify every byte! */
    uint32_t f25_clus = 0u;
    uint32_t f25_size = 0u;
    for (uint32_t s = 0u; s < 5u * 16u * 4u; ++s) {
        const uint8_t *de = env.sd_img + 9u * 512u + s * 32u;
        if (memcmp(de, "FAST25  UZE", 11u) == 0) {
            f25_clus = (uint32_t)rd16(de + 26u) | ((uint32_t)rd16(de + 20u) << 16);
            f25_size = rd32(de + 28u);
            break;
        }
    }
    assert(f25_clus >= 2u && f25_size == sizeof(big_rom));
    uint32_t cur_c = f25_clus;
    size_t verified = 0u;
    uint32_t hops = 0u;
    while (verified < sizeof(big_rom)) {
        assert(cur_c >= 2u && cur_c < 0x0FFFFFF8u && cur_c != 316u && ++hops <= 100u);
        uint32_t lba = 9u + (cur_c - 2u) * 4u; /* data_lba=9, spc=4 */
        size_t chunk = sizeof(big_rom) - verified;
        if (chunk > 2048u) chunk = 2048u;
        assert(memcmp(env.sd_img + (size_t)lba * 512u, big_rom + verified, chunk) == 0);
        verified += chunk;
        cur_c = rd32(env.sd_img + 1u * 512u + cur_c * 4u) & 0x0FFFFFFFu;
    }
    assert(cur_c >= 0x0FFFFFF8u); /* Properly EOF-terminated! */

    /* 7b. Mid-burst network drop: fail lan_read after 2,048 B (4 blocks into a 32-sector CMD25 burst!) */
    memset(&env.pending_lan, 0, sizeof(env.pending_lan));
    env.pending_lan.size = sizeof(big_rom);
    env.pending_lan.crc32 = big_crc;
    env.pending_lan.no_boot = 1u;
    strcpy(env.pending_lan.save_name, "DROP25.UZE");
    env.has_lan_req = 1u;
    env.lan_fail_after = 2048u;
    env.lan_finished = 0u; env.lan_ok = 0u;
    env.sdw_aborts_seen = 0u;
    for (int t = 0; t < 10 && (!env.lan_finished || env.host.phase != BL6_PHASE_UI); ++t) {
        send_tick(&env, 0u);
    }
    assert(env.lan_finished == 1u && env.lan_ok == 0u);
    assert(env.sdw_open_rem == 0u && env.sdw_aborts_seen == 1u);
    assert(env.host.phase == BL6_PHASE_UI);
    /* Verify AVR stays 100% synchronized on subsequent UI frames! */
    send_tick(&env, 0u);
    assert(env.host.phase == BL6_PHASE_UI);

    /* =====================================================================
     * 8. SPI RAM Linear Name Table (0x1B100) + Instant 1-Shot Wrap-Around +
     *    "LAN CONTROL" Overlay:
     *    - Idle pre-warm populates off-screen ROMs into SPI RAM Name Table
     *    - Pressing UP at row 0 wraps to last ROM and loads ALL 15 rows in
     *      ONE SINGLE OP_SPIRAM_READ with ZERO SD reads and full game names!
     *    - LAN control notification draws boxed "LAN CONTROL" and auto-clears
     * ===================================================================== */
    /* Pump 90 idle ticks + 165 pre-warm ticks so entire 160-ROM page is in SPI RAM Name Table */
    for (int t = 0; t < 280; ++t) send_tick(&env, 0u);
    /* Verify last ROM on page (idx 159) is now known in SPI RAM Name Table! */
    assert((env.host.ntbl_known[159u >> 3] & (1u << (159u & 7u))) != 0u);

    /* Wrap around on a single-page 160-ROM SD card (row 0 -> UP -> row 159, scroll_top=145):
     * MUST load ALL 15 rows in ONE SINGLE 480 B OP_SPIRAM_READ with ZERO SD reads! */
    env.host.sd_total_roms = env.host.rom_count;
    env.host.sel_idx = 0u;
    env.host.scroll_top = 0u;
    env.sd_data_reads = 0u;
    uint32_t rd_before = env.spiram_rd_count;
    send_tick(&env, BL6_BTN_UP);
    assert(env.host.sel_idx == 159u && env.host.scroll_top == 145u);
    assert(env.sd_data_reads == 0u); /* ZERO SD reads on wrap-around! */
    assert(env.spiram_rd_count == rd_before + 1u); /* ONE single batch OP_SPIRAM_READ! */
    vram_row_text(&env.host, 2u, row2);
    vram_row_text(&env.host, 16u, row16);
    assert(strstr(row2, "Game ") != NULL && strstr(row16, "Game ") != NULL);

    /* Jump back to top via DOWN wrap (row 159 -> row 0): ALSO 0 SD reads + 1 batch read! */
    rd_before = env.spiram_rd_count;
    send_tick(&env, BL6_BTN_DOWN);
    assert(env.host.sel_idx == 0u && env.host.scroll_top == 0u);
    assert(env.sd_data_reads == 0u);
    assert(env.spiram_rd_count == rd_before + 1u);
    vram_row_text(&env.host, 2u, row2);
    vram_row_text(&env.host, 16u, row16);
    assert(strstr(row2, "FastCMD25Test") != NULL || strstr(row2, "Game ") != NULL);
    assert(strstr(row16, "Game ") != NULL);

    /* Verify "LAN CONTROL" boxed overlay appears on un_boot6_notify_lan_ctl and auto-clears */
    un_boot6_notify_lan_ctl(&env.host);
    send_tick(&env, 0u);
    char row19[39];
    vram_row_text(&env.host, 19u, row19);
    assert(strstr(row19, "LAN CONTROL") != NULL);
    for (int t = 0; t < 185; ++t) send_tick(&env, 0u);
    vram_row_text(&env.host, 19u, row19);
    assert(strstr(row19, "LAN CONTROL") == NULL);

    /* Verify nav_hold_mask clears when a Hyperkin Mouse frame follows a D-pad press */
    send_tick(&env, BL6_BTN_DOWN);
    assert(env.host.nav_hold_mask == BL6_BTN_DOWN);
    send_tick(&env, BL6_MOUSE_SIG_BIT);
    assert(env.host.nav_hold_mask == 0u);

    /* =====================================================================
     * 9. [NET] Header CRC32 Reconciliation (BL6_RUCAT_META_HDR_CRC) &
     *    Instant Local SD Boot on A:PLAY When OK (Zero HTTP Download):
     *    - Same-size padded ROMs with differing .UZE header CRC32 (@0x14E)
     *      flip from OK -> UPD via 1-sector/frame background verification.
     *    - Matching header CRC32 stays OK and A:PLAY on [NET] boots straight
     *      via BL6_OP_BOOT_SD with 0 HTTP requests (even if pressed before
     *      background verification completes!).
     * ===================================================================== */
    {
        /* Stamp distinct .UZE header CRC32s (@0x14E) into ROM 0 and ROM 1 on SD */
        uint32_t c0 = env.host.roms[0].cluster;
        uint32_t c1 = env.host.roms[1].cluster;
        uint32_t sz0 = env.host.roms[0].file_size;
        uint32_t sz1 = env.host.roms[1].file_size;
        uint32_t lba0 = 9u + (c0 - 2u) * 4u;
        uint32_t lba1 = 9u + (c1 - 2u) * 4u;
        wr32(env.sd_img + (size_t)lba0 * 512u + 0x14Eu, 0xBF2A1FBEu);
        wr32(env.sd_img + (size_t)lba1 * 512u + 0x14Eu, 0x11223344u);

        char fn0[13], fn1[13];
        /* Decode 8.3 names directly from roms[0..1].fn83 */
        for (int which = 0; which < 2; ++which) {
            const uint8_t *fn83 = env.host.roms[which].fn83;
            char *dst = (which == 0) ? fn0 : fn1;
            size_t o = 0;
            for (int i = 0; i < 8 && fn83[i] != ' '; ++i) dst[o++] = (char)fn83[i];
            dst[o++] = '.';
            for (int i = 8; i < 11 && fn83[i] != ' '; ++i) dst[o++] = (char)fn83[i];
            dst[o] = '\0';
        }

        uint8_t cat9[BL6_RUCAT3_HEADER_LEN + 2u * BL6_RUCAT3_RECORD_LEN];
        memset(cat9, 0, sizeof(cat9));
        memcpy(cat9, BL6_RUCAT3_MAGIC, 8u);
        wr16(cat9 + 8u, 2u);
        /* Entry 0: SAME file_size as SD roms[0], DIFFERENT header CRC -> must become UPD! */
        uint8_t *r0 = cat9 + BL6_RUCAT3_HEADER_LEN;
        memcpy(r0, "UNOS0002", 8u);
        wr32(r0 + 8u, 25u);
        wr32(r0 + 12u, 0x41A865E2u);
        wr32(r0 + 16u, sz0);
        r0[21] = BL6_RUCAT_META_VALID | BL6_RUCAT_META_HDR_CRC;
        memcpy(r0 + 22u, fn0, strlen(fn0));
        memcpy(r0 + 35u, "UzenetOS (UNOS)", 15u);
        /* Entry 1: SAME file_size AND SAME header CRC -> must stay OK and boot locally! */
        uint8_t *r1 = r0 + BL6_RUCAT3_RECORD_LEN;
        memcpy(r1, "GAME0002", 8u);
        wr32(r1 + 8u, 2u);
        wr32(r1 + 12u, 0x11223344u);
        wr32(r1 + 16u, sz1);
        r1[21] = BL6_RUCAT_META_VALID | BL6_RUCAT_META_HDR_CRC;
        memcpy(r1 + 22u, fn1, strlen(fn1));
        memcpy(r1 + 35u, "UpToDateGame", 12u);

        assert(un_boot6_parse_rucat3(&env.host, cat9, sizeof(cat9)) == 2);
        assert(env.host.online[0].local_idx == 0u && env.host.online[0].update_avail == 0u);
        assert(env.host.online[1].local_idx == 1u && env.host.online[1].update_avail == 0u);

        /* Switch to [NET] and let background CRC verification finish (2 matched entries) */
        env.host.view_mode = BL6_VIEW_ONLINE;
        env.host.online_sel_idx = 0u;
        for (int t = 0; t < 8; ++t) send_tick(&env, 0u);
        assert(env.host.online[0].update_avail == 1u);
        assert((env.host.roms[0].flags & BL6_RF_UPD) != 0u);
        assert(env.host.online[1].update_avail == 0u);
        assert((env.host.roms[1].flags & BL6_RF_UPD) == 0u);

        /* X:SAVE on an OK entry (entry 1) MUST still force an HTTP download (not local boot) */
        env.host.online_sel_idx = 1u;
        env.http_file = NULL; /* Fail immediately once download begins so we stay in UI */
        env.http_req_count = 0u;
        env.released = 0u;
        send_tick(&env, BL6_BTN_X);
        send_tick(&env, 0u);
        assert(env.http_req_count > 0u && env.released == 0u);
        for (int t = 0; t < 4 && env.host.phase != BL6_PHASE_UI; ++t) send_tick(&env, 0u);

        /* Press A on OK entry 1 BEFORE background CRC completes (reset net_crc_idx=0):
         * MUST do 1-frame SD header verify -> match -> instant BL6_OP_BOOT_SD with 0 HTTP calls! */
        env.host.net_crc_idx = 0u;
        env.host.online_sel_idx = 1u;
        env.http_req_count = 0u;
        env.released = 0u;
        env.boot_sd_cluster = 0u;
        send_tick(&env, BL6_BTN_A);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster == c1);
        assert(env.http_req_count == 0u);
    }

    free(env.sd_img);
    printf("PASS: test_boot6_compact (300 ROMs, 20 B/ROM x 160/page, lazy 15-row cache, multi-page scroll, full-root [NET] OK/UPD, FAT32 dedup, SPI RAM probe/warm-cache/blit/atomic-flash/BJMB, FAST_SD CMD25 multi-block + mid-burst retry + drop-abort, SPI RAM Name Table 1-shot wrap + LAN CONTROL + [NET] HDR_CRC & local A:PLAY boot; sizeof=%zu B)\n",
           sizeof(UnBoot6Host));
    return 0;
}
