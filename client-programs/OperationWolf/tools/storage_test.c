/* Exact root lookup versus generic open on sparse FAT16/FAT32 fixtures. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pff.h"
#include "diskio.h"

static int fat32, missing, attributes, io_failure, not_ready;
static void word(BYTE *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void dword(BYTE *p, DWORD v) {
    for (int i = 0; i < 4; ++i) p[i] = v >> (8 * i);
}
DSTATUS disk_initialize(void) { return not_ready ? STA_NOINIT : 0; }
DRESULT disk_readp(BYTE *out, DWORD sector, UINT offset, UINT count) {
    BYTE b[512] = {0};
    DWORD root = fat32 ? 632 : 41;
    if (io_failure && sector == root) return RES_ERROR;
    if (!sector) {
        word(b + 11, 512); b[13] = 1; word(b + 14, fat32 ? 32 : 1); b[16] = 1;
        word(b + 17, fat32 ? 0 : 32);
        if (fat32) {
            dword(b + 32, 70000); dword(b + 36, 600); dword(b + 44, 2);
            memcpy(b + 82, "FAT32   ", 8);
        } else {
            word(b + 19, 10000); word(b + 22, 40); memcpy(b + 54, "FAT16   ", 8);
        }
        b[510] = 0x55; b[511] = 0xaa;
    } else if (fat32 && sector == 32) {
        dword(b + 8, 3); dword(b + 12, 0x0fffffff); dword(b + 16, 0x0fffffff);
    } else if (!fat32 && sector == 1) {
        word(b + 4, 0xffff);
    } else if (sector == root) {
        /* Force FAT16's second root sector / FAT32's next root cluster. */
        for (int i = 0; i < 16; ++i) {
            memcpy(b + i * 32, "OTHER   BIN", 11); b[i * 32 + 11] = 0x20;
        }
    } else if (sector == root + 1) {
        memcpy(b, missing ? "MISSING UZE" : "OPWOLF  UZE", 11);
        b[11] = attributes; word(b + 26, fat32 ? 4 : 2); dword(b + 28, 3);
    } else if (sector == (DWORD)(fat32 ? 634 : 43)) {
        memcpy(b, "UZE", 3);
    }
    assert(out && offset + count <= sizeof b);
    memcpy(out, b + offset, count);
    return RES_OK;
}

int main(void) {
    FATFS fs;
    BYTE data[3]; UINT count;
    for (fat32 = 0; fat32 < 2; ++fat32) {
        not_ready = 1;
        assert(pf_mount(&fs) == FR_NOT_READY);
        assert(pf_open_root_sfn("OPWOLF  UZE") == FR_NOT_ENABLED);
        not_ready = 0;
        missing = io_failure = 0; attributes = 0x20;
        assert(pf_mount(&fs) == FR_OK);
        assert(fs.fs_type == (fat32 ? FS_FAT32 : FS_FAT16));
        assert(pf_open_root_sfn("OPWOLF  UZE") == FR_OK);
        assert(fs.fsize == 3 && fs.org_clust == (CLUST)(fat32 ? 4 : 2));
        assert(pf_read(data, 3, &count) == FR_OK && count == 3 && !memcmp(data, "UZE", 3));
        assert(pf_open("OPWOLF.UZE") == FR_OK);
        assert(pf_lseek(1) == FR_OK);
        assert(pf_read(data, 2, &count) == FR_OK && count == 2 && !memcmp(data, "ZE", 2));
        missing = 1;
        assert(pf_open_root_sfn("OPWOLF  UZE") == FR_NO_FILE && !fs.flag);
        missing = 0; attributes = 0x10;
        assert(pf_open_root_sfn("OPWOLF  UZE") == FR_NO_FILE && !fs.flag);
        attributes = 0x08;
        assert(pf_open_root_sfn("OPWOLF  UZE") == FR_NO_FILE && !fs.flag);
        attributes = 0x20; io_failure = 1;
        assert(pf_open_root_sfn("OPWOLF  UZE") == FR_DISK_ERR && !fs.flag);
    }
    puts("FAT16/FAT32 root lookup, chained directory, read/seek and error fixtures passed");
    return 0;
}
