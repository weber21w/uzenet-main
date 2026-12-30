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
    uint8_t  sd_init_fail_once;
    uint8_t  flash_fail_count;
    size_t   max_burst_bytes;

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
        if (len > e->max_burst_bytes) {
            e->max_burst_bytes = len;
        }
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
                uint8_t fail = (e->sd_img == NULL);
                if (!fail && e->sd_init_fail_once) {
                    e->sd_init_fail_once = 0u;
                    fail = 1u;
                }
                uint8_t rsp[3] = { BL6_TICK_MAGIC, fail ? 1u : 0u, fail ? 0u : 3u };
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
                if (e->flash_fail_count > 0u) {
                    e->flash_fail_count--;
                    rc = 0u;
                } else if (page < BL6_MAX_FLASH_PAGES && rx_crc == calc) {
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
            } else if (op == BL6_OP_SET_BAUD) {
                uint8_t bcfg = buf[pos++];
                assert(bcfg <= BL6_BAUD_CFG_MAX);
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

static void sim_send_tick_kb(SimEnv *e, uint8_t flags, uint16_t joy, uint16_t ext, uint8_t kb_scan)
{
    uint8_t tick[BL6_TICK_LEN];
    tick[0] = BL6_TICK_MAGIC;
    tick[1] = flags;
    wr16(tick + 2, joy);
    wr16(tick + 4, ext);
    tick[6] = e->audio_rd_pair;
    tick[7] = kb_scan;
    un_boot6_feed(&e->host, tick, sizeof(tick));
    sim_run_avr_burst(e);
    /* Simulate AVR consuming up to 126 pairs (252 samples) per frame */
    uint8_t wr = e->sram[BL6_ADDR_UI_CTRL + BL6_CTRL_AUDIO_WR_PAIR];
    uint8_t avail = (uint8_t)(wr - e->audio_rd_pair);
    uint8_t step = avail < 126u ? avail : 126u;
    e->audio_rd_pair = (uint8_t)(e->audio_rd_pair + step);
}

static void sim_send_tick(SimEnv *e, uint8_t flags, uint16_t joy, uint16_t ext)
{
    sim_send_tick_kb(e, flags, joy, ext, 0u);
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

    UnBoot6Io io = { .tx = sim_tx, .set_baud = sim_set_baud, .on_release = sim_on_release, .rom_read = sim_rom_read, .ctx = &env };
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
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_ICON_Y] == BL6_CUR_HIDDEN);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_Y] == BL6_CUR_HIDDEN);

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

    /* Press SELECT -> opens Settings window, press A -> toggles Auto-Boot EEPROM[0x16] 1->0, press B -> closes Settings */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
    assert(env.host.view_mode == BL6_VIEW_SETTINGS);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_HL_LINE] == 24u); /* row 3 * 8 */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
    assert(env.eeprom[BL6_EEPROM_BOOT_ADDR] == 0u);
    assert(env.host.boot_pref_val == 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_B, 0u);
    assert(env.host.view_mode == BL6_VIEW_SD);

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

    UnBoot6Io io = { .tx = sim_tx, .set_baud = sim_set_baud, .on_release = sim_on_release, .rom_read = sim_rom_read, .ctx = &env };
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
    assert(env.host.mouse_x == 134); /* 114 + 20 = 134 */
    /* Verify 1-pixel-accurate RGB332 cursor sprite written to AVR cur_buf (0x0B00) & ui_ctrl */
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_Y] == 16u);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_COL_P1] == (uint8_t)(134u / 6u + 1u)); /* col 22 + 1 = 23 */
    /* sub_x = 134 - 22*6 = 2: row 0 tip (outline 0x00) at px 2; row 2 white fill (0xFF) at px 3 */
    assert(env.sram[BL6_ADDR_CUR_BUF + 0u * 18u + 2u] == 0x00u);
    assert(env.sram[BL6_ADDR_CUR_BUF + 2u * 18u + 2u] == 0x00u);
    assert(env.sram[BL6_ADDR_CUR_BUF + 2u * 18u + 3u] == 0xFFu);
    assert(env.sram[BL6_ADDR_CUR_BUF + 2u * 18u + 4u] == 0x00u);

    /* Right-click over ROM row 2 opens .UZE ROM INFO popup; second right-click closes it */
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_R, 0u);
    assert(env.host.view_mode == BL6_VIEW_ROM_INFO && env.released == 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_R, 0u);
    assert(env.host.view_mode == BL6_VIEW_SD && env.released == 0u);

    /* Move down to empty row 5 (dy = +24) and right-click -> boots currently flashed app via OP_BOOT_APP */
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, (uint16_t)(24u << 8));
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

    UnBoot6Io io = { .tx = sim_tx, .set_baud = sim_set_baud, .on_release = sim_on_release, .rom_read = sim_rom_read, .ctx = &env };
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
        /* Tick 1 enters BL6_VFLAG_BLANK_PROG cleanly; Tick 2 streams */
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.net_dl_err == 1u && env.released == 0u && env.boot_app_called == 0u);
        nm.corrupt_byte = 0u;

        /* Press X in ONLINE view -> downloads & installs brand-new NETGAME.UZE onto FAT16 SD! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_X, 0u);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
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
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.net_dl_ok == 1u);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster >= 2u && env.boot_sd_cluster != 3u);
        /* Verify RADIO.UZE was atomically updated to fresh clusters and old cluster 3 freed! */
        assert(rd16(env.sd_img + 1u * 512u + 3u * 2u) == 0u);
        assert(memcmp(env.sd_img + (4u + (env.boot_sd_cluster - 2u) * 2u) * 512u, nm.rom_b, 1024u) == 0);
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

        /* Switch to ONLINE view & press START -> Tick 1 enters blank-prog, Tick 2 streams! */
        sim_send_tick(&env, 0u, BL6_BTN_RIGHT, 0u);
        sim_send_tick(&env, 0u, 0u, 0u);
        sim_send_tick(&env, 0u, BL6_BTN_START, 0u);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
        sim_send_tick(&env, 0u, 0u, 0u);
        assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
        assert(env.flash_calls == 6u); /* 1536 / 256 = 6 flash pages */
        assert(memcmp(env.flash, nm.rom_a + 512u, 1536u) == 0);
        assert(env.boot_app_called == 1u && env.released == 1u);
        assert(env.baud == BL6_BAUD_PROBE);
    }
}

static void test_uzenet_theme_and_settings_window(void)
{
    /* Build FAT16 SD image containing a real 0xF600 (62,976 B) UZENET.UZE theme file!
     * spc=2 -> 123 sectors = 62 clusters (clusters 2..63 -> sectors 0..122, s121 in clus 62, s122 in clus 63).
     * This specifically exercises crossing a cluster boundary between theme sector 121 and 122! */
    const size_t nsec = 200;
    uint8_t *img = (uint8_t *)calloc(nsec, 512);
    assert(img != NULL);

    /* LBA 0: FAT16 VBR: rsvd=1, nfats=1, fatsz=1, root_ents=16 (1 sec), spc=2 -> fat=1, root=2, data=3 */
    wr16(img + 11, 512u);
    img[13] = 2u;
    wr16(img + 14, 1u);
    img[16] = 1u;
    wr16(img + 17, 16u);
    wr16(img + 22, 1u);
    wr16(img + 510, 0xAA55u);

    /* FAT16 chain for clusters 2..63 (with cluster 63 = EOF) */
    uint8_t *fat = img + 512;
    wr16(fat + 0, 0xFFF8u);
    wr16(fat + 2, 0xFFFFu);
    for (uint16_t c = 2u; c < 63u; ++c) {
        wr16(fat + (size_t)c * 2u, (uint16_t)(c + 1u));
    }
    wr16(fat + 63u * 2u, 0xFFFFu);

    /* Root dir at LBA 2: UZENET.UZE (size 0xF600, cluster 2) */
    uint8_t *root = img + 2u * 512u;
    memcpy(root, "UZENET  UZE", 11u);
    root[11] = 0x20u;
    wr16(root + 26u, 2u);
    wr32(root + 28u, 0xF600u);

    /* Sector 0 of UZENET.UZE (cluster 2 -> LBA 3): valid .UZE header */
    make_uze_header(img + 3u * 512u, "UzeNet Theme Ed", "Uzebox", 2026, 61440u, false);

    /* Sectors 121 and 122 of UZENET.UZE:
     * sector 121 = clus 2 + 60 = clus 62, offset 1 -> LBA 3 + (62-2)*2 + 1 = 124
     * sector 122 = clus 63, offset 0 -> LBA 3 + (63-2)*2 + 0 = 125 */
    uint8_t theme[1024];
    memset(theme, 0, sizeof(theme));
    for (uint8_t g = 0u; g < 95u; ++g) {
        for (uint8_t r = 0u; r < 8u; ++r) {
            theme[(size_t)g * 8u + r] = (uint8_t)(((g * 13u + r * 29u + 0x54u) & 0xFCu));
        }
    }
    for (uint8_t i = 0u; i < 16u; ++i) {
        theme[760u + i] = (uint8_t)(0xE0u - i * 4u); /* Custom FG palette */
        theme[776u + i] = (uint8_t)(0x04u + i * 2u); /* Custom BG palette */
    }
    for (uint16_t y = 0u; y < 192u; ++y) {
        theme[792u + y] = (uint8_t)(((y & 0x0Fu) << 4) | ((y >> 4) & 0x0Fu));
    }
    memcpy(img + 124u * 512u, theme, 512u);
    memcpy(img + 125u * 512u, theme + 512u, 512u);

    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = img;
    env.sd_sectors = nsec;

    UnBoot6Io io = { .tx = sim_tx, .set_baud = sim_set_baud, .on_release = sim_on_release, .rom_read = sim_rom_read, .ctx = &env };
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;

    /* Run 6 ticks so all 4 ram_font pages + theme + VRAM finish streaming */
    for (int t = 0; t < 6; ++t) {
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    }

    assert(env.host.sd_theme_found == 1u);
    assert(env.host.theme_preset == BL6_THEME_DEFAULT);
    /* Verify exact 1:1 UZENET.UZE glyph-major -> row-interleaved transpose in AVR ram_font! */
    for (uint8_t g = 0u; g < 95u; ++g) {
        for (uint8_t r = 0u; r < 8u; ++r) {
            assert(env.sram[BL6_ADDR_RAM_FONT + (size_t)r * 128u + g] == theme[(size_t)g * 8u + r]);
        }
    }
    /* Verify seamless 6x8 box-drawing glyphs (95..100) are preserved alongside custom UZENET.UZE font! */
    assert(env.sram[BL6_ADDR_RAM_FONT + 3u * 128u + BL6_GLYPH_BOX_H] == 0xFCu);
    assert(env.sram[BL6_ADDR_RAM_FONT + 7u * 128u + BL6_GLYPH_BOX_V] == 0x20u);
    /* Verify custom palette & 192-byte linecol in AVR SRAM */
    assert(memcmp(env.sram + BL6_ADDR_PAL_FG, theme + 760u, 16u) == 0);
    assert(memcmp(env.sram + BL6_ADDR_PAL_BG, theme + 776u, 16u) == 0);
    assert(memcmp(env.sram + BL6_ADDR_LINECOL, theme + 792u, 192u) == 0);

    /* Open Settings window via mouse click on [SET] tab (col 27 = x=162, y=4) */
    env.host.mouse_x = 162;
    env.host.mouse_y = 4;
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_L, 0u);
    assert(env.host.view_mode == BL6_VIEW_SETTINGS);
    /* Release mouse, click Theme row (row 5 -> y=42, x=60) -> switches UZENET.UZE -> UZENET BLUE -> CUEX BOOTLOADER! */
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    env.host.mouse_x = 60;
    env.host.mouse_y = 42;
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_L, 0u);
    assert(env.host.theme_preset == BL6_THEME_BLUE);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_L, 0u);
    assert(env.host.theme_preset == BL6_THEME_BOOTLOADER);
    for (int t = 0; t < 5; ++t) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    }
    assert(env.sram[BL6_ADDR_PAL_FG + 0] == 0xBFu); /* CUEX Bootloader warm cream fg[0] */

    /* Click UI Sound row (row 6 -> y=50) -> mutes SFX */
    env.host.mouse_y = 50;
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_L, 0u);
    assert(env.host.sfx_enabled == 0u);
    un_boot6_play_sfx(&env.host, BL6_SFX_CONFIRM);
    assert(env.host.audio_rem == 0u);

    /* Right-click closes Settings window back to SD view */
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_R, 0u);
    assert(env.host.view_mode == BL6_VIEW_SD && env.released == 0u);

    free(img);
}

typedef struct {
    SimEnv       *env;
    UnBoot6Prefs  saved;
    uint8_t       has_saved;
} PrefsEnv;

static void psim_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((PrefsEnv *)ctx)->env, d, n); }
static void psim_baud(void *ctx, uint32_t b) { sim_set_baud(((PrefsEnv *)ctx)->env, b); }
static void psim_rel(void *ctx, uint8_t r) { sim_on_release(((PrefsEnv *)ctx)->env, r); }
static bool psim_load(void *ctx, UnBoot6Prefs *out)
{
    PrefsEnv *pe = (PrefsEnv *)ctx;
    if (!pe->has_saved) return false;
    *out = pe->saved;
    return true;
}
static bool psim_save(void *ctx, const UnBoot6Prefs *in)
{
    PrefsEnv *pe = (PrefsEnv *)ctx;
    pe->saved = *in;
    pe->has_saved = 1u;
    return true;
}

static void test_bl5_parity_and_advanced_features(void)
{
    /* Build FAT16 image with:
     *  - _MACOS.UZE (macOS dotfile -> MUST be skipped!)
     *  - GAMES/ subdirectory (cluster 6 -> contains SUBGAME.UZE at cluster 7 + ".." entry)
     *  - HERO.UZE with 2-line BL5 description at 0x153..0x192! */
    const size_t nsec = 64;
    uint8_t *img = (uint8_t *)calloc(nsec, 512);
    assert(img != NULL);

    wr16(img + 11, 512u);
    img[13] = 2u;
    wr16(img + 14, 1u);
    img[16] = 1u;
    wr16(img + 17, 16u);
    wr16(img + 22, 1u);
    wr16(img + 510, 0xAA55u);

    uint8_t *fat = img + 512;
    wr16(fat + 0, 0xFFF8u);
    for (uint16_t c = 1u; c < 10u; ++c) wr16(fat + c * 2u, 0xFFFFu);

    /* Root dir @ LBA 2, data_lba = 3 (clus c -> LBA 3 + (c-2)*2) */
    uint8_t *root = img + 2u * 512u;
    memcpy(root + 0, "_MACOS  UZE", 11u);
    root[11] = 0x20u;
    wr16(root + 26u, 3u);

    memcpy(root + 32, "HERO    UZE", 11u);
    root[32 + 11] = 0x20u;
    wr16(root + 32 + 26u, 4u); /* LBA 7 */

    memcpy(root + 64, "GAMES      ", 11u);
    root[64 + 11] = 0x10u; /* Subdirectory */
    wr16(root + 64 + 26u, 6u); /* LBA 11 */

    uint8_t *hero = img + 7u * 512u;
    make_uze_header(hero, "Hero Quest", "UzeDev", 2026, 32768u, false);
    memcpy(hero + 0x153u, "Classic action adventure on", 27u);
    memcpy(hero + 0x173u, "Uzebox with BL5 description!", 28u);

    /* Subdirectory GAMES @ cluster 6 (LBA 11): ".", "..", "SUBGAME.UZE" (cluster 7 -> LBA 13) */
    uint8_t *sub = img + 11u * 512u;
    memcpy(sub + 0, ".          ", 11u); sub[11] = 0x10u; wr16(sub + 26u, 6u);
    memcpy(sub + 32, "..         ", 11u); sub[32 + 11] = 0x10u; wr16(sub + 32 + 26u, 0u);
    memcpy(sub + 64, "SUBGAME UZE", 11u); sub[64 + 11] = 0x20u; wr16(sub + 64 + 26u, 7u);
    make_uze_header(img + 13u * 512u, "Sub Folder Game", "UzeDev", 2026, 16384u, false);

    /* 1. Test SD hot-swap auto-retry: start with NO SD card, plug in, tick 60 frames -> auto-loads! */
    SimEnv env;
    PrefsEnv pe;
    memset(&env, 0, sizeof(env));
    memset(&pe, 0, sizeof(pe));
    pe.env = &env;

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = psim_tx;
    io.set_baud = psim_baud;
    io.on_release = psim_rel;
    io.load_prefs = psim_load;
    io.save_prefs = psim_save;
    io.ctx = &pe;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;

    sim_send_tick(&env, 0u, 0u, 0u);
    assert(env.host.sd_ok == 0u && env.host.rom_count == 0u);

    /* Insert SD card and advance 60 idle ticks -> automatic hot-swap detection! */
    env.sd_img = img;
    env.sd_sectors = nsec;
    for (int t = 0; t < 61; ++t) {
        sim_send_tick(&env, 0u, 0u, 0u);
    }
    assert(env.host.sd_ok == 1u);
    /* _MACOS.UZE filtered out -> only GAMES/ (idx 0, dir) and Hero Quest (idx 1) */
    assert(env.host.rom_count == 2u);
    assert(env.host.roms[0].is_dir == 1u && strcmp(env.host.roms[0].name, "GAMES") == 0);
    assert(env.host.roms[1].is_dir == 0u && strcmp(env.host.roms[1].name, "Hero Quest") == 0);

    /* 2. Press A on GAMES/ -> enters subdirectory and lists ".." + "Sub Folder Game", press B -> returns! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
    assert(env.host.dir_depth == 1u && env.host.rom_count == 2u);
    assert(strcmp(env.host.roms[0].name, "..") == 0 && strcmp(env.host.roms[1].name, "Sub Folder Game") == 0);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_B, 0u);
    assert(env.host.dir_depth == 0u && env.host.rom_count == 2u);

    /* 3. Move DOWN to Hero Quest -> verifies BL5 2-line description loaded into sel_desc1/sel_desc2! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
    assert(env.host.sel_idx == 1u);
    assert(strcmp(env.host.sel_desc1, "Classic action adventure on") == 0);
    assert(strcmp(env.host.sel_desc2, "Uzebox with BL5 description!") == 0);

    /* 4. Press X -> stars Hero Quest as favorite & persists prefs; press Y -> filters to [FAV]! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_X, 0u);
    assert(env.host.roms[1].is_fav == 1u && pe.has_saved == 1u && pe.saved.fav_count == 1u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_Y, 0u);
    assert(env.host.sd_filter == BL6_FILTER_FAV);

    /* 5. Open Settings -> toggle UI Audio (row 3: SFX ON -> OFF -> SFX ON) -> verify SFX streams! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
    for (int k = 0; k < 3; ++k) {
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
    }
    assert(env.host.settings_sel == 3u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u); /* SFX ON -> OFF */
    assert(env.host.sfx_mode == BL6_SFX_MODE_OFF);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    uint8_t wr0 = env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_AUDIO_WR_PAIR];
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u); /* OFF -> SFX ON (plays confirm SFX!) */
    assert(env.host.sfx_mode == BL6_SFX_MODE_SFX);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_AUDIO_WR_PAIR] != wr0);

    /* 6. Open Custom RGB Color Tweaker (settings_sel 4) -> adjust Text Red -> switches to CUSTOM & persists! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
    assert(env.host.settings_sel == 4u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
    assert(env.host.view_mode == BL6_VIEW_COLORS && env.host.theme_preset == BL6_THEME_CUSTOM);
    uint8_t fg_before = env.host.custom_fg;
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_LEFT, 0u);
    assert(env.host.custom_fg != fg_before && pe.saved.custom_fg == env.host.custom_fg);

    /* 7. Reboot host with saved prefs (also testing legacy sfx_mode=2 migration!) + auto_flash_single=1 */
    pe.saved.sfx_mode = 2u;
    pe.saved.auto_flash_single = 1u;
    memset(&env, 0, sizeof(env));
    env.sd_img = img;
    env.sd_sectors = nsec;
    pe.env = &env;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    assert(env.host.theme_preset == BL6_THEME_CUSTOM && env.host.sfx_mode == BL6_SFX_MODE_SFX);
    assert(env.host.auto_flash_single == 1u && env.host.fav_count == 1u);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    sim_send_tick(&env, 0u, 0u, 0u);
    /* Single bootable game HERO.UZE (cluster 4) must auto-flash & release! */
    assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD && env.boot_sd_cluster == 4u);

    free(img);
}

static void test_ps2_keyboard_navigation_and_jump(void)
{
    size_t nsec = 0;
    uint8_t *img = build_fat16_image(&nsec);
    /* Add a 3rd ROM ("Zelda", cluster 7 -> LBA 14) so sorted list is:
     * 0: 3D Billiards (cluster 5), 1: UzeNet Radio (cluster 3), 2: Zelda (cluster 7) */
    uint8_t *root = img + 3u * 512u;
    memcpy(root + 96, "ZELDA   UZE", 11);
    root[96 + 11] = 0x20;
    wr16(root + 96 + 26, 7u);
    wr32(root + 96 + 28, 2048u);
    make_uze_header(img + 14u * 512u, "Zelda", "Link", 2026, 1536u, false);

    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = img;
    env.sd_sectors = nsec;
    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = sim_tx;
    io.set_baud = sim_set_baud;
    io.on_release = sim_on_release;
    io.ctx = &env;

    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0u);
    assert(env.host.phase == BL6_PHASE_UI && env.host.rom_count == 3u && env.host.sel_idx == 0u);

    /* 1. Down Arrow (E0 72) moves selection 0 -> 1; release (E0 F0 72) does NOT move */
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0xE0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x72u);
    assert(env.host.sel_idx == 1u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0xE0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0xF0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x72u);
    assert(env.host.sel_idx == 1u);

    /* 2. Type 'Z' (0x1A) jumps straight to Zelda (idx 2), even while SNES mouse is active on P1! */
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE | BL6_FLAG_KBD, BL6_MOUSE_SIG_BIT, 0u, 0x1Au);
    assert(env.host.sel_idx == 2u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE | BL6_FLAG_KBD, BL6_MOUSE_SIG_BIT, 0u, 0xF0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE | BL6_FLAG_KBD, BL6_MOUSE_SIG_BIT, 0u, 0x1Au);

    /* 3. Home (E0 6C) -> idx 0, End (E0 69) -> idx 2 */
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0xE0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x6Cu);
    assert(env.host.sel_idx == 0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0xE0u);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x69u);
    assert(env.host.sel_idx == 2u);

    /* 4. F2 (0x06) opens Settings; Esc (0x76) closes Settings */
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x06u);
    assert(env.host.view_mode == BL6_VIEW_SETTINGS);
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x76u);
    assert(env.host.view_mode == BL6_VIEW_SD);

    /* 5. Enter (0x5A) boots selected ROM (Zelda, cluster 7) */
    sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x5Au);
    assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD && env.boot_sd_cluster == 7u);

    free(img);
}

typedef struct {
    SimEnv       *env;
    UnBoot6Prefs  prefs;
    uint8_t       has_prefs;
    uint8_t       save_count;
    uint8_t       lan_pending;
    UnBoot6LanReq lan_req;
    const uint8_t *lan_data;
    uint32_t      lan_size;
    uint8_t       lan_finished;
    uint8_t       lan_ok;
    uint16_t      lan_written;
    uint16_t      lan_unchanged;
    char          lan_err[64];
} ReturnLanEnv;

static void rlsim_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((ReturnLanEnv *)ctx)->env, d, n); }
static void rlsim_baud(void *ctx, uint32_t b) { sim_set_baud(((ReturnLanEnv *)ctx)->env, b); }
static void rlsim_rel(void *ctx, uint8_t r) { sim_on_release(((ReturnLanEnv *)ctx)->env, r); }
static bool rlsim_load(void *ctx, UnBoot6Prefs *out)
{
    ReturnLanEnv *e = (ReturnLanEnv *)ctx;
    if (!e->has_prefs) return false;
    *out = e->prefs;
    return true;
}
static bool rlsim_save(void *ctx, const UnBoot6Prefs *in)
{
    ReturnLanEnv *e = (ReturnLanEnv *)ctx;
    e->prefs = *in;
    e->has_prefs = 1u;
    e->save_count++;
    return true;
}
static bool rlsim_lan_poll(void *ctx, UnBoot6LanReq *out_req)
{
    ReturnLanEnv *e = (ReturnLanEnv *)ctx;
    if (!e->lan_pending) return false;
    e->lan_pending = 0u;
    *out_req = e->lan_req;
    return true;
}
static int rlsim_lan_read(void *ctx, uint32_t offset, uint8_t *dst, size_t len)
{
    ReturnLanEnv *e = (ReturnLanEnv *)ctx;
    if (!e->lan_data || offset >= e->lan_size) return -1;
    uint32_t rem = e->lan_size - offset;
    size_t n = rem < len ? (size_t)rem : len;
    memcpy(dst, e->lan_data + offset, n);
    return (int)n;
}
static void rlsim_lan_finish(void *ctx, bool ok, uint16_t written, uint16_t unchanged, const char *err)
{
    ReturnLanEnv *e = (ReturnLanEnv *)ctx;
    e->lan_finished = 1u;
    e->lan_ok = ok ? 1u : 0u;
    e->lan_written = written;
    e->lan_unchanged = unchanged;
    if (err) {
        snprintf(e->lan_err, sizeof(e->lan_err), "%s", err);
    } else {
        e->lan_err[0] = '\0';
    }
}

static void test_return_to_unos_hook(void)
{
    size_t nsec = 0;
    uint8_t *img = build_fat16_image(&nsec);
    /* Add UNOS.UZE at root entry 3, cluster 7 (LBA 14) */
    uint8_t *root = img + 3u * 512u;
    memcpy(root + 96, "UNOS    UZE", 11);
    root[96 + 11] = 0x20;
    wr16(root + 96 + 26, 7u);
    wr32(root + 96 + 28, 2048u);
    make_uze_header(img + 14u * 512u, "UzeNetOS", "Uzebox", 2026, 1536u, false);

    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* 1. One-shot return_rom="UNOS.UZE" with EEPROM[0x16]==2 -> restores EEPROM=1, clears return_rom, boots UNOS */
    {
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = img;
        env.sd_sectors = nsec;
        env.eeprom[BL6_EEPROM_BOOT_ADDR] = 2u;

        ReturnLanEnv rle;
        memset(&rle, 0, sizeof(rle));
        rle.env = &env;
        rle.has_prefs = 1u;
        rle.prefs.magic = BL6_PREFS_MAGIC;
        rle.prefs.version = BL6_PREFS_VERSION;
        rle.prefs.return_sticky = 0u;
        strcpy(rle.prefs.return_rom, "UNOS.UZE");

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = rlsim_tx;
        io.set_baud = rlsim_baud;
        io.on_release = rlsim_rel;
        io.load_prefs = rlsim_load;
        io.save_prefs = rlsim_save;
        io.ctx = &rle;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.released == 1u);
        assert(env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster == 7u);
        assert(env.eeprom[BL6_EEPROM_BOOT_ADDR] == 1u);
        assert(rle.prefs.return_rom[0] == '\0');
    }

    /* 2. Sticky return_rom="UNOS.UZE" -> boots UNOS and preserves return_rom in prefs */
    {
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = img;
        env.sd_sectors = nsec;
        env.eeprom[BL6_EEPROM_BOOT_ADDR] = 0u;

        ReturnLanEnv rle;
        memset(&rle, 0, sizeof(rle));
        rle.env = &env;
        rle.has_prefs = 1u;
        rle.prefs.magic = BL6_PREFS_MAGIC;
        rle.prefs.version = BL6_PREFS_VERSION;
        rle.prefs.return_sticky = 1u;
        strcpy(rle.prefs.return_rom, "UNOS.UZE");

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = rlsim_tx;
        io.set_baud = rlsim_baud;
        io.on_release = rlsim_rel;
        io.load_prefs = rlsim_load;
        io.save_prefs = rlsim_save;
        io.ctx = &rle;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.released == 1u && env.boot_sd_cluster == 7u);
        assert(strcmp(rle.prefs.return_rom, "UNOS.UZE") == 0);
        assert(rle.prefs.return_sticky == 1u);
    }

    /* 3. Escape hatch: holding SELECT (or pressing Esc 0x76) cancels sticky return and opens menu */
    for (int mode = 0; mode < 2; ++mode) {
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = img;
        env.sd_sectors = nsec;
        env.eeprom[BL6_EEPROM_BOOT_ADDR] = 2u;

        ReturnLanEnv rle;
        memset(&rle, 0, sizeof(rle));
        rle.env = &env;
        rle.has_prefs = 1u;
        rle.prefs.magic = BL6_PREFS_MAGIC;
        rle.prefs.version = BL6_PREFS_VERSION;
        rle.prefs.return_sticky = 1u;
        strcpy(rle.prefs.return_rom, "UNOS.UZE");

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = rlsim_tx;
        io.set_baud = rlsim_baud;
        io.on_release = rlsim_rel;
        io.load_prefs = rlsim_load;
        io.save_prefs = rlsim_save;
        io.ctx = &rle;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        if (mode == 0) {
            sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
        } else {
            sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_KBD, 0u, 0u, 0x76u);
        }
        assert(env.released == 0u);
        assert(env.host.phase == BL6_PHASE_UI);
        assert(env.eeprom[BL6_EEPROM_BOOT_ADDR] == 1u);
        assert(rle.prefs.return_rom[0] == '\0' && rle.prefs.return_sticky == 0u);
    }

    free(img);
}

static void test_lan_dev_push_direct_and_sd(void)
{
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* Build a valid 2560-byte test .UZE (512B header + 2048B = 8 AVR flash pages) */
    uint8_t rom[2560];
    memset(rom, 0x5Au, sizeof(rom));
    make_uze_header(rom, "LanTest", "Dev", 2026, 2048u, false);
    uint32_t rom_crc = un_boot6_crc32_update(0xFFFFFFFFu, rom, sizeof(rom)) ^ 0xFFFFFFFFu;

    /* 1. Direct flash push: ignored when LAN Push is OFF; flashes & boots once toggled ON */
    {
        size_t nsec = 0;
        uint8_t *img = build_fat16_image(&nsec);
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = img;
        env.sd_sectors = nsec;

        ReturnLanEnv rle;
        memset(&rle, 0, sizeof(rle));
        rle.env = &env;
        rle.lan_data = rom;
        rle.lan_size = sizeof(rom);
        rle.lan_pending = 1u;
        rle.lan_req.size = sizeof(rom);
        rle.lan_req.crc32 = rom_crc;
        strcpy(rle.lan_req.title, "LanTest");

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = rlsim_tx;
        io.set_baud = rlsim_baud;
        io.on_release = rlsim_rel;
        io.load_prefs = rlsim_load;
        io.save_prefs = rlsim_save;
        io.lan_poll = rlsim_lan_poll;
        io.lan_read = rlsim_lan_read;
        io.lan_finish = rlsim_lan_finish;
        io.ctx = &rle;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_set_lan_ip(&env.host, "192.168.1.42");
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_UI && env.host.lan_push == 0u);

        /* With LAN Push OFF, pending LAN request must NOT be polled */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(rle.lan_pending == 1u && env.released == 0u);

        /* Open Settings, navigate to item 6 (LAN Push), press A to turn ON */
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
        assert(env.host.view_mode == BL6_VIEW_SETTINGS);
        for (int i = 0; i < 6; ++i) {
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        }
        assert(env.host.settings_sel == 6u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
        /* Toggling ON accepts LAN request and enters blank-prog cleanly on tick 1, then flashes on tick 2! */
        assert(rle.prefs.lan_push == 1u);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
        assert(env.flash_calls == 0u);
        env.flash_fail_count = 2u; /* Verify automatic per-page retry (2 transient fails -> still succeeds!) */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(rle.lan_finished == 1u && rle.lan_ok == 1u);
        assert(rle.lan_written == 8u && rle.lan_unchanged == 0u);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_APP);
        assert(memcmp(env.flash, rom + 512u, 2048u) == 0);
        free(img);
    }

    /* 2. Save+Run LAN push (?f=DEVTEST.UZE) saves to SD FAT16 root and boots via OP_BOOT_SD */
    {
        size_t nsec = 0;
        uint8_t *img = build_fat16_image(&nsec);
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = img;
        env.sd_sectors = nsec;

        ReturnLanEnv rle;
        memset(&rle, 0, sizeof(rle));
        rle.env = &env;
        rle.has_prefs = 1u;
        rle.prefs.magic = BL6_PREFS_MAGIC;
        rle.prefs.version = BL6_PREFS_VERSION;
        rle.prefs.lan_push = 1u;
        rle.lan_data = rom;
        rle.lan_size = sizeof(rom);
        rle.lan_pending = 1u;
        rle.lan_req.size = sizeof(rom);
        rle.lan_req.crc32 = rom_crc;
        strcpy(rle.lan_req.save_name, "DEVTEST.UZE");
        strcpy(rle.lan_req.title, "LanTest");

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = rlsim_tx;
        io.set_baud = rlsim_baud;
        io.on_release = rlsim_rel;
        io.load_prefs = rlsim_load;
        io.save_prefs = rlsim_save;
        io.lan_poll = rlsim_lan_poll;
        io.lan_read = rlsim_lan_read;
        io.lan_finish = rlsim_lan_finish;
        io.ctx = &rle;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_UI && env.host.lan_push == 1u);

        /* Next UI tick enters blank-prog; following tick writes DEVTEST.UZE to SD and boots it! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(rle.lan_finished == 1u && rle.lan_ok == 1u);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster >= 2u);
        /* Verify DEVTEST.UZE root directory entry and file contents on SD image */
        const uint8_t *root = img + 3u * 512u;
        bool found = false;
        for (uint8_t i = 0; i < 16u; ++i) {
            if (memcmp(root + i * 32u, "DEVTEST UZE", 11u) == 0) {
                found = true;
                assert(rd32(root + i * 32u + 28u) == sizeof(rom));
                break;
            }
        }
        assert(found);
        free(img);
    }
}

static void test_eeprom_safe_delay_and_sd_crc_settings(void)
{
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };
    size_t nsec = 0;
    uint8_t *img = build_fat16_image(&nsec);

    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_img = img;
    env.sd_sectors = nsec;
    /* Blank EEPROM[0x17] = 0xFF -> defaults must be Safe Delay OFF, SD CRC ON */
    env.eeprom[BL6_EEPROM_FLAGS_ADDR] = 0xFFu;

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = sim_tx;
    io.set_baud = sim_set_baud;
    io.on_release = sim_on_release;
    io.ctx = &env;

    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.host.phase == BL6_PHASE_UI);
    assert(env.host.ee_flags == 0u);

    /* Open Settings, navigate to item 7 (Safe Delay) -> press A -> EEPROM[0x17] becomes 0xA1 */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
    assert(env.host.view_mode == BL6_VIEW_SETTINGS);
    for (int i = 0; i < 7; ++i) {
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
    }
    assert(env.host.settings_sel == 7u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
    assert(env.eeprom[BL6_EEPROM_FLAGS_ADDR] == (BL6_EEFLAG_MAGIC | BL6_EEFLAG_SAFE_DELAY));
    assert((env.host.ee_flags & BL6_EEFLAG_SAFE_DELAY) != 0u);
    assert((env.host.ee_flags & BL6_EEFLAG_NO_SD_CRC) == 0u);

    /* Down to item 8 (SD CRC) -> press A -> EEPROM[0x17] becomes 0xA3 and triggers SD_Init */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
    assert(env.host.settings_sel == 8u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
    assert(env.eeprom[BL6_EEPROM_FLAGS_ADDR] == (BL6_EEFLAG_MAGIC | BL6_EEFLAG_SAFE_DELAY | BL6_EEFLAG_NO_SD_CRC));
    assert((env.host.ee_flags & BL6_EEFLAG_NO_SD_CRC) != 0u);
    assert(env.host.view_mode == BL6_VIEW_SETTINGS && env.host.phase == BL6_PHASE_UI);

    free(img);
}

static void test_hw_99k_pacing_and_multifat32_sd_writer(void)
{
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* 1. 99.4k baud strict per-frame budget (<= 96 B/TICK) + audio gate + deferred HTTP sync */
    {
        size_t nsec = 0;
        uint8_t *img = build_fat16_image(&nsec);
        SimEnv env;
        NetMock nm;
        memset(&env, 0, sizeof(env));
        env.sd_img = img;
        env.sd_sectors = nsec;
        init_net_mock(&nm, &env);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = net_sim_tx;
        io.set_baud = net_sim_baud;
        io.on_release = net_sim_rel;
        io.http_get_range = mock_http_get;
        io.ctx = &nm;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_99K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        assert(env.baud == BL6_BAUD_99K);
        env.tx_len = 0;
        env.max_burst_bytes = 0;

        /* Cold boot must defer blocking HTTP sync on 99.4k ESP8266 link */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_UI);
        assert(env.host.online_synced == 0u);

        /* Drain all UI slices over 40 ticks: EVERY full-video frame must stay <= 96 B! */
        for (int f = 0; f < 40; ++f) {
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        }
        assert(env.max_burst_bytes <= 96u);
        assert(env.host.theme_sent == 1u && env.host.font_dirty == 0u &&
               env.host.vram_dirty == 0u && env.host.ctrl_dirty == 0u);
        /* Audio must be gated off at 99.4k baud */
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_AUDIO_WR_PAIR] == 0u);
        free(img);
    }

    /* 2. Multi-sector FAT32 SD writer:
     *    - 2 FAT copies (FAT1 @ LBA 2..5, FAT2 @ LBA 6..9), 4 sectors/FAT = 512 clusters
     *    - Root dir @ cluster 2 (spc=2 -> 2 sectors, LBA 10..11), sector 0 (16 slots) 100% FULL!
     *    - FAT sector 0 (clusters 2..127) 100% FULL!
     *    - Existing file OLDHIGH.UZE starts at cluster 135 (FAT sector 1!) with 1 cluster (1 KiB).
     *    Tests BOTH new file allocation in FAT sector 1+ (dir slot in root sector 1)
     *    AND overwriting+extending OLDHIGH.UZE above cluster 127 without OOB corruption! */
    {
        const size_t nsec = 600;
        uint8_t *img = (uint8_t *)calloc(nsec, 512u);
        assert(img != NULL);
        /* FAT32 VBR at LBA 0: rsvd=2, nfats=2, fatsz=4, spc=2, root_clus=2 -> data_lba=10 */
        wr16(img + 11, 512u);
        img[13] = 2u;
        wr16(img + 14, 2u);
        img[16] = 2u;
        wr32(img + 36, 4u);
        wr32(img + 44, 2u);
        wr16(img + 510, 0xAA55u);

        uint8_t *fat1 = img + 2u * 512u;
        uint8_t *fat2 = img + 6u * 512u;
        wr32(fat1 + 0u, 0x0FFFFFF8u);
        wr32(fat1 + 4u, 0x0FFFFFFFu);
        /* Mark ALL clusters 2..127 (entire FAT sector 0!) as allocated */
        for (uint32_t c = 2u; c < 128u; ++c) {
            wr32(fat1 + c * 4u, 0x0FFFFFFFu);
        }
        /* Mark clusters 128..135 occupied; 135 is OLDHIGH.UZE (1 cluster); leave 136..255 mostly occupied
         * except 255 and 256..260 so allocation ALSO crosses the FAT sector 1 -> sector 2 boundary! */
        for (uint32_t c = 128u; c <= 254u; ++c) {
            wr32(fat1 + c * 4u, 0x0FFFFFFFu);
        }
        memcpy(fat2, fat1, 4u * 512u);

        /* Fill ALL 16 slots of root dir sector 0 (LBA 10); slot 15 = OLDHIGH.UZE @ cluster 135 */
        uint8_t *rsec0 = img + 10u * 512u;
        for (uint8_t i = 0u; i < 15u; ++i) {
            memcpy(rsec0 + i * 32u, "DUMMY   TXT", 11u);
            rsec0[i * 32u + 5] = (uint8_t)('A' + i);
            rsec0[i * 32u + 11] = 0x20u;
            wr16(rsec0 + i * 32u + 26u, (uint16_t)(3u + i));
            wr32(rsec0 + i * 32u + 28u, 512u);
        }
        memcpy(rsec0 + 15u * 32u, "OLDHIGH UZE", 11u);
        rsec0[15u * 32u + 11] = 0x20u;
        wr16(rsec0 + 15u * 32u + 26u, 135u);
        wr32(rsec0 + 15u * 32u + 28u, 1024u);
        /* Put valid .UZE header at cluster 135 (LBA 10 + (135-2)*2 = 276) */
        make_uze_header(img + 276u * 512u, "OldHigh", "Dev", 2026, 512u, false);

        /* 3072-byte ROM = 3 clusters (crosses cluster 255 -> 256 across FAT sectors 1 & 2!) */
        uint8_t rom[3072];
        for (size_t i = 0; i < sizeof(rom); ++i) rom[i] = (uint8_t)((i * 37u + 9u) & 0xFFu);
        make_uze_header(rom, "CrossFat32", "Dev", 2026, 2560u, false);
        uint32_t rom_crc = un_boot6_crc32_update(0xFFFFFFFFu, rom, sizeof(rom)) ^ 0xFFFFFFFFu;

        /* 2a. Push brand-new NEWBIG.UZE -> must allocate clusters 255, 256, 257 & write root sector 1! */
        {
            SimEnv env;
            ReturnLanEnv rle;
            memset(&env, 0, sizeof(env));
            memset(&rle, 0, sizeof(rle));
            env.sd_img = img;
            env.sd_sectors = nsec;
            rle.env = &env;
            rle.has_prefs = 1u;
            rle.prefs.magic = BL6_PREFS_MAGIC;
            rle.prefs.version = BL6_PREFS_VERSION;
            rle.prefs.lan_push = 1u;
            rle.lan_data = rom;
            rle.lan_size = sizeof(rom);
            rle.lan_pending = 1u;
            rle.lan_req.size = sizeof(rom);
            rle.lan_req.crc32 = rom_crc;
            strcpy(rle.lan_req.save_name, "NEWBIG.UZE");

            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = rlsim_tx; io.set_baud = rlsim_baud; io.on_release = rlsim_rel;
            io.load_prefs = rlsim_load; io.save_prefs = rlsim_save;
            io.lan_poll = rlsim_lan_poll; io.lan_read = rlsim_lan_read; io.lan_finish = rlsim_lan_finish;
            io.ctx = &rle;

            un_boot6_init(&env.host, &io, BL6_BAUD_CFG_99K);
            un_boot6_feed(&env.host, probe, sizeof(probe));
            env.tx_len = 0;
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(env.host.phase == BL6_PHASE_UI);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u); /* Accepts LAN push -> blank-prog */
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u); /* Streams across FAT sec 1->2 + root sec 1 */
            assert(rle.lan_finished == 1u && rle.lan_ok == 1u);
            assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
            assert(env.boot_sd_cluster == 255u);
            /* FAT1 and FAT2 must be identical, and chain 255 -> 256 -> 257 -> EOF */
            assert(memcmp(fat1, fat2, 4u * 512u) == 0);
            assert((rd32(fat1 + 255u * 4u) & 0x0FFFFFFFu) == 256u);
            assert((rd32(fat1 + 256u * 4u) & 0x0FFFFFFFu) == 257u);
            assert((rd32(fat1 + 257u * 4u) & 0x0FFFFFFFu) >= 0x0FFFFFF8u);
            /* Root dir entry must be in root sector 1 (LBA 11, slot 0) */
            const uint8_t *rsec1 = img + 11u * 512u;
            assert(memcmp(rsec1, "NEWBIG  UZE", 11u) == 0);
            assert(rd32(rsec1 + 28u) == sizeof(rom));
            /* Verify file payload across all 3 clusters */
            assert(memcmp(img + (10u + (255u - 2u) * 2u) * 512u, rom, 1024u) == 0);
            assert(memcmp(img + (10u + (256u - 2u) * 2u) * 512u, rom + 1024u, 1024u) == 0);
            assert(memcmp(img + (10u + (257u - 2u) * 2u) * 512u, rom + 2048u, 1024u) == 0);
        }

        /* 2b. Crash-safe atomic overwrite of OLDHIGH.UZE (cluster 135):
         *     - Allocates fresh clusters 258, 259, 260 in FAT sector 2
         *     - Atomically updates rsec0[15] to cluster 258 + new size
         *     - Frees old cluster 135 (fat1[135] == 0 == fat2[135])! */
        {
            SimEnv env;
            ReturnLanEnv rle;
            memset(&env, 0, sizeof(env));
            memset(&rle, 0, sizeof(rle));
            env.sd_img = img;
            env.sd_sectors = nsec;
            rle.env = &env;
            rle.has_prefs = 1u;
            rle.prefs.magic = BL6_PREFS_MAGIC;
            rle.prefs.version = BL6_PREFS_VERSION;
            rle.prefs.lan_push = 1u;
            rle.lan_data = rom;
            rle.lan_size = sizeof(rom);
            rle.lan_pending = 1u;
            rle.lan_req.size = sizeof(rom);
            rle.lan_req.crc32 = rom_crc;
            strcpy(rle.lan_req.save_name, "OLDHIGH.UZE");

            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = rlsim_tx; io.set_baud = rlsim_baud; io.on_release = rlsim_rel;
            io.load_prefs = rlsim_load; io.save_prefs = rlsim_save;
            io.lan_poll = rlsim_lan_poll; io.lan_read = rlsim_lan_read; io.lan_finish = rlsim_lan_finish;
            io.ctx = &rle;

            un_boot6_init(&env.host, &io, BL6_BAUD_CFG_99K);
            un_boot6_feed(&env.host, probe, sizeof(probe));
            env.tx_len = 0;
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(rle.lan_finished == 1u && rle.lan_ok == 1u);
            assert(env.released == 1u && env.boot_sd_cluster == 258u);
            assert(memcmp(fat1, fat2, 4u * 512u) == 0);
            assert((rd32(fat1 + 135u * 4u) & 0x0FFFFFFFu) == 0u);
            assert((rd32(fat1 + 258u * 4u) & 0x0FFFFFFFu) == 259u);
            assert((rd32(fat1 + 259u * 4u) & 0x0FFFFFFFu) == 260u);
            assert((rd32(fat1 + 260u * 4u) & 0x0FFFFFFFu) >= 0x0FFFFFF8u);
            assert(rd32(rsec0 + 15u * 32u + 28u) == sizeof(rom));
            assert(rd16(rsec0 + 15u * 32u + 26u) == 258u);
            assert(memcmp(img + (10u + (258u - 2u) * 2u) * 512u, rom, 1024u) == 0);
            assert(memcmp(img + (10u + (259u - 2u) * 2u) * 512u, rom + 1024u, 1024u) == 0);
            assert(memcmp(img + (10u + (260u - 2u) * 2u) * 512u, rom + 2048u, 1024u) == 0);
        }

        /* 2c. Save-only LAN SD write (no_boot = 1, e.g. POST /sd?f=DATA.BIN or /p?f=DATA.BIN&boot=0):
         *     writes arbitrary non-.UZE file to SD, stays in BL6_PHASE_UI, clears BLANK_PROG, rescans SD! */
        {
            uint8_t blob[1300];
            for (size_t i = 0; i < sizeof(blob); ++i) blob[i] = (uint8_t)((i * 19u + 5u) & 0xFFu);
            uint32_t blob_crc = un_boot6_crc32_update(0xFFFFFFFFu, blob, sizeof(blob)) ^ 0xFFFFFFFFu;
            SimEnv env;
            ReturnLanEnv rle;
            memset(&env, 0, sizeof(env));
            memset(&rle, 0, sizeof(rle));
            env.sd_img = img;
            env.sd_sectors = nsec;
            rle.env = &env;
            rle.has_prefs = 1u;
            rle.prefs.magic = BL6_PREFS_MAGIC;
            rle.prefs.version = BL6_PREFS_VERSION;
            rle.prefs.lan_push = 1u;
            rle.lan_data = blob;
            rle.lan_size = sizeof(blob);
            rle.lan_pending = 1u;
            rle.lan_req.size = sizeof(blob);
            rle.lan_req.crc32 = blob_crc;
            rle.lan_req.no_boot = 1u;
            strcpy(rle.lan_req.save_name, "DATA.BIN");

            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = rlsim_tx; io.set_baud = rlsim_baud; io.on_release = rlsim_rel;
            io.load_prefs = rlsim_load; io.save_prefs = rlsim_save;
            io.lan_poll = rlsim_lan_poll; io.lan_read = rlsim_lan_read; io.lan_finish = rlsim_lan_finish;
            io.ctx = &rle;

            un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
            un_boot6_feed(&env.host, probe, sizeof(probe));
            env.tx_len = 0;
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(env.host.phase == BL6_PHASE_UI);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u); /* Accepts LAN push -> blank-prog */
            assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == BL6_VFLAG_BLANK_PROG);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u); /* Writes DATA.BIN -> rescans -> UI */
            assert(rle.lan_finished == 1u && rle.lan_ok == 1u);
            assert(env.released == 0u);
            assert(env.host.phase == BL6_PHASE_UI);
            assert(strstr(env.host.status_msg, "SAVED DATA.BIN TO SD") != NULL);
            /* Next tick commits UI_CTRL with BLANK_PROG cleared */
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] == 0u);
            assert(memcmp(fat1, fat2, 4u * 512u) == 0);
            /* Verify DATA.BIN directory entry in root sector 1 (slot 1, after NEWBIG.UZE) and contents */
            const uint8_t *rsec1 = img + 11u * 512u;
            assert(memcmp(rsec1 + 32u, "DATA    BIN", 11u) == 0);
            assert(rd32(rsec1 + 32u + 28u) == sizeof(blob));
            uint32_t c0 = ((uint32_t)rd16(rsec1 + 32u + 20u) << 16) | rd16(rsec1 + 32u + 26u);
            uint32_t c1 = rd32(fat1 + c0 * 4u) & 0x0FFFFFFFu;
            assert(c0 == 135u && c1 == 261u); /* Reclaimed freed cluster 135! */
            assert(memcmp(img + (10u + (c0 - 2u) * 2u) * 512u, blob, 1024u) == 0);
            assert(memcmp(img + (10u + (c1 - 2u) * 2u) * 512u, blob + 1024u, sizeof(blob) - 1024u) == 0);
        }

        /* 2d. Crash-safety check: mid-transfer CRC32 mismatch on overwriting OLDHIGH.UZE
         *     must leave OLDHIGH.UZE's directory entry (cluster 258) and contents 100% intact! */
        {
            uint8_t bad[1024];
            memset(bad, 0x5Au, sizeof(bad));
            SimEnv env;
            ReturnLanEnv rle;
            memset(&env, 0, sizeof(env));
            memset(&rle, 0, sizeof(rle));
            env.sd_img = img;
            env.sd_sectors = nsec;
            rle.env = &env;
            rle.has_prefs = 1u;
            rle.prefs.magic = BL6_PREFS_MAGIC;
            rle.prefs.version = BL6_PREFS_VERSION;
            rle.prefs.lan_push = 1u;
            rle.lan_data = bad;
            rle.lan_size = sizeof(bad);
            rle.lan_pending = 1u;
            rle.lan_req.size = sizeof(bad);
            rle.lan_req.crc32 = 0xDEADBEEFu; /* Deliberate CRC32 mismatch */
            rle.lan_req.no_boot = 1u;
            strcpy(rle.lan_req.save_name, "OLDHIGH.UZE");

            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = rlsim_tx; io.set_baud = rlsim_baud; io.on_release = rlsim_rel;
            io.load_prefs = rlsim_load; io.save_prefs = rlsim_save;
            io.lan_poll = rlsim_lan_poll; io.lan_read = rlsim_lan_read; io.lan_finish = rlsim_lan_finish;
            io.ctx = &rle;

            un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
            un_boot6_feed(&env.host, probe, sizeof(probe));
            env.tx_len = 0;
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(rle.lan_finished == 1u && rle.lan_ok == 0u);
            assert(env.host.phase == BL6_PHASE_UI && env.released == 0u);
            /* OLDHIGH.UZE dir entry & data at 258->259->260 must be 100% untouched! */
            assert(rd16(rsec0 + 15u * 32u + 26u) == 258u);
            assert(rd32(rsec0 + 15u * 32u + 28u) == sizeof(rom));
            assert(memcmp(img + (10u + (258u - 2u) * 2u) * 512u, rom, 1024u) == 0);
            assert(memcmp(img + (10u + (259u - 2u) * 2u) * 512u, rom + 1024u, 1024u) == 0);
            assert(memcmp(img + (10u + (260u - 2u) * 2u) * 512u, rom + 2048u, 1024u) == 0);
        }
        free(img);
    }
}

typedef struct {
    NetMock *nm;
    uint8_t  live_bin[BL6_RULIV1_HEADER_LEN + 4u * BL6_RULIV1_RECORD_LEN];
    size_t   live_len;
    uint32_t live_fetches;
} LiveMock;

static void live_sim_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((LiveMock *)ctx)->nm->env, d, n); }
static void live_sim_baud(void *ctx, uint32_t b) { sim_set_baud(((LiveMock *)ctx)->nm->env, b); }
static void live_sim_rel(void *ctx, uint8_t r) { sim_on_release(((LiveMock *)ctx)->nm->env, r); }

static int live_mock_http_get(void *ctx, const char *path, uint32_t offset,
                              uint8_t *dst, size_t len, uint32_t *out_total)
{
    LiveMock *lm = (LiveMock *)ctx;
    if (strcmp(path, "live.bin") == 0) {
        if (offset == 0u) {
            lm->live_fetches++;
        }
        if (out_total) {
            *out_total = (uint32_t)lm->live_len;
        }
        if (offset >= lm->live_len) {
            return 0;
        }
        size_t avail = lm->live_len - offset;
        size_t take = avail < len ? avail : len;
        memcpy(dst, lm->live_bin + offset, take);
        return (int)take;
    }
    return mock_http_get(lm->nm, path, offset, dst, len, out_total);
}

static void build_ruliv1_sample(LiveMock *lm)
{
    /* 3 visible players online:
     * 0: "ALICE"    playing NETGAME1 (online-only ROM) in WAIT 1/2
     * 1: "BOB"      listening/playing RADIO001 (installed on SD) in PLAY 1/0
     * 2: "DOOMBOTS" on web/idle (no rom_id) */
    memset(lm->live_bin, 0, sizeof(lm->live_bin));
    memcpy(lm->live_bin, BL6_RULIV1_MAGIC, 8u);
    wr16(lm->live_bin + 8u, 3u);
    lm->live_bin[10] = 3u;
    lm->live_bin[11] = 0u;

    uint8_t *r0 = lm->live_bin + BL6_RULIV1_HEADER_LEN;
    memcpy(r0, "ALICE", 5u);
    memcpy(r0 + 16u, "NETGAME1", 8u);
    r0[24] = BL6_LIVE_STATE_WAIT;
    r0[25] = 1u;
    r0[26] = 2u;

    uint8_t *r1 = r0 + BL6_RULIV1_RECORD_LEN;
    memcpy(r1, "BOB", 3u);
    memcpy(r1 + 16u, "UNRADIO1", 8u);
    r1[24] = BL6_LIVE_STATE_RADIO;
    r1[25] = 1u;
    r1[26] = 0u;

    uint8_t *r2 = r1 + BL6_RULIV1_RECORD_LEN;
    memcpy(r2, "DOOMBOTS", 8u);
    r2[24] = BL6_LIVE_STATE_WEB;
    r2[25] = 0u;
    r2[26] = 0u;

    lm->live_len = BL6_RULIV1_HEADER_LEN + 3u * BL6_RULIV1_RECORD_LEN;
}

static void vram_row_text(const UnBoot6Host *h, uint8_t row, char out[BL6_COLS + 1u])
{
    for (uint8_t c = 0u; c < BL6_COLS; ++c) {
        uint8_t g = h->vram[(size_t)row * BL6_COLS + c];
        out[c] = (g < 95u) ? (char)(g + 32u) : ' ';
    }
    out[BL6_COLS] = '\0';
}

static void test_live_players_tab_badges_and_join(void)
{
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* 1. Direct parser validation (valid, bad magic, truncated buffer) */
    {
        UnBoot6Host h;
        memset(&h, 0, sizeof(h));
        LiveMock lm;
        memset(&lm, 0, sizeof(lm));
        build_ruliv1_sample(&lm);
        assert(un_boot6_parse_ruliv1(&h, lm.live_bin, lm.live_len) == 3);
        assert(h.live_total == 3u && h.live_count == 3u && h.live_synced == 1u);
        assert(strcmp(h.live[0].name, "ALICE") == 0);
        assert(strcmp(h.live[0].rom_id, "NETGAME1") == 0);
        assert(h.live[0].state == BL6_LIVE_STATE_WAIT && h.live[0].players == 1u && h.live[0].slots == 2u);
        assert(strcmp(h.live[2].name, "DOOMBOTS") == 0 && h.live[2].rom_id[0] == '\0');
        /* Truncated to 1 record still parses cleanly */
        assert(un_boot6_parse_ruliv1(&h, lm.live_bin, BL6_RULIV1_HEADER_LEN + BL6_RULIV1_RECORD_LEN) == 1);
        /* Bad magic rejected */
        lm.live_bin[0] = 'X';
        assert(un_boot6_parse_ruliv1(&h, lm.live_bin, lm.live_len) < 0);
    }

    /* 2. Full UI flow: auto-sync live.bin on boot, [SD]/[NET]/[LIVE] tabs, VRAM badges, web-idle block, local SD join */
    {
        SimEnv env;
        NetMock nm;
        LiveMock lm;
        memset(&env, 0, sizeof(env));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        init_net_mock(&nm, &env);
        memset(&lm, 0, sizeof(lm));
        lm.nm = &nm;
        build_ruliv1_sample(&lm);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = live_sim_tx;
        io.set_baud = live_sim_baud;
        io.on_release = live_sim_rel;
        io.http_get_range = live_mock_http_get;
        io.ctx = &lm;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;

        /* Boot scan auto-syncs both catalog.rum and live.bin */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.online_synced == 1u);
        assert(env.host.live_synced == 1u);
        assert(env.host.live_count == 3u && env.host.live_total == 3u);

        /* Header bar has [SD], NET, LIVE, SET in 38 cols */
        char row[BL6_COLS + 1u];
        vram_row_text(&env.host, 0u, row);
        assert(strstr(row, "BL6.0") != NULL);
        assert(strstr(row, "[SD]") != NULL);
        assert(strstr(row, "LIVE") != NULL);
        assert(strstr(row, "SET") != NULL);

        /* Tab cycling: SD + RIGHT -> NET; NET + RIGHT -> LIVE; LIVE + RIGHT -> SD; SD + LEFT -> LIVE */
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_RIGHT, 0u);
        assert(env.host.view_mode == BL6_VIEW_ONLINE);
        /* Online details row 20 shows LIVE NOW: 1 PLAYER ONLINE for NETGAME1 */
        vram_row_text(&env.host, 20u, row);
        assert(strstr(row, "LIVE NOW: 1 PLAYER ONLINE") != NULL);

        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_RIGHT, 0u);
        assert(env.host.view_mode == BL6_VIEW_LIVE);

        /* Check [LIVE] VRAM rendering: header, player row 0 (ALICE + Net Direct Game + 1/2), footer */
        vram_row_text(&env.host, 0u, row);
        assert(strstr(row, "[LIVE]") != NULL);
        vram_row_text(&env.host, 2u, row);
        assert(strstr(row, "ALICE") != NULL);
        assert(strstr(row, "Net Direct Game") != NULL);
        assert(strstr(row, "1/2") != NULL);
        vram_row_text(&env.host, 17u, row);
        assert(strstr(row, "ON:3") != NULL);

        /* Select row 2 (DOOMBOTS on web) -> press A -> refuses cleanly with status_msg */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        assert(env.host.live_sel_idx == 2u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
        assert(env.released == 0u);
        assert(strstr(env.host.status_msg, "NOT IN A GAME") != NULL);

        /* Press Y to refresh live.bin */
        uint32_t prev_fetches = lm.live_fetches;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_Y, 0u);
        assert(lm.live_fetches == prev_fetches + 1u);

        /* Select row 1 (BOB on RADIO001, already installed on SD) -> press A -> OP_BOOT_SD! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_UP, 0u);
        assert(env.host.live_sel_idx == 1u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster == 3u);
        free(env.sd_img);
    }

    /* 3. One-click join of an online-only game (ALICE on NETGAME1) -> direct OP_FLASH_PAGE + OP_BOOT_APP! */
    {
        SimEnv env;
        NetMock nm;
        LiveMock lm;
        memset(&env, 0, sizeof(env));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        init_net_mock(&nm, &env);
        memset(&lm, 0, sizeof(lm));
        lm.nm = &nm;
        build_ruliv1_sample(&lm);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = live_sim_tx;
        io.set_baud = live_sim_baud;
        io.on_release = live_sim_rel;
        io.http_get_range = live_mock_http_get;
        io.ctx = &lm;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);

        /* Mouse click on [LIVE] tab (col 22 -> x=132, y=4) */
        env.host.mouse_x = 132;
        env.host.mouse_y = 4;
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_L, 0u);
        assert(env.host.view_mode == BL6_VIEW_LIVE);
        /* Release mouse, click selected row 0 (ALICE -> NETGAME1) -> streams ROM directly to flash & boots! */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
        env.host.mouse_x = 60;
        env.host.mouse_y = 18; /* row 2 = list item 0 */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_L, 0u);
        assert(env.host.phase == BL6_PHASE_NET_FLASH &&
               (env.host.ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG));
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
        assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
        assert(env.flash_calls == 6u);
        assert(memcmp(env.flash, nm.rom_a + 512u, 1536u) == 0);
        assert(env.boot_app_called == 1u && env.released == 1u);
        free(env.sd_img);
    }

    /* 4. Hot-plug & unplug SNES mouse detection (with 3-frame unplug debounce) */
    {
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = build_fat16_image(&env.sd_sectors);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = sim_tx;
        io.set_baud = sim_set_baud;
        io.on_release = sim_on_release;
        io.ctx = &env;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;

        /* Boot with joypad only -> mouse inactive & cursor hidden */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.mouse_active == 0u);
        assert(env.host.ui_ctrl[BL6_CTRL_CUR_Y] == BL6_CUR_HIDDEN);

        /* Hot-plug SNES mouse after boot -> immediately detected on next frame! */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
        assert(env.host.mouse_active == 1u);
        assert(env.host.ui_ctrl[BL6_CTRL_CUR_Y] < 192u);
        assert(env.host.vram[37] == BL6_GLYPH_CURSOR);

        /* 2 frames without mouse sig (contact bounce) -> still active */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.mouse_active == 1u);

        /* 3rd consecutive frame without mouse sig -> cleanly clears mouse_active & hides cursor! */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.mouse_active == 0u);
        assert(env.host.ui_ctrl[BL6_CTRL_CUR_Y] == BL6_CUR_HIDDEN);
        assert(env.host.vram[37] != BL6_GLYPH_CURSOR);
        free(env.sd_img);
    }
}

typedef struct {
    SimEnv       *env;
    UnBoot6Prefs  prefs;
    uint8_t       has_prefs;
    uint32_t      save_calls;
} UnosPrefsCtx;

static void up_tx(void *c, const uint8_t *d, size_t n) { sim_tx(((UnosPrefsCtx *)c)->env, d, n); }
static void up_baud(void *c, uint32_t b) { sim_set_baud(((UnosPrefsCtx *)c)->env, b); }
static void up_rel(void *c, uint8_t r) { sim_on_release(((UnosPrefsCtx *)c)->env, r); }
static bool up_load(void *c, UnBoot6Prefs *out)
{
    UnosPrefsCtx *u = (UnosPrefsCtx *)c;
    if (!u->has_prefs) return false;
    *out = u->prefs;
    return true;
}
static bool up_save(void *c, const UnBoot6Prefs *in)
{
    UnosPrefsCtx *u = (UnosPrefsCtx *)c;
    u->prefs = *in;
    u->has_prefs = 1u;
    u->save_calls++;
    return true;
}

static void test_unos_integration(void)
{
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* 1. Scrollable Settings items 10 (Boot Shell: UNOS.UZE) & 11 (Presence: SHOW->HIDE, default SHOW) */
    {
        SimEnv env;
        UnosPrefsCtx up;
        memset(&env, 0, sizeof(env));
        memset(&up, 0, sizeof(up));
        up.env = &env;
        env.sd_img = build_fat16_image(&env.sd_sectors);

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = up_tx;
        io.set_baud = up_baud;
        io.on_release = up_rel;
        io.load_prefs = up_load;
        io.save_prefs = up_save;
        io.ctx = &up;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        assert(env.host.hide_presence == 0u); /* Default ON (visible) */

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);

        /* Open Settings, scroll down to item 10 (Boot Shell) and activate -> sticky UNOS.UZE */
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_SELECT, 0u);
        assert(env.host.view_mode == BL6_VIEW_SETTINGS);
        for (int k = 0; k < 10; ++k) {
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        }
        assert(env.host.settings_sel == 10u);
        assert(env.host.settings_scroll == 0u); /* All 15 settings visible on 1 screen without scrolling */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
        assert(env.host.return_sticky == 1u);
        assert(strcmp(env.host.return_rom, "UNOS.UZE") == 0);
        assert(up.prefs.return_sticky == 1u && strcmp(up.prefs.return_rom, "UNOS.UZE") == 0);

        /* Step down to item 11 (Presence) -> toggle SHOW -> HIDE and verify prefs v3 */
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_DOWN, 0u);
        assert(env.host.settings_sel == 11u && env.host.settings_scroll == 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
        assert(env.host.hide_presence == 1u);
        assert(up.prefs.version == BL6_PREFS_VERSION && up.prefs.hide_presence == 1u);
        free(env.sd_img);
    }

    /* 2. RAM-only one-shot AT+UNRETURN: auto-boots RADIO.UZE with ZERO NVS flash writes! */
    {
        SimEnv env;
        UnosPrefsCtx up;
        memset(&env, 0, sizeof(env));
        memset(&up, 0, sizeof(up));
        up.env = &env;
        env.sd_img = build_fat16_image(&env.sd_sectors);
        env.eeprom[BL6_EEPROM_BOOT_ADDR] = 2u;

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = up_tx;
        io.set_baud = up_baud;
        io.on_release = up_rel;
        io.load_prefs = up_load;
        io.save_prefs = up_save;
        io.ctx = &up;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_set_ram_return(&env.host, "RADIO.UZE");

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);

        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        assert(env.boot_sd_cluster == 3u);
        assert(env.eeprom[BL6_EEPROM_BOOT_ADDR] == 1u);
        assert(up.save_calls == 0u); /* GUARANTEED 0 NVS flash writes! */
        free(env.sd_img);
    }

    /* 3. RAM-only AT+UNBOOT online ROM ID ("NETGAME1") -> streams directly to AVR flash & boots! */
    {
        SimEnv env;
        NetMock nm;
        LiveMock lm;
        memset(&env, 0, sizeof(env));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        init_net_mock(&nm, &env);
        memset(&lm, 0, sizeof(lm));
        lm.nm = &nm;

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = live_sim_tx;
        io.set_baud = live_sim_baud;
        io.on_release = live_sim_rel;
        io.http_get_range = live_mock_http_get;
        io.ctx = &lm;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_set_pending_boot(&env.host, "NETGAME1");

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_NET_FLASH &&
               (env.host.ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG));
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);

        assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
        assert(env.flash_calls == 6u);
        assert(memcmp(env.flash, nm.rom_a + 512u, 1536u) == 0);
        assert(env.boot_app_called == 1u && env.released == 1u);
        free(env.sd_img);
    }

    /* 4. RAM-only AT+UNBOOT "@U:/MINI.UZE" inside SD:/UNOSFS.IMG (multi-cluster FAT chain!) */
    {
        SimEnv env;
        memset(&env, 0, sizeof(env));
        env.sd_img = build_fat16_image(&env.sd_sectors);

        /* Add UNOSFS.IMG at root entry 3, starting at cluster 8 (chain 8..15 = 8 KiB = 2 UNFS blocks) */
        uint8_t *root = env.sd_img + 3 * 512;
        memcpy(root + 96, "UNOSFS  IMG", 11);
        root[96 + 11] = 0x20;
        wr16(root + 96 + 26, 8u);
        wr32(root + 96 + 28, 8192u);
        /* Build FAT16 chain (LBA 2): 8->9->10->11->12->13->14->15->0xFFFF (spc=2 -> 16 sectors) */
        uint8_t *fat = env.sd_img + 2 * 512;
        for (uint16_t c = 8u; c < 15u; ++c) {
            wr16(fat + c * 2u, (uint16_t)(c + 1u));
        }
        wr16(fat + 15u * 2u, 0xFFFFu);

        /* Cluster 8 = LBA 4 + (8-2)*2 = 16 -> UNOSFS Block 0 (LBAs 16..23) */
        uint8_t *blk0 = env.sd_img + 16 * 512;
        wr32(blk0 + 0, 0x53464E55u); /* "UNFS" */
        wr16(blk0 + 4, 1u);
        wr16(blk0 + 6, 2u);
        blk0[8] = 1u;
        /* Put UnfsEntry #9 (in sector 1 of Block 0, offset 512 + 32) to verify multi-sector dir scan */
        uint8_t *ue = blk0 + 512 + 32;
        strcpy((char *)ue, "MINI.UZE");
        ue[13] = 3u;           /* FS_TYPE_UZE */
        wr16(ue + 14, 1u);     /* start_blk = 1 (LBAs 24..31) */
        wr16(ue + 16, 1u);     /* blk_cnt = 1 */
        wr32(ue + 18, 1536u);  /* 512 B header + 1024 B (4 flash pages) */

        /* Block 1 = LBA 24: .UZE header + 1024 B deterministic program bytes */
        uint8_t *rom = env.sd_img + 24 * 512;
        make_uze_header(rom, "Mini UNFS Game", "UNOS", 2026, 1024u, false);
        for (size_t i = 0; i < 1024u; ++i) {
            rom[512u + i] = (uint8_t)((i * 7u) ^ 0x5Au);
        }

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = sim_tx;
        io.set_baud = sim_set_baud;
        io.on_release = sim_on_release;
        io.ctx = &env;
        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_set_pending_boot(&env.host, "@U:/MINI.UZE");

        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);

        assert(env.flash_calls == 4u);
        assert(memcmp(env.flash, rom + 512u, 1024u) == 0);
        assert(env.boot_app_called == 1u && env.released == 1u);
        free(env.sd_img);
    }
}

typedef struct {
    SimEnv   *env;
    bool      pa7_gate;
    uint8_t   sys_room;
    uint8_t   crash_present;
    uint8_t   link_tested;
    char      joined_ssid[33];
    char      joined_pass[33];
    uint8_t   cache_valid;
    uint8_t   cache_tag[8];
    uint32_t  cache_crc;
    uint32_t  cache_size;
    uint8_t   cache_buf[4096];
    uint8_t   rom_data[2560];
    uint32_t  http_rom_calls;
} V2Mock;

static void v2_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((V2Mock *)ctx)->env, d, n); }
static void v2_baud(void *ctx, uint32_t b) { sim_set_baud(((V2Mock *)ctx)->env, b); }
static void v2_rel(void *ctx, uint8_t r) { sim_on_release(((V2Mock *)ctx)->env, r); }
static void v2_pa7(void *ctx, bool en) { ((V2Mock *)ctx)->pa7_gate = en; }

static bool v2_sys_info(void *ctx, bool check_pki, UnBoot6SysInfo *out)
{
    V2Mock *m = (V2Mock *)ctx;
    memset(out, 0, sizeof(*out));
    out->wifi_connected = 1u;
    out->rssi = -68; /* 2 Wi-Fi bars */
    out->ip4 = 0x2A01A8C0u; /* 192.168.1.42 */
    out->fw_build = 2026122501u;
    out->time_valid = 1u;
    out->hour = 14u;
    out->minute = 35u;
    out->softap_room = m->sys_room;
    out->crash_present = m->crash_present;
    strcpy(out->ssid, "UzeNetLab");
    if (m->crash_present) strcpy(out->crash_summary, "C28 PC:40201234");
    if (check_pki) {
        out->pki_checked = 1u;
        out->pki_mask = 0x07u;
    }
    return true;
}

static bool v2_sys_act(void *ctx, uint8_t act, const char *a1, const char *a2, char *msg, size_t cap)
{
    V2Mock *m = (V2Mock *)ctx;
    if (act == BL6_SYS_ACT_LINK_TEST) {
        m->link_tested = 1u;
        snprintf(msg, cap, "LINK OK (42ms)");
        return true;
    }
    if (act == BL6_SYS_ACT_CRASH_CLEAR) {
        m->crash_present = 0u;
        snprintf(msg, cap, "CRASH RECORD CLEARED");
        return true;
    }
    if (act == BL6_SYS_ACT_ROOM_TOGGLE) {
        m->sys_room = (m->sys_room == 0u) ? 2u : 0u;
        snprintf(msg, cap, "LAN ROOM: %s", m->sys_room ? "AUTO" : "OFF");
        return true;
    }
    if (act == BL6_SYS_ACT_WIFI_JOIN) {
        snprintf(m->joined_ssid, sizeof(m->joined_ssid), "%.32s", a1 ? a1 : "");
        snprintf(m->joined_pass, sizeof(m->joined_pass), "%.32s", a2 ? a2 : "");
        snprintf(msg, cap, "JOINING %.20s...", m->joined_ssid);
        return true;
    }
    return false;
}

static bool v2_cache_lookup(void *ctx, const uint8_t tag[8], uint32_t crc, uint32_t sz)
{
    V2Mock *m = (V2Mock *)ctx;
    return m->cache_valid && memcmp(m->cache_tag, tag, 8u) == 0 &&
           m->cache_crc == crc && m->cache_size == sz;
}

static int v2_cache_read(void *ctx, uint32_t off, uint8_t *dst, size_t len)
{
    V2Mock *m = (V2Mock *)ctx;
    if (!m->cache_valid || off + len > m->cache_size) return -1;
    memcpy(dst, m->cache_buf + off, len);
    return (int)len;
}

static bool v2_cache_begin(void *ctx, const uint8_t tag[8], uint32_t sz)
{
    V2Mock *m = (V2Mock *)ctx;
    if (sz > sizeof(m->cache_buf)) return false;
    memcpy(m->cache_tag, tag, 8u);
    m->cache_size = sz;
    m->cache_valid = 0u;
    return true;
}

static bool v2_cache_write(void *ctx, uint32_t off, const uint8_t *src, size_t len)
{
    V2Mock *m = (V2Mock *)ctx;
    if (off + len > m->cache_size) return false;
    memcpy(m->cache_buf + off, src, len);
    return true;
}

static bool v2_cache_commit(void *ctx, uint32_t crc)
{
    V2Mock *m = (V2Mock *)ctx;
    m->cache_crc = crc;
    m->cache_valid = 1u;
    return true;
}

static int v2_http_get(void *ctx, const char *path, uint32_t off, uint8_t *dst, size_t len, uint32_t *tot)
{
    V2Mock *m = (V2Mock *)ctx;
    if (strcmp(path, "GAME1.UZE") == 0) {
        m->http_rom_calls++;
        if (tot) *tot = sizeof(m->rom_data);
        if (off >= sizeof(m->rom_data)) return 0;
        size_t take = sizeof(m->rom_data) - off;
        if (take > len) take = len;
        memcpy(dst, m->rom_data + off, take);
        return (int)take;
    }
    return -1;
}

static bool vram_contains_ascii(const SimEnv *env, uint8_t row, const char *needle)
{
    char line[BL6_COLS + 1u];
    for (uint8_t c = 0u; c < BL6_COLS; ++c) {
        uint8_t g = env->host.vram[(size_t)row * BL6_COLS + c];
        line[c] = (g < 95u) ? (char)(g + 32u) : ' ';
    }
    line[BL6_COLS] = '\0';
    return strstr(line, needle) != NULL;
}

static void test_bl6_v2_pa7_telemetry_filters_uzfc_delta_spectate(void)
{
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* 1. Phase 1 PA7 auto-upgrade (99.4k -> 1.79M via OP_SET_BAUD) + Phase 2 Telemetry/Diag/Wi-Fi + Online Filters + Live Spectate */
    {
        SimEnv env;
        V2Mock m;
        memset(&env, 0, sizeof(env));
        memset(&m, 0, sizeof(m));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        m.env = &env;
        m.crash_present = 1u;

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = v2_tx;
        io.set_baud = v2_baud;
        io.on_release = v2_rel;
        io.set_pa7_gate = v2_pa7;
        io.get_sys_info = v2_sys_info;
        io.run_sys_action = v2_sys_act;
        io.ctx = &m;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_99K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        assert(env.baud == BL6_BAUD_99K && !m.pa7_gate);
        env.tx_len = 0;

        /* TICK #1 advertises BL6_FLAG_PA7_FLOW -> upgrades link immediately to 1.79M + PA7 gate */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        assert(env.baud == BL6_BAUD_1790K);
        assert(env.host.pa7_flow_active == 1u && m.pa7_gate);

        /* TICK #2 completes SD scan and enters UI at full 1.79M speed with live clock + 2 RSSI bars */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_UI);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        assert(env.host.sys_info_valid == 1u && env.host.wifi_bars == 2u);
        assert(vram_contains_ascii(&env, 0u, "BL6.0 14:35"));

        /* Open Settings -> item 12 (LAN Room), item 13 (System Info), item 14 (Wi-Fi Setup) */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_SELECT, 0u);
        assert(env.host.view_mode == BL6_VIEW_SETTINGS);
        for (int i = 0; i < 12; ++i) {
            sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_DOWN, 0u);
        }
        assert(env.host.settings_sel == 12u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_A, 0u);
        assert(m.sys_room == 2u);

        /* Down to System Info (13) -> open Diag -> A runs Link Test, X clears Crash */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_DOWN, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_A, 0u);
        assert(env.host.view_mode == BL6_VIEW_DIAG);
        assert(env.host.sys_info.pki_mask == 0x07u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_A, 0u);
        assert(m.link_tested == 1u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_X, 0u);
        assert(m.crash_present == 0u);

        /* Press Y in Diag -> Wi-Fi Setup; type password with PS/2 Shift+'A' + '1', Enter -> Join */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_Y, 0u);
        assert(env.host.view_mode == BL6_VIEW_WIFI);
        assert(strcmp(env.host.wifi_ssid, "UzeNetLab") == 0);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_A, 0u); /* -> PASS */
        assert(env.host.wifi_field == 1u);
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0x12u); /* LShift */
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0x1Cu); /* 'A' */
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0xF0u);
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0x12u); /* LShift up */
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0x16u); /* '1' */
        assert(strcmp(env.host.wifi_pass, "A1") == 0);
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0x5Au); /* Enter -> CONNECT */
        sim_send_tick_kb(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u, 0x5Au); /* Enter -> JOIN */
        assert(strcmp(m.joined_ssid, "UzeNetLab") == 0 && strcmp(m.joined_pass, "A1") == 0);

        /* Test RUCAT3 r[21] Tier (Official/WIP/All) & Category (Games/Apps/Emus) filtering */
        uint8_t cat[BL6_RUCAT3_HEADER_LEN + 3u * BL6_RUCAT3_RECORD_LEN];
        memset(cat, 0, sizeof(cat));
        memcpy(cat, BL6_RUCAT3_MAGIC, 8u);
        wr16(cat + 8u, 3u);
        /* Entry 0: Official Game */
        uint8_t *r0 = cat + BL6_RUCAT3_HEADER_LEN;
        memcpy(r0, "OFFGAME1", 8u); wr32(r0 + 16u, 1024u);
        r0[21] = BL6_RUCAT_META_VALID | (0u << BL6_RUCAT_META_CAT_SH);
        memcpy(r0 + 22u, "GAME1.UZE", 9u); memcpy(r0 + 35u, "Official Game", 13u);
        /* Entry 1: Official App */
        uint8_t *r1 = r0 + BL6_RUCAT3_RECORD_LEN;
        memcpy(r1, "OFFAPP01", 8u); wr32(r1 + 16u, 1024u);
        r1[21] = BL6_RUCAT_META_VALID | (1u << BL6_RUCAT_META_CAT_SH);
        memcpy(r1 + 22u, "UNOS.UZE", 8u); memcpy(r1 + 35u, "UzeNetOS", 8u);
        /* Entry 2: WIP Emulator */
        uint8_t *r2 = r1 + BL6_RUCAT3_RECORD_LEN;
        memcpy(r2, "WIPEMU01", 8u); wr32(r2 + 16u, 1024u);
        r2[21] = BL6_RUCAT_META_VALID | BL6_RUCAT_META_EXP | (2u << BL6_RUCAT_META_CAT_SH);
        memcpy(r2 + 22u, "NESEMU.UZE", 10u); memcpy(r2 + 35u, "NES Emu WIP", 11u);

        assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 3);
        assert(env.host.online_has_meta == 1u);
        assert(env.host.online_tier_filter == BL6_TIER_ALL);
        /* Back to ONLINE tab: default [ALL][ALL] shows all 3 items; SL -> OFF (2), SL -> WIP (1), SL -> ALL */
        env.host.view_mode = BL6_VIEW_ONLINE;
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_SL, 0u);
        assert(env.host.online_tier_filter == BL6_TIER_OFFICIAL);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_SL, 0u);
        assert(env.host.online_tier_filter == BL6_TIER_WIP);
        assert(env.host.online_sel_idx == 2u); /* NES Emu WIP */
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_SL, 0u);
        assert(env.host.online_tier_filter == BL6_TIER_ALL);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_SR, 0u); /* Games */
        assert(env.host.online_cat_filter == BL6_CAT_GAMES);
        assert(env.host.online_sel_idx == 0u);

        /* Test [LIVE] Spectate hint when room is full (2/2) */
        uint8_t liv[BL6_RULIV1_HEADER_LEN + BL6_RULIV1_RECORD_LEN];
        memset(liv, 0, sizeof(liv));
        memcpy(liv, BL6_RULIV1_MAGIC, 8u);
        wr16(liv + 8u, 2u);
        liv[10] = 1u;
        uint8_t *lr = liv + BL6_RULIV1_HEADER_LEN;
        memcpy(lr, "Alice", 5u);
        memcpy(lr + 16u, "OFFGAME1", 8u);
        lr[24] = BL6_LIVE_STATE_PLAY; lr[25] = 2u; lr[26] = 2u;
        assert(un_boot6_parse_ruliv1(&env.host, liv, sizeof(liv)) == 1);
        env.host.view_mode = BL6_VIEW_LIVE;
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_DOWN, 0u);
        assert(vram_contains_ascii(&env, 20u, "SPECTATE"));
        assert(vram_contains_ascii(&env, 22u, "A:WATCH"));
        free(env.sd_img);
    }

    /* 2. Phase 3 UZFC Cache HIT/MISS + Persistent Delta Flash Page Skip */
    {
        V2Mock m;
        memset(&m, 0, sizeof(m));
        make_uze_header(m.rom_data, "Cached Game", "Dev", 2026, 2048u, false);
        for (size_t i = 0; i < 2048u; ++i) m.rom_data[512u + i] = (uint8_t)(0x33u + (i * 5u));
        uint32_t rom_crc = un_boot6_crc32_update(0xFFFFFFFFu, m.rom_data, sizeof(m.rom_data)) ^ 0xFFFFFFFFu;

        uint8_t cat[BL6_RUCAT3_HEADER_LEN + BL6_RUCAT3_RECORD_LEN];
        memset(cat, 0, sizeof(cat));
        memcpy(cat, BL6_RUCAT3_MAGIC, 8u);
        wr16(cat + 8u, 1u);
        uint8_t *r0 = cat + BL6_RUCAT3_HEADER_LEN;
        memcpy(r0, "GAME0001", 8u);
        wr32(r0 + 8u, 1u); wr32(r0 + 12u, rom_crc); wr32(r0 + 16u, sizeof(m.rom_data));
        memcpy(r0 + 22u, "GAME1.UZE", 9u); memcpy(r0 + 35u, "Cached Game", 11u);

        UnBoot6DeltaCache dcache;
        memset(&dcache, 0, sizeof(dcache));

        /* Pass 1: Cache MISS -> fetches HTTP, commits UZFC cache, records 8 pages in delta cache */
        {
            SimEnv env;
            memset(&env, 0, sizeof(env));
            env.sd_img = build_fat16_image(&env.sd_sectors);
            m.env = &env;
            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = v2_tx; io.set_baud = v2_baud; io.on_release = v2_rel;
            io.http_get_range = v2_http_get;
            io.cache_lookup = v2_cache_lookup; io.cache_read = v2_cache_read;
            io.cache_begin = v2_cache_begin; io.cache_write = v2_cache_write;
            io.cache_commit = v2_cache_commit;
            io.delta_cache = &dcache;
            io.ctx = &m;

            un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
            un_boot6_feed(&env.host, probe, sizeof(probe));
            env.tx_len = 0;
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 1);
            assert(un_boot6_start_online_download(&env.host, 0u, false, true));
            assert(env.host.net_dl_from_cache == 0u && env.host.net_dl_cache_wr == 1u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(env.host.net_dl_ok == 1u && m.cache_valid == 1u);
            assert(env.flash_calls == 8u && m.http_rom_calls > 0u);
            free(env.sd_img);
        }

        /* Pass 2: Same ROM -> UZFC Cache HIT (0 HTTP calls!) + Delta Cache skips ALL 8 UART pages (0 flash_calls!) */
        {
            SimEnv env;
            memset(&env, 0, sizeof(env));
            env.sd_img = build_fat16_image(&env.sd_sectors);
            m.env = &env;
            m.http_rom_calls = 0u;
            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = v2_tx; io.set_baud = v2_baud; io.on_release = v2_rel;
            io.http_get_range = v2_http_get;
            io.cache_lookup = v2_cache_lookup; io.cache_read = v2_cache_read;
            io.delta_cache = &dcache;
            io.ctx = &m;

            un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
            un_boot6_feed(&env.host, probe, sizeof(probe));
            env.tx_len = 0;
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 1);
            assert(un_boot6_start_online_download(&env.host, 0u, false, true));
            assert(env.host.net_dl_from_cache == 1u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
            assert(env.host.net_dl_ok == 1u);
            assert(m.http_rom_calls == 0u);          /* 0 HTTP bytes fetched! */
            assert(env.flash_calls == 0u);           /* 0 UART OP_FLASH_PAGE sent! */
            assert(env.host.flash_unchanged == 8u);  /* All 8 pages delta-skipped! */
            free(env.sd_img);
        }
    }
}

typedef struct {
    SimEnv  *env;
    uint8_t  live_bin[BL6_RULIV1_HEADER_LEN + BL6_RULIV1_RECORD_LEN];
    uint8_t  live_polls;
} AsyncLiveMock;

static void al_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((AsyncLiveMock *)ctx)->env, d, n); }
static void al_baud(void *ctx, uint32_t b) { sim_set_baud(((AsyncLiveMock *)ctx)->env, b); }
static void al_rel(void *ctx, uint8_t r) { sim_on_release(((AsyncLiveMock *)ctx)->env, r); }

static int al_http_get(void *ctx, const char *path, uint32_t offset,
                       uint8_t *dst, size_t len, uint32_t *out_total)
{
    AsyncLiveMock *m = (AsyncLiveMock *)ctx;
    if (strcmp(path, "live.bin") == 0) {
        if (offset == 0u) {
            if (++m->live_polls < 3u) return 0; /* Pending async! */
        }
        if (out_total) *out_total = (uint32_t)sizeof(m->live_bin);
        if (offset >= sizeof(m->live_bin)) return -1;
        size_t cp = sizeof(m->live_bin) - offset;
        if (cp > len) cp = len;
        memcpy(dst, m->live_bin + offset, cp);
        return (int)cp;
    }
    return -1;
}

static void test_uze_peripherals_and_async_live(void)
{
    SimEnv env;
    AsyncLiveMock am;
    memset(&env, 0, sizeof(env));
    memset(&am, 0, sizeof(am));
    am.env = &env;
    env.sd_img = build_fat16_image(&env.sd_sectors);

    /* Patch 3D Billiards (cluster 5 -> LBA 10) .UZE header with peripheral flags */
    uint8_t *hdr0 = env.sd_img + 10u * 512u;
    hdr0[0x152u] = (uint8_t)(BL6_PERIPH_MOUSE | BL6_PERIPH_SPIRAM | BL6_PERIPH_ESP8266);
    hdr0[0x193u] = (uint8_t)(BL6_PERIPH_SPIRAM | BL6_PERIPH_ESP8266);
    hdr0[0x199u] = 2u; /* 128K SPI RAM */
    hdr0[0x19Bu] = BL6_UART_UZELINK_SUP;

    /* Build 1-player RULIV1 feed */
    memcpy(am.live_bin, BL6_RULIV1_MAGIC, 8u);
    am.live_bin[8] = 1u; am.live_bin[10] = 1u;
    memcpy(am.live_bin + 12u, "Alice", 5u);
    memcpy(am.live_bin + 28u, "DOOMBOTS", 8u);
    am.live_bin[36u] = BL6_LIVE_STATE_PLAY; am.live_bin[37u] = 2u; am.live_bin[38u] = 4u;

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = al_tx; io.set_baud = al_baud; io.on_release = al_rel;
    io.http_get_range = al_http_get;
    io.ctx = &am;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;

    /* Cold boot starts async live.bin (poll 1 returns 0 -> pending, zero stall!) */
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.host.rom_count == 2u);
    assert(env.host.http_live_pending == 1u);
    assert(env.host.live_synced == 0u);
    /* Verify scanned .UZE peripheral flags on ROM 0 */
    uint8_t r0 = (env.host.roms[0].psupport != 0u) ? 0u : 1u;
    assert(env.host.roms[r0].psupport == (BL6_PERIPH_MOUSE | BL6_PERIPH_SPIRAM | BL6_PERIPH_ESP8266));
    assert(env.host.roms[r0].pdefault == (BL6_PERIPH_SPIRAM | BL6_PERIPH_ESP8266));

    /* Switch to [LIVE] while still pending -> stays responsive showing SYNCING, then finishes on poll 3! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_LEFT, 0u);
    assert(env.host.view_mode == BL6_VIEW_LIVE);
    assert(env.host.http_live_pending == 1u);
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.host.http_live_pending == 0u);
    assert(env.host.live_synced == 1u && env.host.live_count == 1u);

    /* Switch back to [SD], open ROM INFO on ROM 0 via Right-Click, verify RAM128K + MOUSE + UZELINK! */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_RIGHT, 0u);
    assert(env.host.view_mode == BL6_VIEW_SD);
    env.host.sel_idx = r0;
    env.host.mouse_x = 40;
    env.host.mouse_y = (int16_t)((2u + r0) * 8u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT | BL6_MOUSE_BTN_R, 0u);
    assert(env.host.view_mode == BL6_VIEW_ROM_INFO);
    char row9[39], row12[39];
    for (int c = 0; c < 38; ++c) {
        row9[c]  = (char)(env.host.vram[9u * 38u + c] + 32u);
        row12[c] = (char)(env.host.vram[12u * 38u + c] + 32u);
    }
    row9[38] = row12[38] = '\0';
    assert(strstr(row9, "RAM128K,UZENET") != NULL);
    assert(strstr(row12, "MOUSE,RAM128K,UZENET,UZELINK") != NULL);

    /* Close ROM INFO and cycle Y filter: ALL -> FAV -> UPD -> MSE -> RAM -> NET -> ALL (skips KBD/OTH!) */
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_B, 0u);
    assert(env.host.view_mode == BL6_VIEW_SD);
    const uint8_t expect_flt[6] = {
        BL6_FILTER_FAV, BL6_FILTER_UPD, BL6_FILTER_MOUSE,
        BL6_FILTER_RAM, BL6_FILTER_NET, BL6_FILTER_ALL
    };
    for (int k = 0; k < 6; ++k) {
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_Y, 0u);
        assert(env.host.sd_filter == expect_flt[k]);
    }
    free(env.sd_img);
}

static void test_sd_hotplug_mouse_double_init_and_swap(void)
{
    SimEnv env;
    memset(&env, 0, sizeof(env));
    uint8_t *img = build_fat16_image(&env.sd_sectors);

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = sim_tx; io.set_baud = sim_set_baud; io.on_release = sim_on_release;
    io.ctx = &env;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;

    /* 1. Start with NO SD card and Hyperkin mouse plugged in (BL6_MOUSE_SIG_BIT always set) */
    sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    assert(env.host.sd_ok == 0u && env.host.rom_count == 0u);

    /* 2. Hot-plug SD card with transient first-CMD0 failure (BL5 double SD_Init parity)
     *    while mouse remains plugged in & stationary -> auto-retries after 60 ticks and mounts! */
    env.sd_img = img;
    env.sd_init_fail_once = 1u;
    for (int t = 0; t < 61; ++t) {
        sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    }
    assert(env.sd_init_fail_once == 0u);
    assert(env.host.sd_ok == 1u && env.host.rom_count == 2u);

    /* 3. Hot-remove SD card while idle on [SD] -> BL5-style 2s poll tolerates 1 transient
     *    glitch, then confirms removal on the quick 5-tick re-check & drops sd_ok! */
    env.sd_img = NULL;
    for (int t = 0; t < 121; ++t) {
        sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    }
    assert(env.host.sd_ok == 1u && env.host.rom_count == 2u);
    for (int t = 0; t < 6; ++t) {
        sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    }
    assert(env.host.sd_ok == 0u && env.host.rom_count == 0u);

    /* 4. Switch to [LIVE], re-insert SD card, switch back to [SD] -> immediate auto-mount (1 tick)! */
    sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_BTN_LEFT, 0u);
    assert(env.host.view_mode == BL6_VIEW_LIVE);
    env.sd_img = img;
    sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_BTN_RIGHT, 0u);
    assert(env.host.view_mode == BL6_VIEW_SD);
    sim_send_tick(&env, BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    assert(env.host.sd_ok == 1u && env.host.rom_count == 2u);

    free(img);
}

static void test_pa7_60hz_cursor_inject_and_repeat(void)
{
    SimEnv env;
    V2Mock m;
    memset(&env, 0, sizeof(env));
    memset(&m, 0, sizeof(m));
    env.sd_img = build_fat16_image(&env.sd_sectors);
    m.env = &env;

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = v2_tx;
    io.set_baud = v2_baud;
    io.on_release = v2_rel;
    io.set_pa7_gate = v2_pa7;
    io.ctx = &m;

    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_99K);
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;

    /* Upgrade to 1.79M PA7 paced mode (104 B/frame) and let initial VRAM settle */
    for (int i = 0; i < 16; ++i) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
    }
    assert(env.host.pa7_flow_active == 1u);
    assert(env.host.vram_dirty == 0u);
    assert(env.host.mouse_active == 1u);

    /* 1. 60 Hz zero-disappear cursor across ALL sub_x = 0..5 over dense text (row 2 = y=16)!
     *    Every single frame moves +1 px horizontally -> AVR CUR_Y must NEVER become BL6_CUR_HIDDEN,
     *    and CUR_COL_P1 / CUR_Y must commit atomically on EVERY frame! */
    env.host.mouse_x = 18;
    env.host.mouse_y = 16;
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0x0001u);
    for (int step = 0; step < 12; ++step) {
        /* dx = +1, dy = +1 -> tests every sub_x = 0..5 AND crosses highlight-bar boundary! */
        uint16_t ext = (1u << 8) | 1u;
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, ext);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_Y] == (uint8_t)env.host.mouse_y);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_Y] != BL6_CUR_HIDDEN);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_COL_P1] == (uint8_t)(env.host.mouse_x / 6 + 1));
    }
    /* Pause motion -> HQ in-place refine completes within 4 frames without EVER hiding CUR_Y */
    for (int idle = 0; idle < 5; ++idle) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW | BL6_FLAG_MOUSE, BL6_MOUSE_SIG_BIT, 0u);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_Y] == (uint8_t)env.host.mouse_y);
        assert(env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_CUR_Y] != BL6_CUR_HIDDEN);
    }
    assert(env.host.cur_dirty == 0u);

    /* 2. Opt-in LAN input injection: ignored when lan_push=0, active when lan_push=1 */
    assert(env.host.lan_push == 0u && env.host.sel_idx == 0u);
    un_boot6_inject_input(&env.host, BL6_BTN_DOWN, false, 0u, 0u, 0u, 2u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
    assert(env.host.sel_idx == 0u);

    env.host.lan_push = 1u;
    un_boot6_inject_input(&env.host, BL6_BTN_DOWN, false, 0u, 0u, 0u, 2u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
    assert(env.host.sel_idx == 1u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
    assert(env.host.sel_idx == 1u);

    /* 3. Auto-repeat delay: holding UP for 25 frames moves once (no premature repeat < 30 frames),
     *    then holding past 30 frames while !vram_dirty cleanly repeats without remnants! */
    for (int i = 0; i < 20; ++i) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
    }
    assert(env.host.vram_dirty == 0u);
    /* Start from sel_idx=0 with 2 ROMs: hold DOWN 25 frames -> only 1 step (0 -> 1) */
    sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_UP, 0u);
    assert(env.host.sel_idx == 0u);
    for (int i = 0; i < 8; ++i) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, 0u, 0u);
    }
    for (int f = 0; f < 25; ++f) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_DOWN, 0u);
    }
    assert(env.host.sel_idx == 1u); /* Initial tap only; <30 frames must NOT wrap/repeat */
    for (int f = 0; f < 10; ++f) {
        sim_send_tick(&env, BL6_FLAG_SD_OK | BL6_FLAG_PA7_FLOW, BL6_BTN_DOWN, 0u);
    }
    assert(env.host.sel_idx == 0u); /* Repeated cleanly once >=30 frames & !vram_dirty */

    free(env.sd_img);
}

typedef struct {
    SimEnv  *env;
    uint32_t blank_seen_during_tx;
    uint32_t tx_calls;
} BlankPaceCheck;

static void blank_pace_tx(void *ctx, const uint8_t *d, size_t n)
{
    BlankPaceCheck *c = (BlankPaceCheck *)ctx;
    c->tx_calls++;
    if (c->env->host.ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) {
        c->blank_seen_during_tx++;
    }
    sim_tx(c->env, d, n);
}

static void blank_pace_baud(void *ctx, uint32_t b) { sim_set_baud(((BlankPaceCheck *)ctx)->env, b); }
static void blank_pace_rel(void *ctx, uint8_t r) { sim_on_release(((BlankPaceCheck *)ctx)->env, r); }

static void test_blank_prog_active_video_pacing_guard(void)
{
    /* Verify enter_blank_prog_frame() and send_boot_sd() keep host ui_ctrl[4] == 0
     * throughout TX (so un_boot6_io_tx stays at Active-Video-safe 110 us/B instead of
     * premature 52 us/B blank pacing), while still delivering BL6_VFLAG_BLANK_PROG to AVR! */
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

    /* 1. send_boot_sd() path (pressing A on SD ROM) */
    {
        SimEnv env;
        BlankPaceCheck chk;
        memset(&env, 0, sizeof(env));
        memset(&chk, 0, sizeof(chk));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        chk.env = &env;

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = blank_pace_tx;
        io.set_baud = blank_pace_baud;
        io.on_release = blank_pace_rel;
        io.ctx = &chk;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_UI);

        chk.blank_seen_during_tx = 0u;
        chk.tx_calls = 0u;
        sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
        assert(chk.tx_calls > 0u);
        assert(chk.blank_seen_during_tx == 0u);
        assert((env.host.ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) != 0u);
        assert((env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) != 0u);
        assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
        free(env.sd_img);
    }

    /* 2. enter_blank_prog_frame() path (online download / LAN push entry) */
    {
        SimEnv env;
        BlankPaceCheck chk;
        memset(&env, 0, sizeof(env));
        memset(&chk, 0, sizeof(chk));
        env.sd_img = build_fat16_image(&env.sd_sectors);
        chk.env = &env;

        UnBoot6Io io;
        memset(&io, 0, sizeof(io));
        io.tx = blank_pace_tx;
        io.set_baud = blank_pace_baud;
        io.on_release = blank_pace_rel;
        io.ctx = &chk;

        un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
        un_boot6_feed(&env.host, probe, sizeof(probe));
        env.tx_len = 0;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(env.host.phase == BL6_PHASE_UI);

        uint8_t cat[BL6_RUCAT3_HEADER_LEN + BL6_RUCAT3_RECORD_LEN];
        memset(cat, 0, sizeof(cat));
        memcpy(cat, BL6_RUCAT3_MAGIC, 8u);
        wr16(cat + 8u, 1u);
        uint8_t *r0 = cat + BL6_RUCAT3_HEADER_LEN;
        memcpy(r0, "GAME0001", 8u);
        wr32(r0 + 16u, 1024u);
        memcpy(r0 + 22u, "GAME1.UZE", 9u);
        memcpy(r0 + 35u, "Test Game", 9u);
        assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 1);
        assert(un_boot6_start_online_download(&env.host, 0u, false, true));

        chk.blank_seen_during_tx = 0u;
        chk.tx_calls = 0u;
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
        assert(chk.tx_calls > 0u);
        assert(chk.blank_seen_during_tx == 0u);
        assert((env.host.ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) != 0u);
        assert((env.sram[BL6_ADDR_UI_CTRL + BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) != 0u);
        free(env.sd_img);
    }
}

typedef struct {
    SimEnv  *env;
    const uint8_t *file_data;
    uint32_t file_size;
} DedupHttpCtx;

static void dedup_tx(void *ctx, const uint8_t *d, size_t n) { sim_tx(((DedupHttpCtx *)ctx)->env, d, n); }
static void dedup_baud(void *ctx, uint32_t b) { sim_set_baud(((DedupHttpCtx *)ctx)->env, b); }
static void dedup_rel(void *ctx, uint8_t r) { sim_on_release(((DedupHttpCtx *)ctx)->env, r); }
static int dedup_http(void *ctx, const char *path, uint32_t offset,
                      uint8_t *dst, size_t len, uint32_t *out_total)
{
    DedupHttpCtx *c = (DedupHttpCtx *)ctx;
    (void)path;
    if (out_total) *out_total = c->file_size;
    if (offset >= c->file_size) return 0;
    size_t n = c->file_size - offset;
    if (n > len) n = len;
    memcpy(dst, c->file_data + offset, n);
    return (int)n;
}

static void test_fat_multisector_dedup(void)
{
    /* Verify that saving a ROM to SD when sector 0 has an earlier 0xE5 deleted slot
     * and sector 1 already contains that 8.3 filename updates sector 1 in place
     * without creating a duplicate FAT directory entry! */
    SimEnv env;
    DedupHttpCtx hc;
    memset(&env, 0, sizeof(env));
    memset(&hc, 0, sizeof(hc));
    hc.env = &env;

    /* Build a FAT16 image with 2-sector root dir (32 slots):
     * LBA 0: VBR (rsvd=1, nfats=2, fat_sz=2, root_ents=32 -> root_lba=5, root_secs=2, data_lba=7) */
    env.sd_sectors = 64u;
    env.sd_img = (uint8_t *)calloc(env.sd_sectors, 512u);
    assert(env.sd_img != NULL);
    uint8_t *vbr = env.sd_img;
    wr16(vbr + 11u, 512u);
    vbr[13] = 2u; /* 2 sectors/cluster = 1 KiB */
    wr16(vbr + 14u, 1u);
    vbr[16] = 2u;
    wr16(vbr + 17u, 32u); /* 2 root dir sectors: LBA 5 and LBA 6 */
    wr16(vbr + 22u, 2u);
    wr16(vbr + 510u, 0xAA55u);
    /* FAT1 (LBA 1) + FAT2 (LBA 3): reserve clusters 0,1 and allocate cluster 2 for existing UZWB0001.UZE */
    for (int f = 0; f < 2; ++f) {
        uint8_t *fat = env.sd_img + (size_t)(1 + f * 2) * 512u;
        wr16(fat + 0u, 0xFFF8u);
        wr16(fat + 2u, 0xFFFFu);
        wr16(fat + 4u, 0xFFFFu); /* cluster 2 = EOF */
    }
    /* Root sector 0 (LBA 5): slot 0 = deleted (0xE5), slots 1..15 = dummy non-UZE files */
    uint8_t *rsec0 = env.sd_img + 5u * 512u;
    rsec0[0] = 0xE5u;
    for (uint8_t i = 1u; i < 16u; ++i) {
        uint8_t *e = rsec0 + (size_t)i * 32u;
        memset(e, ' ', 11u);
        e[0] = 'D'; e[1] = (uint8_t)('A' + i); e[8] = 'T'; e[9] = 'X'; e[10] = 'T';
        e[11] = 0x20u;
    }
    /* Root sector 1 (LBA 6): slot 0 = existing UZWB0001.UZE at cluster 2 (size 1024) */
    uint8_t *rsec1 = env.sd_img + 6u * 512u;
    memcpy(rsec1, "UZWB0001UZE", 11u);
    rsec1[11] = 0x20u;
    wr16(rsec1 + 26u, 2u);
    wr32(rsec1 + 28u, 1024u);
    uint8_t *c2 = env.sd_img + 7u * 512u;
    memcpy(c2, "UZEBOX", 6u);
    wr32(c2 + 8u, 512u);
    memcpy(c2 + 14u, "UzeNetWhiteBoard", 16u);

    uint8_t new_uze[1024];
    memset(new_uze, 0x5Au, sizeof(new_uze));
    memcpy(new_uze, "UZEBOX", 6u);
    wr32(new_uze + 8u, 512u);
    memcpy(new_uze + 14u, "UzeNetWhiteBoard", 16u);
    hc.file_data = new_uze;
    hc.file_size = sizeof(new_uze);

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = dedup_tx; io.set_baud = dedup_baud; io.on_release = dedup_rel;
    io.http_get_range = dedup_http;
    io.ctx = &hc;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);

    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.host.rom_count == 1u);

    /* Force full-root scan path (as on Xtensa/BL6_COMPACT_ROMS when existing entry wasn't pre-indexed):
     * start online save of UZWB0001.UZE with local_idx forced to 0xFF */
    uint8_t cat[BL6_RUCAT3_HEADER_LEN + BL6_RUCAT3_RECORD_LEN];
    memset(cat, 0, sizeof(cat));
    memcpy(cat, BL6_RUCAT3_MAGIC, 8u);
    wr16(cat + 8u, 1u);
    uint8_t *r0 = cat + BL6_RUCAT3_HEADER_LEN;
    memcpy(r0, "UZWB0001", 8u);
    wr32(r0 + 16u, sizeof(new_uze));
    memcpy(r0 + 22u, "UZWB0001.UZE", 12u);
    memcpy(r0 + 35u, "UzeNetWhiteBoard", 16u);
    assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 1);
    env.host.online[0].local_idx = 0xFFu; /* Force full-root directory scan! */
    assert(un_boot6_start_online_download(&env.host, 0u, true, false));
    for (int t = 0; t < 8 && env.host.phase != BL6_PHASE_UI; ++t) {
        sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    }
    assert(env.host.net_dl_ok == 1u && env.host.net_dl_err == 0u);
    /* Sector 0 slot 0 MUST still be 0xE5 (no duplicate created!), and sector 1 slot 0 updated to cluster 3! */
    assert(rsec0[0] == 0xE5u);
    assert(memcmp(rsec1, "UZWB0001UZE", 11u) == 0);
    assert(rd16(rsec1 + 26u) == 3u);
    /* Old cluster 2 freed in both FAT1 & FAT2! */
    assert(rd16(env.sd_img + 1u * 512u + 4u) == 0u);
    assert(rd16(env.sd_img + 3u * 512u + 4u) == 0u);
    /* Exactly 1 ROM found on rescan! */
    assert(env.host.rom_count == 1u);
    free(env.sd_img);
}

static void test_net_local_boot_and_hdr_crc_match(void)
{
    SimEnv env;
    memset(&env, 0, sizeof(env));
    env.sd_sectors = 64u;
    env.sd_img = (uint8_t *)calloc(env.sd_sectors, 512u);
    assert(env.sd_img != NULL);

    /* FAT16 image with two same-size .UZE files (different .UZE header CRC32 @ 0x14E) */
    uint8_t *vbr = env.sd_img;
    wr16(vbr + 11u, 512u);
    vbr[13] = 2u; /* 2 sec/cluster */
    wr16(vbr + 14u, 1u);
    vbr[16] = 2u;
    wr16(vbr + 17u, 16u);
    wr16(vbr + 19u, (uint16_t)env.sd_sectors);
    wr16(vbr + 22u, 1u);
    wr16(vbr + 510u, 0xAA55u);
    wr16(env.sd_img + 512u + 4u, 0xFFFFu); /* cluster 2 EOF */
    wr16(env.sd_img + 512u + 6u, 0xFFFFu); /* cluster 3 EOF */
    memcpy(env.sd_img + 1024u, env.sd_img + 512u, 512u);

    uint8_t *rdir = env.sd_img + 3u * 512u;
    memcpy(rdir + 0u, "UNOS    UZE", 11u); rdir[11] = 0x20u; wr16(rdir + 26u, 2u); wr32(rdir + 28u, 1024u);
    memcpy(rdir + 32u, "GAME    UZE", 11u); rdir[32u + 11u] = 0x20u; wr16(rdir + 32u + 26u, 3u); wr32(rdir + 32u + 28u, 1024u);

    uint8_t *h0 = env.sd_img + 4u * 512u; /* cluster 2 = LBA 4 */
    memcpy(h0, "UZEBOX", 6u); wr32(h0 + 8u, 512u); memcpy(h0 + 14u, "UNOS", 4u); wr32(h0 + 0x14Eu, 0xBF2A1FBEu);
    uint8_t *h1 = env.sd_img + 6u * 512u; /* cluster 3 = LBA 6 */
    memcpy(h1, "UZEBOX", 6u); wr32(h1 + 8u, 512u); memcpy(h1 + 14u, "GAME", 4u); wr32(h1 + 0x14Eu, 0xA1B2C3D4u);

    UnBoot6Io io;
    memset(&io, 0, sizeof(io));
    io.tx = sim_tx;
    io.set_baud = sim_set_baud;
    io.on_release = sim_on_release;
    io.ctx = &env;
    un_boot6_init(&env.host, &io, BL6_BAUD_CFG_1790K);
    env.host.auto_flash_single = 0u;
    const uint8_t probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };
    un_boot6_feed(&env.host, probe, sizeof(probe));
    env.tx_len = 0;
    sim_send_tick(&env, BL6_FLAG_SD_OK, 0u, 0u);
    assert(env.host.rom_count == 2u);

    uint8_t cat[BL6_RUCAT3_HEADER_LEN + 2u * BL6_RUCAT3_RECORD_LEN];
    memset(cat, 0, sizeof(cat));
    memcpy(cat, BL6_RUCAT3_MAGIC, 8u);
    wr16(cat + 8u, 2u);
    uint8_t *e0 = cat + BL6_RUCAT3_HEADER_LEN;
    memcpy(e0, "UNOS0002", 8u); wr32(e0 + 8u, 25u); wr32(e0 + 12u, 0x41A865E2u); wr32(e0 + 16u, 1024u);
    e0[21] = BL6_RUCAT_META_VALID | BL6_RUCAT_META_HDR_CRC;
    memcpy(e0 + 22u, "UNOS.UZE", 8u); memcpy(e0 + 35u, "UNOS", 4u);
    uint8_t *e1 = e0 + BL6_RUCAT3_RECORD_LEN;
    memcpy(e1, "GAME0001", 8u); wr32(e1 + 8u, 1u); wr32(e1 + 12u, 0xA1B2C3D4u); wr32(e1 + 16u, 1024u);
    e1[21] = BL6_RUCAT_META_VALID | BL6_RUCAT_META_HDR_CRC;
    memcpy(e1 + 22u, "GAME.UZE", 8u); memcpy(e1 + 35u, "GAME", 4u);

    assert(un_boot6_parse_rucat3(&env.host, cat, sizeof(cat)) == 2);
    /* UNOS has same size (1024) but different header CRC -> UPD immediately! */
    assert(env.host.online[0].local_idx < 2u && env.host.online[0].update_avail == 1u);
    /* GAME has same size AND same header CRC -> OK! */
    assert(env.host.online[1].local_idx < 2u && env.host.online[1].update_avail == 0u);

    /* Pressing A on [NET] GAME (OK) must boot locally via OP_BOOT_SD with zero HTTP calls! */
    env.host.view_mode = BL6_VIEW_ONLINE;
    env.host.online_sel_idx = 1u;
    sim_send_tick(&env, BL6_FLAG_SD_OK, BL6_BTN_A, 0u);
    assert(env.released == 1u && env.release_reason == BL6_RELEASE_BOOT_SD);
    assert(env.boot_sd_cluster == 3u);
    free(env.sd_img);
}

int main(void)
{
    test_crc16_and_rle();
    test_fat16_ui_navigation_and_boot_sd();
    test_fat32_and_snes_mouse();
    test_direct_flash_60k_and_sd_write();
    test_online_rucat3_and_tunnel5();
    test_uzenet_theme_and_settings_window();
    test_bl5_parity_and_advanced_features();
    test_ps2_keyboard_navigation_and_jump();
    test_return_to_unos_hook();
    test_lan_dev_push_direct_and_sd();
    test_eeprom_safe_delay_and_sd_crc_settings();
    test_hw_99k_pacing_and_multifat32_sd_writer();
    test_live_players_tab_badges_and_join();
    test_unos_integration();
    test_bl6_v2_pa7_telemetry_filters_uzfc_delta_spectate();
    test_uze_peripherals_and_async_live();
    test_sd_hotplug_mouse_double_init_and_swap();
    test_pa7_60hz_cursor_inject_and_repeat();
    test_blank_prog_active_video_pacing_guard();
    test_fat_multisector_dedup();
    test_net_local_boot_and_hdr_crc_match();
    printf("PASS: un_boot6_host (BL6 v6.0+PA7+Telemetry+OnlineFilters+UZFC+Delta+Spectate+Periph+AsyncLive+SDHotPlug+60HzCur+FatDedup+NetLocalBootCrc; sizeof=%zu B)\n",
           sizeof(UnBoot6Host));
    return 0;
}
