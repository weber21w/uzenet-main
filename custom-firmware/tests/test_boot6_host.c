/*
 * Host & protocol test suite for UzeNet Bootloader 6 portable host (un_boot6_host.c).
 * Exercises handshake, RLE codec, CRC-16/XMODEM, FAT16/FAT32 .uze scanning over
 * OP_SD_READ, joypad & SNES mouse navigation, EEPROM toggle, direct 60 KiB
 * OP_FLASH_PAGE flashing, verified OP_SD_WRITE, and OP_BOOT_SD / OP_BOOT_APP release.
 */
#include "un_boot6_host.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    UnBoot6Host host;
    uint8_t sram[0x1100];
    uint8_t flash[61440];
    uint8_t eeprom[2048];
    uint8_t *sd_img;
    size_t   sd_sectors;
    uint32_t baud;
    uint8_t  released;
    uint8_t  release_reason;
    uint32_t boot_sd_cluster;
    uint8_t  boot_app_called;
    uint16_t flash_calls;
    uint16_t sd_write_calls;
    uint8_t  sd_write_fail_once;

    /* Simulated AVR RX parser state */
    uint8_t  tx_q[65536];
    size_t   tx_len;

    /* Source ROM image for direct flashing test */
    uint8_t  src_rom[61440];
    uint8_t  audio_rd_pair;
} SimEnv;

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static void sim_tx(void *ctx, const uint8_t *data, size_t len)
{
    SimEnv *e = (SimEnv *)ctx;
    assert(e->tx_len + len <= sizeof(e->tx_q));
    memcpy(e->tx_q + e->tx_len, data, len);
    e->tx_len += len;
}

static void sim_set_baud(void *ctx, uint32_t baud)
{
    SimEnv *e = (SimEnv *)ctx;
    e->baud = baud;
}

static void sim_on_release(void *ctx, uint8_t reason)
{
    SimEnv *e = (SimEnv *)ctx;
    e->released = 1u;
    e->release_reason = reason;
}

static size_t sim_rom_read(void *ctx, uint32_t offset, uint8_t *dst, size_t len)
{
    SimEnv *e = (SimEnv *)ctx;
    if (offset >= sizeof(e->src_rom)) {
        return 0;
    }
    size_t avail = sizeof(e->src_rom) - offset;
    size_t n = len < avail ? len : avail;
    memcpy(dst, e->src_rom + offset, n);
    return n;
}

/* Process all queued ESP -> AVR bytes as the AVR BL6-RPC slave would,
 * feeding replies back into un_boot6_feed until END_FRAME or release. */
static void sim_run_avr_burst(SimEnv *e)
{
    size_t guard = 0;
    while (e->tx_len > 0 && !e->released) {
        assert(++guard < 20000);
        uint8_t buf[65536];
        size_t len = e->tx_len;
        memcpy(buf, e->tx_q, len);
        e->tx_len = 0;

        size_t pos = 0;
        while (pos < len) {
            uint8_t op = buf[pos++];
            if (op == BL6_OP_END_FRAME) {
                return;
            } else if (op == BL6_OP_MEM_WRITE) {
                uint16_t addr = rd16(buf + pos); pos += 2;
                uint16_t n = rd16(buf + pos); pos += 2;
                assert(addr >= BL6_RAM_WRITE_LO && (uint32_t)addr + n <= BL6_RAM_WRITE_HI);
                memcpy(e->sram + addr, buf + pos, n);
                pos += n;
            } else if (op == BL6_OP_MEM_RLE) {
                uint16_t addr = rd16(buf + pos); pos += 2;
                uint16_t dst_len = rd16(buf + pos); pos += 2;
                assert(addr >= BL6_RAM_WRITE_LO && (uint32_t)addr + dst_len <= BL6_RAM_WRITE_HI);
                size_t wrote = 0;
                while (wrote < dst_len) {
                    uint8_t b = buf[pos++];
                    if (b & 0x80u) {
                        size_t cnt = (size_t)(b & 0x7Fu) + 2u;
                        uint8_t val = buf[pos++];
                        while (cnt-- && wrote < dst_len) {
                            e->sram[addr + wrote++] = val;
                        }
                    } else {
                        size_t cnt = (size_t)b + 1u;
                        while (cnt-- && wrote < dst_len) {
                            e->sram[addr + wrote++] = buf[pos++];
                        }
                    }
                }
            } else if (op == BL6_OP_SD_INIT) {
                uint8_t rsp[3] = { BL6_TICK_MAGIC, e->sd_img ? 0u : 1u, e->sd_img ? 3u : 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_SD_READ) {
                uint32_t lba = rd32(buf + pos); pos += 4;
                if (!e->sd_img || lba >= e->sd_sectors) {
                    uint8_t rsp[2] = { BL6_TICK_MAGIC, 2u };
                    un_boot6_feed(&e->host, rsp, sizeof(rsp));
                } else {
                    const uint8_t *sec = e->sd_img + (size_t)lba * 512u;
                    uint16_t crc = un_boot6_crc16(0u, sec, 512u);
                    uint8_t rsp[516];
                    rsp[0] = BL6_TICK_MAGIC;
                    rsp[1] = 0u;
                    memcpy(rsp + 2, sec, 512u);
                    wr16(rsp + 514, crc);
                    un_boot6_feed(&e->host, rsp, sizeof(rsp));
                }
            } else if (op == BL6_OP_SD_WRITE) {
                uint32_t lba = rd32(buf + pos); pos += 4;
                uint8_t cnt = buf[pos++];
                for (uint8_t s = 0; s < cnt; ++s) {
                    /* Ensure current sector data is already in buf or fetch next tx_q chunk */
                    if (pos + 514u > len) {
                        assert(e->tx_len >= 514u);
                        memcpy(buf + len, e->tx_q, e->tx_len);
                        len += e->tx_len;
                        e->tx_len = 0;
                    }
                    const uint8_t *sec = buf + pos; pos += 512u;
                    uint16_t rx_crc = rd16(buf + pos); pos += 2u;
                    uint16_t calc = un_boot6_crc16(0u, sec, 512u);
                    uint8_t rc = 0u;
                    if (rx_crc != calc) {
                        rc = 0xFEu;
                    } else if (e->sd_write_fail_once) {
                        e->sd_write_fail_once = 0u;
                        rc = 4u;
                    } else if (e->sd_img && lba + s < e->sd_sectors) {
                        memcpy(e->sd_img + (size_t)(lba + s) * 512u, sec, 512u);
                        e->sd_write_calls++;
                    } else {
                        rc = 2u;
                    }
                    uint8_t rsp[2] = { BL6_TICK_MAGIC, rc };
                    un_boot6_feed(&e->host, rsp, sizeof(rsp));
                    if (rc != 0u) {
                        break;
                    }
                }
            } else if (op == BL6_OP_FLASH_PAGE) {
                uint8_t page = buf[pos++];
                const uint8_t *pdata = buf + pos; pos += 256u;
                uint16_t rx_crc = rd16(buf + pos); pos += 2u;
                uint16_t calc = un_boot6_crc16(0u, pdata, 256u);
                uint8_t rc = 0u;
                if (page < BL6_MAX_FLASH_PAGES && rx_crc == calc) {
                    e->flash_calls++;
                    if (memcmp(e->flash + (size_t)page * 256u, pdata, 256u) == 0) {
                        rc = 3u;
                    } else {
                        memcpy(e->flash + (size_t)page * 256u, pdata, 256u);
                        rc = 1u;
                    }
                }
                uint8_t rsp[2] = { BL6_TICK_MAGIC, rc };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_EEPROM_RW) {
                uint8_t rw = buf[pos++];
                uint16_t addr = rd16(buf + pos); pos += 2;
                uint8_t val = buf[pos++];
                uint8_t rsp[3] = { BL6_TICK_MAGIC, 0u, 0u };
                if (addr >= sizeof(e->eeprom)) {
                    rsp[1] = 1u;
                } else {
                    if (rw == 1u) {
                        e->eeprom[addr] = val;
                    }
                    rsp[2] = e->eeprom[addr];
                }
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_BOOT_SD) {
                e->boot_sd_cluster = rd32(buf + pos); pos += 4;
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else if (op == BL6_OP_BOOT_APP) {
                e->boot_app_called = 1u;
                uint8_t rsp[2] = { BL6_TICK_MAGIC, 0u };
                un_boot6_feed(&e->host, rsp, sizeof(rsp));
            } else {
                fprintf(stderr, "unexpected opcode 0x%02X\n", op);
                abort();
            }
        }
    }
}

static void sim_send_tick(SimEnv *e, uint8_t flags, uint16_t joy, uint16_t ext)
{
    uint8_t tick[BL6_TICK_LEN];
    tick[0] = BL6_TICK_MAGIC;
    tick[1] = flags;
    wr16(tick + 2, joy);
    wr16(tick + 4, ext);
    tick[6] = e->audio_rd_pair;
    un_boot6_feed(&e->host, tick, sizeof(tick));
    sim_run_avr_burst(e);
    /* Simulate AVR consuming up to 126 pairs (252 samples) per frame */
    uint8_t wr = e->sram[BL6_ADDR_UI_CTRL + BL6_CTRL_AUDIO_WR_PAIR];
    uint8_t avail = (uint8_t)(wr - e->audio_rd_pair);
    uint8_t step = avail < 126u ? avail : 126u;
    e->audio_rd_pair = (uint8_t)(e->audio_rd_pair + step);
}

static void make_uze_header(uint8_t *sec, const char *name, const char *author,
                            uint16_t year, uint32_t prog_size, bool with_icon)
{
    memset(sec, 0, 512);
    memcpy(sec, "UZEBOX", 6);
    sec[6] = 1;
    wr32(sec + 8, prog_size);
    wr16(sec + 12, year);
    strncpy((char *)(sec + 14), name, 32);
    strncpy((char *)(sec + 46), author, 32);
    if (with_icon) {
        for (size_t i = 0; i < 256; ++i) {
            sec[0x4E + i] = (uint8_t)(i + 1u);
        }
    }
}

/* Build a minimal FAT16 SD card image with MBR -> VBR at LBA 1 -> 2 .UZE files */
static uint8_t *build_fat16_image(size_t *out_sectors)
{
    const size_t nsec = 64;
    uint8_t *img = (uint8_t *)calloc(nsec, 512);
    assert(img != NULL);

    /* LBA 0: MBR with partition 1 at LBA 1 */
    wr32(img + 446 + 8, 1u);
    wr32(img + 446 + 12, (uint32_t)(nsec - 1));
    wr16(img + 510, 0xAA55u);

    /* LBA 1: FAT16 VBR: rsvd=1, nfats=1, fatsz=1, root_ents=16 (1 sector), spc=2 */
    /* fat_lba = 2, root_lba = 3, data_lba = 4 */
    uint8_t *vbr = img + 512;
    wr16(vbr + 11, 512u);
    vbr[13] = 2u;  /* sec_per_clus */
    wr16(vbr + 14, 1u);
    vbr[16] = 1u;
    wr16(vbr + 17, 16u);
    wr16(vbr + 22, 1u);
    wr16(vbr + 510, 0xAA55u);

    /* LBA 3: Root directory with 2 .UZE entries + 1 non-UZE entry */
    uint8_t *root = img + 3 * 512;
    memcpy(root + 0, "README  TXT", 11);
    root[11] = 0x20;
    wr16(root + 26, 2u);

    memcpy(root + 32, "RADIO   UZE", 11);
    root[32 + 11] = 0x20;
    wr16(root + 32 + 26, 3u); /* cluster 3 -> LBA 4 + (3-2)*2 = 6 */

    memcpy(root + 64, "BILLIARDUZE", 11);
    root[64 + 11] = 0x20;
    wr16(root + 64 + 26, 5u); /* cluster 5 -> LBA 4 + (5-2)*2 = 10 */

    make_uze_header(img + 6 * 512, "UzeNet Radio", "Lee Weber", 2026, 58368u, true);
    make_uze_header(img + 10 * 512, "3D Billiards", "Lee Weber", 2026, 60416u, false);

    *out_sectors = nsec;
    return img;
}

/* Build a minimal superfloppy FAT32 SD image (VBR at LBA 0) with 1 .UZE file */
static uint8_t *build_fat32_image(size_t *out_sectors)
{
    const size_t nsec = 32;
    uint8_t *img = (uint8_t *)calloc(nsec, 512);
    assert(img != NULL);

    /* LBA 0: FAT32 VBR: rsvd=2, nfats=1, fatsz32=2, root_clus=2, spc=1 -> data_lba=4 */
    wr16(img + 11, 512u);
    img[13] = 1u;
    wr16(img + 14, 2u);
    img[16] = 1u;
    wr16(img + 17, 0u);
    wr16(img + 22, 0u);
    wr32(img + 36, 2u);
    wr32(img + 44, 2u);
    wr16(img + 510, 0xAA55u);

    /* Cluster 2 (LBA 4): root dir */
    uint8_t *root = img + 4 * 512;
    memcpy(root, "UN_TOOL UZE", 11);
    root[11] = 0x20;
    wr16(root + 26, 3u); /* cluster 3 -> LBA 5 */
    make_uze_header(img + 5 * 512, "UzeNet Tool", "Uzebox", 2026, 32768u, false);

    *out_sectors = nsec;
    return img;
}

static void test_crc16_and_rle(void)
{
    const uint8_t tv[] = "123456789";
    assert(un_boot6_crc16(0u, tv, 9u) == 0x31C3u);

    /* RLE round-trip on representative 45x24 VRAM */
    uint8_t vram[BL6_VRAM_SIZE];
    memset(vram, 0, sizeof(vram));
    memcpy(vram + 1, "UZENET", 6);
    for (size_t i = 45; i < 90; ++i) vram[i] = BL6_GLYPH_BOX_H;
    for (size_t i = 200; i < 260; ++i) vram[i] = (uint8_t)(i & 0x7Fu);

    uint8_t enc[BL6_VRAM_SIZE + 64];
    uint8_t dec[BL6_VRAM_SIZE];
    size_t elen = un_boot6_rle_encode(vram, sizeof(vram), enc, sizeof(enc));
    assert(elen > 0 && elen < 160u); /* Expect strong compression on UI screen */
    size_t dlen = un_boot6_rle_decode(enc, elen, dec, sizeof(dec));
    assert(dlen == sizeof(vram));
    assert(memcmp(vram, dec, sizeof(vram)) == 0);
}

static void test_fat16_ui_navigation_and_boot_sd(void)
{
    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = build_fat16_image(&env.sd_sectors);
    env.eeprom[BL6_EEPROM_BOOT_ADDR] = 1u;

    UnBoot6Io io = { sim_tx, sim_set_baud, sim_on_release, sim_rom_read, NULL, NULL, NULL, NULL, &env };
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

    /* Send noisy prefix then 1B 'B' 'L' '6' probe */
    const uint8_t probe[] = { 'A', 'T', 0x1B, 'X', 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    assert(env.tx_len == 4u);
    assert(env.tx_q[0] == 0x1B && env.tx_q[1] == 'U' && env.tx_q[2] == 'N' && env.tx_q[3] == 0u);
    assert(env.baud == BL6_BAUD_1790K);
    env.tx_len = 0;

    /* First TICK triggers SD_INIT -> MBR -> VBR -> ROOT -> UZE headers -> sort -> EEPROM -> UI render */
    sim_send_tick(&env, 0u, 0u, 0u);
    assert(env.host.phase == BL6_PHASE_UI);
    assert(env.host.rom_count == 2u);
    /* Alphabetical sort places "3D Billiards" before "UzeNet Radio" */
    assert(strcmp(env.host.roms[0].name, "3D Billiards") == 0);
    assert(strcmp(env.host.roms[1].name, "UzeNet Radio") == 0);
    assert(env.host.roms[0].has_icon == 0u);
    assert(env.host.roms[1].has_icon == 1u);
    assert(env.host.boot_pref_val == 1u);
    /* Initial selection (3D Billiards) has no icon; highlight at row 2 (y=16) */
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_HL_LINE] == 16u);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_ICON_Y] == 0xFFu);

    /* Verify 15.18 kHz 8-bit PCM boot chime was streamed into audio_buf (0x0800..0x09FF) */
    uint8_t wr_after_boot = env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_AUDIO_WR_PAIR];
    assert(wr_after_boot > 0u);
    bool non_center = false;
    for (size_t i = 0; i < (size_t)wr_after_boot * 2u && i < BL6_AUDIO_BUF_SIZE; ++i) {
        if (env.sram[BL6_ADDR_AUDIO_BUF + i] != 0x80u) {
            non_center = true;
            break;
        }
    }
    assert(non_center);

    /* Press SELECT -> toggles EEPROM[0x16] from 1 to 0 */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
    assert(env.eeprom[BL6_EEPROM_BOOT_ADDR] == 0u);
    assert(env.host.boot_pref_val == 0u);

    /* Release buttons, then press DOWN -> selects UzeNet Radio (row 3 -> hl_line=24) & dynamically loads 16x16 icon! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
    assert(env.host.sel_idx == 1u);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_HL_LINE] == 24u);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_ICON_Y] == 144u);
    assert(env.sram[BL6_ADDR_ICON_BUF + 0] == 1u);
    assert(env.sram[BL6_ADDR_ICON_BUF + 255] == 0u);

    /* Press START -> launches UzeNet Radio (cluster 3) via OP_BOOT_SD and releases host */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_START, 0u);
    assert(env.released == 1u);
    assert(env.release_reason == BL6_RELEASE_BOOT_SD);
    assert(env.boot_sd_cluster == 3u);
    assert(env.baud == BL6_BAUD_PROBE);

    free(env.sd_img);
}

static void test_fat32_and_snes_mouse(void)
{
    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = build_fat32_image(&env.sd_sectors);

    UnBoot6Io io = { sim_tx, sim_set_baud, sim_on_release, sim_rom_read, NULL, NULL, NULL, NULL, &env };
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_3580K);

    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    assert(env.baud == BL6_BAUD_3580K);
    env.tx_len = 0;

    sim_send_tick(&env, 0u, 0u, 0u);
    assert(env.host.is_fat32 == 1u);
    assert(env.host.rom_count == 1u);
    assert(strcmp(env.host.roms[0].name, "UzeNet Tool") == 0);

    /* Move SNES mouse: dy = -80 (sign bit 15 set -> 0x8050), dx = +20 (0x0014) */
    uint16_t ext = (uint16_t)((0x80u | 80u) << 8) | 20u;
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, ext);
    assert(env.host.mouse_active == 1u);
    assert(env.host.mouse_y == 16); /* 96 - 80 = 16 -> row 2 */
    assert(env.host.mouse_x == 155);

    /* Right-click boots currently flashed app via OP_BOOT_APP */
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_R, 0u);
    assert(env.boot_app_called == 1u);
    assert(env.released == 1u);
    assert(env.release_reason == BL6_RELEASE_BOOT_APP);
    assert(env.baud == BL6_BAUD_PROBE);

    free(env.sd_img);
}

static void test_direct_flash_60k_and_sd_write(void)
{
    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = build_fat16_image(&env.sd_sectors);

    /* Prepare 60 KiB ROM where first 100 pages already match flash (tests rc=3 skip) */
    for (size_t i = 0; i < sizeof(env.src_rom); ++i) {
        env.src_rom[i] = (uint8_t)((i * 37u + 13u) & 0xFFu);
    }
    memcpy(env.flash, env.src_rom, 100u * 256u);

    UnBoot6Io io = { sim_tx, sim_set_baud, sim_on_release, sim_rom_read, NULL, NULL, NULL, NULL, &env };
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_895K);
    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    assert(env.baud == BL6_BAUD_895K);
    env.tx_len = 0;

    /* Reject oversized (> 60 KiB) ROM request to protect bootloader */
    assert(!un_boot6_start_flash_rom(&env.host, 61441u));
    assert(!un_boot6_start_flash_rom(&env.host, 0u));

    /* First verify multi-sector OP_SD_WRITE (2 sectors to LBA 20..21) */
    uint8_t wbuf[1024];
    for (size_t i = 0; i < sizeof(wbuf); ++i) {
        wbuf[i] = (uint8_t)((i ^ 0x5Au) & 0xFFu);
    }
    assert(un_boot6_start_sd_write(&env.host, 20u, wbuf, 2u));
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.host.sdw_done == 1u && env.host.sdw_status == 0u);
    assert(env.sd_write_calls == 2u);
    assert(memcmp(env.sd_img + 20u * 512u, wbuf, 1024u) == 0);

    /* Now flash full 61,440-byte (240 pages) ROM via OP_FLASH_PAGE */
    assert(un_boot6_start_flash_rom(&env.host, 61440u));
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.flash_calls == 240u);
    assert(env.host.flash_unchanged == 100u);
    assert(env.host.flash_written == 140u);
    assert(env.host.flash_err == 0u);
    assert(memcmp(env.flash, env.src_rom, sizeof(env.src_rom)) == 0);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_PROGRESS_PX] == 228u);
    assert(env.boot_app_called == 1u);
    assert(env.released == 1u);
    assert(env.baud == BL6_BAUD_PROBE);

    free(env.sd_img);
}

typedef struct {
    SimEnv  *env;
    uint8_t  catalog[10 + 4 * 64];
    size_t   catalog_len;
    uint8_t  rom_a[2048]; /* 512B hdr + 1536B code */
    uint8_t  rom_b[2048];
    uint32_t crc_a;
    uint32_t crc_b;
    uint8_t  corrupt_byte;

    /* Tunnel 5 mock queue */
    uint8_t  t5_q[128][128];
    size_t   t5_q_len[128];
    size_t   t5_head;
    size_t   t5_tail;
} NetMock;

static void t5_push(NetMock *m, const uint8_t *msg, size_t len)
{
    assert(m->t5_tail < 128u && len <= 128u);
    memcpy(m->t5_q[m->t5_tail], msg, len);
    m->t5_q_len[m->t5_tail] = len;
    m->t5_tail++;
}

static int mock_http_get(void *ctx, const char *path, uint32_t offset,
                         uint8_t *dst, size_t len, uint32_t *out_total)
{
    NetMock *m = (NetMock *)ctx;
    const uint8_t *src = NULL;
    size_t slen = 0u;
    if (strcmp(path, "catalog.rum") == 0) {
        src = m->catalog;
        slen = m->catalog_len;
    } else if (strcmp(path, "NETGAME.UZE") == 0) {
        src = m->rom_a;
        slen = sizeof(m->rom_a);
    } else if (strcmp(path, "RADIO.UZE") == 0) {
        src = m->rom_b;
        slen = sizeof(m->rom_b);
    } else {
        return -1;
    }
    if (out_total) {
        *out_total = (uint32_t)slen;
    }
    if (offset >= slen) {
        return 0;
    }
    size_t avail = slen - offset;
    size_t take = len < avail ? len : avail;
    memcpy(dst, src + offset, take);
    if (m->corrupt_byte && strcmp(path, "NETGAME.UZE") == 0 && offset == 512u && take > 0u) {
        dst[0] ^= 0xFFu;
    }
    return (int)take;
}

static int mock_t5_send(void *ctx, const uint8_t *payload, size_t len)
{
    NetMock *m = (NetMock *)ctx;
    if (len == 1u && payload[0] == BL6_T5_CMD_CATALOG) {
        /* Emit 1 MSG_ENTRY ('E') for NETGAME.UZE + MSG_LIST_END ('L') */
        uint8_t msg[96];
        size_t p = 0u;
        const char *fn = "NETGAME.UZE";
        const char *lbl = "Tunnel5 Game";
        msg[p++] = BL6_T5_MSG_ENTRY;
        msg[p++] = 0u; msg[p++] = 0u;
        msg[p++] = 0x01u;
        memcpy(msg + p, "T5GAME01", 8u); p += 8u;
        wr32(msg + p, 7u); p += 4u;
        wr32(msg + p, (uint32_t)sizeof(m->rom_a)); p += 4u;
        wr32(msg + p, m->crc_a); p += 4u;
        msg[p++] = (uint8_t)strlen(fn);
        msg[p++] = (uint8_t)strlen(lbl);
        memcpy(msg + p, fn, strlen(fn)); p += strlen(fn);
        memcpy(msg + p, lbl, strlen(lbl)); p += strlen(lbl);
        t5_push(m, msg, p);
        uint8_t end[3] = { BL6_T5_MSG_LIST_END, 1u, 0u };
        t5_push(m, end, sizeof(end));
        return 1;
    }
    if (len == 25u && payload[0] == BL6_T5_CMD_GET) {
        uint32_t off = rd32(payload + 13u);
        uint32_t win = rd32(payload + 17u);
        uint32_t end = off + win;
        if (end > sizeof(m->rom_a)) end = (uint32_t)sizeof(m->rom_a);
        while (off < end) {
            uint8_t chunk = (uint8_t)((end - off) > 64u ? 64u : (end - off));
            uint8_t msg[6u + 64u];
            msg[0] = BL6_T5_MSG_DATA;
            wr32(msg + 1u, off);
            msg[5] = chunk;
            memcpy(msg + 6u, m->rom_a + off, chunk);
            t5_push(m, msg, 6u + chunk);
            off += chunk;
        }
        if (off == sizeof(m->rom_a)) {
            uint8_t done[9];
            done[0] = BL6_T5_MSG_DONE;
            wr32(done + 1u, (uint32_t)sizeof(m->rom_a));
            wr32(done + 5u, m->crc_a);
            t5_push(m, done, sizeof(done));
        } else {
            uint8_t wmsg[5] = { BL6_T5_MSG_WINDOW };
            wr32(wmsg + 1u, off);
            t5_push(m, wmsg, sizeof(wmsg));
        }
        return 25;
    }
    return -1;
}

static int mock_t5_recv(void *ctx, uint8_t *dst, size_t cap)
{
    NetMock *m = (NetMock *)ctx;
    if (m->t5_head >= m->t5_tail) {
        return 0;
    }
    size_t n = m->t5_q_len[m->t5_head];
    assert(n <= cap);
    memcpy(dst, m->t5_q[m->t5_head], n);
    m->t5_head++;
    return (int)n;
}

static void init_net_mock(NetMock *m, SimEnv *env)
{
    memset(m, 0, sizeof(*m));
    m->env = env;
    make_uze_header(m->rom_a, "Net Direct Game", "UzeNet", 2026, 1536u, false);
    for (size_t i = 0; i < 1536u; ++i) {
        m->rom_a[512u + i] = (uint8_t)((i * 17u + 5u) & 0xFFu);
    }
    m->crc_a = un_boot6_crc32_update(0xFFFFFFFFu, m->rom_a, sizeof(m->rom_a)) ^ 0xFFFFFFFFu;

    make_uze_header(m->rom_b, "UzeNet Radio", "Lee Weber", 2026, 1536u, true);
    for (size_t i = 0; i < 1536u; ++i) {
        m->rom_b[512u + i] = (uint8_t)((i * 29u + 11u) & 0xFFu);
    }
    m->crc_b = un_boot6_crc32_update(0xFFFFFFFFu, m->rom_b, sizeof(m->rom_b)) ^ 0xFFFFFFFFu;

    /* Build RUCAT3 binary catalog with 2 entries: NETGAME.UZE (NEW) and RADIO.UZE (UPD) */
    memcpy(m->catalog, BL6_RUCAT3_MAGIC, 8u);
    wr16(m->catalog + 8u, 2u);
    uint8_t *r0 = m->catalog + 10u;
    memcpy(r0, "NETGAME1", 8u);
    wr32(r0 + 8u, 4u);
    wr32(r0 + 12u, m->crc_a);
    wr32(r0 + 16u, (uint32_t)sizeof(m->rom_a));
    r0[20] = 5u;
    memcpy(r0 + 22u, "NETGAME.UZE", 11u);
    memcpy(r0 + 35u, "Net Direct Game", 15u);

    uint8_t *r1 = m->catalog + 10u + 64u;
    memcpy(r1, "UNRADIO1", 8u);
    wr32(r1 + 8u, 9u);
    wr32(r1 + 12u, m->crc_b);
    wr32(r1 + 16u, (uint32_t)sizeof(m->rom_b));
    r1[20] = 5u;
    memcpy(r1 + 22u, "RADIO.UZE", 9u);
    memcpy(r1 + 35u, "UzeNet Radio", 12u);
    m->catalog_len = 10u + 2u * 64u;
}

static void net_sim_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((NetMock *)ctx)->env, d, n); }
static void net_sim_baud(void *ctx, uint32_t b) { sim_set_baud(((NetMock *)ctx)->env, b); }
static void net_sim_rel(void *ctx, uint8_t r) { sim_on_release(((NetMock *)ctx)->env, r); }

static void test_online_rucat3_and_tunnel5(void)
{
    /* Verify standard IEEE CRC-32 test vector ("123456789" -> 0xCBF43926) */
    const uint8_t tv[9] = { '1','2','3','4','5','6','7','8','9' };
    assert((un_boot6_crc32_update(0xFFFFFFFFu, tv, 9u) ^ 0xFFFFFFFFu) == 0xCBF43926u);

    /* Part A: RUCAT3 HTTPS — catalog sync, [UPD] detection, CRC32 reject, NEW SD install, Auto-Update */
    {
        SimEnv env;
        NetMock nm;
        memset(&env, 0, sizeof(env));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        wr32(env.sd_img + 3u * 512u + 32u + 28u, 1024u); /* Old RADIO.UZE size -> triggers UPD */
        wr16(env.sd_img + 2u * 512u + 0u, 0xFFF8u);
        wr16(env.sd_img + 2u * 512u + 2u, 0xFFFFu);
        wr16(env.sd_img + 2u * 512u + 4u, 0xFFFFu);
        wr16(env.sd_img + 2u * 512u + 6u, 0xFFFFu);
        wr16(env.sd_img + 2u * 512u + 10u, 0xFFFFu);
        init_net_mock(&nm, &env);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = net_sim_tx;
        io.set_baud = net_sim_baud;
        io.on_release = net_sim_rel;
        io.http_get_range = mock_http_get;
        io.ctx = &nm;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        env.host.auto_update = 1u;

        const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;

        /* First TICK scans SD + auto-syncs RUCAT3 catalog */
        sim_send_tick(&env, 0u, 0u, 0u);
        assert(env.host.online_synced == 1u);
        assert(env.host.online_source == BL6_NET_SRC_RUCAT3);
        assert(env.host.online_count == 2u);
        /* NETGAME.UZE is online-only (NEW); RADIO.UZE is matched & outdated (UPD) */
        assert(env.host.online[0].local_idx == 0xFFu);
        assert(env.host.online[1].local_idx == 1u && env.host.online[1].update_avail == 1u);
        assert(env.host.roms[1].update_avail == 1u);

        /* Switch to ONLINE view via RIGHT -> corrupt byte -> START direct flash must ABORT on CRC32! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_RIGHT, 0u);
        assert(env.host.view_mode == BL6_VIEW_ONLINE);
        nm.corrupt_byte = 1u;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_START, 0u);
        assert(env.host.net_dl_err == 1u && env.released == 0u && env.boot_app_called == 0u);
        nm.corrupt_byte = 0u;

        /* Press X in ONLINE view -> downloads & installs brand-new NETGAME.UZE onto FAT16 SD! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_X, 0u);
        assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
        /* Rescan must now see 3 ROMs on SD including "Net Direct Game"! */
        assert(env.host.rom_count == 3u);
        assert(env.host.online[0].local_idx != 0xFFu);

        /* Switch back to SD view via LEFT, select outdated UzeNet Radio, press START -> auto-update & boot! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_LEFT, 0u);
        assert(env.host.view_mode == BL6_VIEW_SD);
        /* Alphabetical order: 0="3D Billiards", 1="Net Direct Game", 2="UzeNet Radio" */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        assert(strcmp(env.host.roms[env.host.sel_idx].name, "UzeNet Radio") == 0);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_START, 0u);
        assert(env.host.net_dl_ok == 1u);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster == 3u);
        /* Verify RADIO.UZE payload on SD was actually updated in-place! */
        assert(memcmp(env.sd_img + 6u * 512u, nm.rom_b, 1024u) == 0);
        free(env.sd_img);
    }

    /* Part B: Room Tunnel 5 (uzenet-roms) — CMD_CATALOG -> MSG_ENTRY -> CMD_GET -> Direct OP_FLASH_PAGE + BOOT_APP! */
    {
        SimEnv env;
        NetMock nm;
        memset(&env, 0, sizeof(env));
        init_net_mock(&nm, &env);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = net_sim_tx;
        io.set_baud = net_sim_baud;
        io.on_release = net_sim_rel;
        io.tunnel5_send = mock_t5_send;
        io.tunnel5_recv = mock_t5_recv;
        io.ctx = &nm;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

        const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;

        /* Even with NO SD card (sd_img == NULL), Tunnel 5 catalog syncs & direct-flashes! */
        sim_send_tick(&env, 0u, 0u, 0u);
        assert(env.host.online_synced == 1u);
        assert(env.host.online_source == BL6_NET_SRC_TUNNEL5);
        assert(env.host.online_count == 1u);
        assert(strcmp(env.host.online[0].title, "Tunnel5 Game") == 0);

        /* Switch to ONLINE view & press START -> streams via Tunnel 5 CMD_GET -> OP_FLASH_PAGE -> OP_BOOT_APP! */
        sim_send_tick(&env, 0u, BL6_BTN_RIGHT, 0u);
        sim_send_tick(&env, 0u, 0u, 0u);
        sim_send_tick(&env, 0u, BL6_BTN_START, 0u);
        assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
        assert(env.flash_calls == 6u); /* 1536 / 256 = 6 flash pages */
        assert(memcmp(env.flash, nm.rom_a + 512u, 1536u) == 0);
        assert(env.boot_app_called == 1u && env.released == 1u);
        assert(env.baud == BL6_BAUD_PROBE);
    }
}

int main(void)
{
    test_crc16_and_rle();
    test_fat16_ui_navigation_and_boot_sd();
    test_fat32_and_snes_mouse();
    test_direct_flash_60k_and_sd_write();
    test_online_rucat3_and_tunnel5();
    printf("PASS: un_boot6_host (CRC16/CRC32, RLE, handshake, FAT16/FAT32, 15.18kHz PCM, RUCAT3 HTTPS, Room Tunnel 5, auto-update, SD install, direct flash; sizeof=%zu B)\n",
           sizeof(UnBoot6Host));
    return 0;
}
