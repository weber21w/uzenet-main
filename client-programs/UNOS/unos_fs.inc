/*
 * UNOS — Resizable Single-File Container Filesystem (UNOSFS v1)
 *
 * Just like UzeSID's container file, UNOSFS stores up to 48 files inside ONE
 * fixed-size container without cluttering the SD card FAT root:
 *   - Backend 1 (preferred if present on SD): SD:/UNOSFS.IMG (via BL5 CMD17 + CMD24 write!)
 *   - Backend 2 (automatic fallback / web emu): ESP8266 4 MiB Flash @ 0x010000 (up to 3.9 MiB!)
 *
 * Layout (4 KiB blocks):
 *   Block 0 (0x0000..0x0FFF):
 *     [0..15]     Superblock: magic "UNFS", ver=1, total_blocks (u16), file_cnt (u8), pad,
 *                             alloc_bitmap[128] (up to 1024 blocks = 4 MiB!)
 *     [256..1791] 48 x 32-byte UnfsEntry directory records:
 *                 name[13], type (FS_TYPE_*), flags, pad, start_blk (u16), blk_cnt (u16), size (u32), rsvd[8]
 *   Blocks 1..(total_blocks-1):
 *     Contiguous file data blocks (4 KiB each).
 *
 * Resizable from inside UNOS via CLI `fs resize <KB>` (64 KB .. 3840 KB)!
 * On SD:/UNOSFS.IMG, shrinking/growing updates the UNOSFS superblock AND updates
 * UNOSFS.IMG's FAT16/FAT32 directory size & cluster chain safely when contiguous.
 */

#define UNFS_MAGIC        0x53464E55ul /* "UNFS" */
#define UNFS_BLK_SZ       4096u
#define UNFS_MAX_FILES      48u
#define UNFS_MAX_BLOCKS    960u        /* 3,840 KiB max */
#define UNFS_FLASH_BASE   0x004000ul   /* +16 KiB inside UNOS.UZE fixed SD save region */
#define UNFS_SUPER_SPI    0x8800u      /* 2 KiB cached superblock + dir in SPI RAM Bank 1 */
#define UNFS_DATA_SPI     0x9000u      /* 4 KiB staging buffer in SPI RAM Bank 1 */

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t total_blocks; /* Total 4 KiB blocks (incl. block 0) */
    uint8_t  file_count;
    uint8_t  flags;
    uint16_t reserved;
    uint8_t  bitmap[128];  /* 1 bit per 4 KiB block (up to 1024 blocks = 4 MiB) */
} UnfsSuper; /* 140 bytes */

typedef struct {
    char     name[13];     /* 8.3 uppercase */
    uint8_t  type;         /* FS_TYPE_TXT, FS_TYPE_UAPP, FS_TYPE_BMP, etc. */
    uint16_t start_blk;    /* First 4 KiB block (1..total_blocks-1) */
    uint16_t blk_cnt;      /* Allocated 4 KiB blocks */
    uint32_t size;         /* File byte length */
    uint8_t  reserved[10];
} UnfsEntry; /* 32 bytes */

static uint8_t  unfs_mounted = 0u;     /* 0=no, 1=ESP Flash, 2=SD UNOSFS.IMG */
static uint16_t unfs_total_blks = 64u; /* Default 256 KiB */
static uint16_t unfs_used_blks = 1u;
static uint8_t  unfs_file_cnt = 0u;
static uint8_t  fs_drive_unfs = 0u;    /* 0=SD:/, 1=U:/ (UNOSFS) */

/* Low-level SD single-sector write (CMD24) with N_WR spacer + BootLib CRC16 at 3.58 MHz */
static uint8_t sd_write_sector(const mb_sdc_t *sd, uint32_t lba, const uint8_t *buf) __attribute__((noinline));
static uint8_t sd_write_sector(const mb_sdc_t *sd, uint32_t lba, const uint8_t *buf) {
    uint8_t sreg = SREG;
    cli();
    SPCR = _BV(MSTR) | _BV(SPE) | _BV(SPR0);
    SPSR = _BV(SPI2X);
    uint32_t arg = (sd->flags & 0x02u) ? lba : (lba << 9);
    uint8_t r = MBSD_Command(24u, arg);
    if (r != 0x00u) { MBSD_Release(); spi_restore_fast(); SREG = sreg; return 1u; }
    (void)spi_xfer(0xFFu); /* Mandatory N_WR >= 1 byte between R1 and data token */
    (void)spi_xfer(0xFEu); /* CMD24 start block token */
    uint16_t crc = 0u;
    for (uint16_t i = 0; i < 512u; i++) {
        uint8_t b = buf[i];
        (void)spi_xfer(b);
        crc = MBSD_CRC16_Byte(crc, b);
    }
    (void)spi_xfer((uint8_t)(crc >> 8));
    (void)spi_xfer((uint8_t)(crc & 0xFFu));
    uint8_t resp = (uint8_t)(spi_xfer(0xFFu) & 0x1Fu);
    if (resp == 0x05u) {
        uint16_t wait = 65000u;
        while (wait-- && spi_xfer(0xFFu) != 0xFFu) {}
    }
    MBSD_Release();
    spi_restore_fast();
    SREG = sreg;
    return (uint8_t)(resp != 0x05u);
}

/* Unified VBLANK-safe FAT-file byte-slice R/W (handles UNOS.UZE save region & UNOSFS.IMG!) */
static uint8_t sd_file_io(uint32_t clus, uint16_t base_sec, uint8_t is_wr, uint32_t off,
                          void *ram_buf, uint16_t spi_addr, uint16_t len) __attribute__((noinline));
static uint8_t sd_file_io(uint32_t clus, uint16_t base_sec, uint8_t is_wr, uint32_t off,
                          void *ram_buf, uint16_t spi_addr, uint16_t len) {
    if (!clus || !MBFS_HasLoader()) return 0u;
    extern volatile uint8_t sync_phase;
    if (uos_coproc_ready) { SetRenderingParameters(FIRST_RENDER_LINE, 0); while (sync_phase == 3u) {} uos_spi_video_request = 0u; uos_spi_video_active = 0u; }
    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
    mb_sdc_t sd;
    uint8_t ok = 0u;
    if (sd_mount_bl5(&sd) != 0u) goto done;
    MBFS_Select_Cluster(&sd, clus);
    uint16_t skip = (uint16_t)(base_sec + (uint16_t)(off >> 9));
    while (skip--) { if (MBFS_Next_Sector(&sd) != 0u) goto done; }
    uint16_t pos = 0u;
    while (pos < len) {
        uint16_t so = (uint16_t)((off + pos) & 511u);
        uint16_t n = (uint16_t)(512u - so);
        if (n > (uint16_t)(len - pos)) n = (uint16_t)(len - pos);
        uint32_t lba = MBFS_Get_Sector(&sd);
        if (!is_wr || so != 0u || n < 512u) {
            if (MBFS_Read_Sector(&sd) != 0u) goto done;
        }
        MBSD_Release();
        if (is_wr) {
            if (ram_buf) memcpy(rx_buf + so, (const uint8_t *)ram_buf + pos, n);
            else         UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_addr + pos), rx_buf + so, n);
            DDRA |= _BV(PA4); PORTA |= _BV(PA4);
            if (sd_write_sector(&sd, lba, rx_buf) != 0u) goto done;
        } else {
            if (ram_buf) memcpy((uint8_t *)ram_buf + pos, rx_buf + so, n);
            else         UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_addr + pos), rx_buf + so, n);
            DDRA |= _BV(PA4); PORTA |= _BV(PA4);
        }
        pos = (uint16_t)(pos + n);
        if (pos < len && MBFS_Next_Sector(&sd) != 0u) goto done;
    }
    ok = 1u;
done:
    if (!ok) unos_sd.csize = 0u;
    if (uos_coproc_ready) sd_end_io(); else MBSD_Release();
    return ok;
}

/* Probe UNOS.UZE UNPK sector 121 for concatenated SD save region + UNAS asset pack */
static void sd_save_probe(void) {
    coproc_flash_ok = 0u; unos_save_sec = 0u; unos_save_secs = 0u; assets_loaded = 0u;
    uint8_t hdr[14];
    if (sd_file_io(unos_rom_clus, 121u, 0u, 0ul, hdr, 0u, 14u) && memcmp_P(hdr, PSTR("UNPK"), 4u) == 0) {
        uint16_t ss = rd_u16_le(hdr + 6u), sc = rd_u16_le(hdr + 8u);
        uint16_t asec = rd_u16_le(hdr + 10u), alen = rd_u16_le(hdr + 12u);
        if (ss >= 122u && sc >= 32u) { unos_save_sec = ss; unos_save_secs = sc; coproc_flash_ok = 1u; }
        if (asec >= 122u && alen >= ASSET_TOTAL_BYTES &&
            sd_file_io(unos_rom_clus, asec, 0u, 0ul, NULL, ASSET_SPI_ADDR, ASSET_TOTAL_BYTES)) {
            uint8_t tag[4];
            UosSpiRead(DOC_SPI_BANK, ASSET_SPI_ADDR, tag, 4u);
            if (memcmp_P(tag, PSTR("UNAS"), 4u) == 0) assets_loaded = 1u;
        }
    }
}

static uint8_t coproc_flash_io(uint8_t is_wr, uint32_t off, void *ram_buf, uint16_t spi_addr, uint16_t len) {
    if (!coproc_flash_ok || (uint16_t)((off + len + 511ul) >> 9) > unos_save_secs) return 0u;
    return sd_file_io(unos_rom_clus, unos_save_sec, is_wr, off, ram_buf, spi_addr, len);
}

static uint8_t unfs_raw_io(uint8_t is_wr, uint32_t off, uint16_t spi_adr, uint16_t len) __attribute__((noinline));
static uint8_t unfs_raw_io(uint8_t is_wr, uint32_t off, uint16_t spi_adr, uint16_t len) {
    if (unfs_mounted == 2u) return sd_file_io(unfs_sd_clus, 0u, is_wr, off, NULL, spi_adr, len);
    if (unfs_mounted == 1u) return coproc_flash_io(is_wr, UNFS_FLASH_BASE + off, NULL, spi_adr, len);
    return 0u;
}
#define unfs_raw_read(off, dst, len)  unfs_raw_io(0u, (off), (dst), (len))
#define unfs_raw_write(off, src, len) unfs_raw_io(1u, (off), (src), (len))

static void unfs_recount_used(void) __attribute__((noinline));
static void unfs_recount_used(void) {
    UnfsSuper *sb = (UnfsSuper *)tx_buf;
    UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    unfs_total_blks = sb->total_blocks;
    unfs_file_cnt = sb->file_count;
    uint16_t u = 0u;
    for (uint16_t b = 0; b < sb->total_blocks && b < UNFS_MAX_BLOCKS; b++) {
        if (sb->bitmap[b >> 3] & (uint8_t)(1u << (b & 7u))) u++;
    }
    unfs_used_blks = u;
}

static uint8_t unfs_flush_meta(void) {
    return unfs_raw_write(0ul, UNFS_SUPER_SPI, 2048u);
}

static void unfs_format(uint16_t total_blks) __attribute__((noinline));
static void unfs_format(uint16_t total_blks) {
    if (total_blks < 8u) total_blks = 8u;
    if (total_blks > UNFS_MAX_BLOCKS) total_blks = UNFS_MAX_BLOCKS;
    if (total_blks > (uint16_t)unfs_sd_max_blks) total_blks = (uint16_t)unfs_sd_max_blks;
    /* Zero 2 KiB superblock + dir table in SPI RAM Bank 1 */
    memset(tx_buf, 0, 64u);
    for (uint16_t o = 0; o < 2048u; o += 64u) {
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(UNFS_SUPER_SPI + o), tx_buf, 64u);
    }
    UnfsSuper *sb = (UnfsSuper *)tx_buf;
    memset(sb, 0, sizeof(*sb));
    sb->magic = UNFS_MAGIC;
    sb->version = 1u;
    sb->total_blocks = total_blks;
    sb->bitmap[0] = 0x01u; /* Block 0 reserved for metadata */
    UosSpiWrite(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    unfs_recount_used();
    (void)unfs_flush_meta();
}

static void unfs_seed_default_files(void);

static void unfs_mount(void) __attribute__((noinline));
static void unfs_mount(void) {
    unfs_mounted = 0u;
    /* 1. Optional standalone SD:/UNOSFS.IMG detected during sd_load_dir() */
    if (unfs_sd_clus >= 2ul && unfs_sd_max_blks >= 8u) {
        unfs_mounted = 2u;
    } else if (coproc_flash_ok && unos_save_secs > 32u) {
        /* 2. Default: embedded 256 KiB U:/ container concatenated inside UNOS.UZE on SD! */
        unfs_sd_max_blks = (uint16_t)((unos_save_secs - 32u) >> 3);
        if (unfs_sd_max_blks >= 8u) unfs_mounted = 1u;
    }
    if (!unfs_mounted) return;

    /* Load superblock + 48-entry table (2 KiB) into SPI RAM Bank 1 */
    if (unfs_raw_read(0ul, UNFS_SUPER_SPI, 2048u)) {
        UnfsSuper *sb = (UnfsSuper *)tx_buf;
        UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
        if (sb->magic == UNFS_MAGIC && sb->version == 1u &&
            sb->total_blocks >= 8u && sb->total_blocks <= (uint16_t)unfs_sd_max_blks) {
            unfs_recount_used();
            return;
        }
    }
    /* First boot: format container & seed starter HELLO.C */
    unfs_format((uint16_t)unfs_sd_max_blks);
    unfs_seed_default_files();
}

static int8_t unfs_find(const char *name, UnfsEntry *out) __attribute__((noinline));
static int8_t unfs_find(const char *name, UnfsEntry *out) {
    UnfsEntry e;
    for (uint8_t i = 0; i < UNFS_MAX_FILES; i++) {
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(UNFS_SUPER_SPI + 256u + (uint16_t)i * sizeof(e)), &e, sizeof(e));
        if (e.name[0] && ci_eq_ram(e.name, name)) {
            if (out) *out = e;
            return (int8_t)i;
        }
    }
    return -1;
}

static uint8_t unfs_delete(const char *name) __attribute__((noinline));
static uint8_t unfs_delete(const char *name) {
    if (!unfs_mounted) return 0u;
    UnfsEntry e;
    int8_t idx = unfs_find(name, &e);
    if (idx < 0) return 0u;
    UnfsSuper *sb = (UnfsSuper *)tx_buf;
    UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    for (uint16_t b = e.start_blk; b < (uint16_t)(e.start_blk + e.blk_cnt) && b < UNFS_MAX_BLOCKS; b++) {
        sb->bitmap[b >> 3] &= (uint8_t)~(1u << (b & 7u));
    }
    if (sb->file_count) sb->file_count--;
    memset(&e, 0, sizeof(e));
    UosSpiWrite(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(UNFS_SUPER_SPI + 256u + (uint16_t)idx * sizeof(e)), &e, sizeof(e));
    unfs_recount_used();
    return unfs_flush_meta();
}

/* Write a file (up to 4096 B) from SPI RAM Bank 1 `spi_src` into UNOSFS container */
static uint8_t unfs_write_file_spi(const char *name, uint8_t type, uint16_t spi_src, uint16_t len) __attribute__((noinline));
static uint8_t unfs_write_file_spi(const char *name, uint8_t type, uint16_t spi_src, uint16_t len) {
    if (!unfs_mounted || !name[0]) return 0u;
    (void)unfs_delete(name);
    UnfsSuper *sb = (UnfsSuper *)tx_buf;
    UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    uint16_t need = (uint16_t)((len + UNFS_BLK_SZ - 1u) / UNFS_BLK_SZ);
    if (!need) need = 1u;

    /* Find free contiguous run of `need` blocks */
    uint16_t run = 0u, start = 0u;
    for (uint16_t b = 1u; b < sb->total_blocks; b++) {
        if (!(sb->bitmap[b >> 3] & (uint8_t)(1u << (b & 7u)))) {
            if (!run) start = b;
            if (++run >= need) break;
        } else run = 0u;
    }
    if (run < need) return 0u;

    /* Find free directory slot */
    int8_t slot = -1;
    UnfsEntry e;
    for (uint8_t i = 0; i < UNFS_MAX_FILES; i++) {
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(UNFS_SUPER_SPI + 256u + (uint16_t)i * sizeof(e)), &e, sizeof(e));
        if (!e.name[0]) { slot = (int8_t)i; break; }
    }
    if (slot < 0) return 0u;

    /* Write file data blocks (may use tx_buf/rx_buf, so reload superblock after!) */
    if (!unfs_raw_write((uint32_t)start * UNFS_BLK_SZ, spi_src, len)) return 0u;

    /* Commit allocation bitmap + directory entry */
    UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    for (uint16_t b = start; b < (uint16_t)(start + need); b++) {
        sb->bitmap[b >> 3] |= (uint8_t)(1u << (b & 7u));
    }
    sb->file_count++;
    memset(&e, 0, sizeof(e));
    for (uint8_t i = 0; i < 12u && name[i]; i++) {
        char c = name[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        e.name[i] = c;
    }
    e.type = type;
    e.start_blk = start;
    e.blk_cnt = need;
    e.size = len;
    UosSpiWrite(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(UNFS_SUPER_SPI + 256u + (uint16_t)slot * sizeof(e)), &e, sizeof(e));
    unfs_recount_used();
    return unfs_flush_meta();
}

static uint16_t unfs_read_file_spi(const char *name, uint16_t spi_dst, uint16_t max_len) __attribute__((noinline));
static uint16_t unfs_read_file_spi(const char *name, uint16_t spi_dst, uint16_t max_len) {
    UnfsEntry e;
    if (!unfs_mounted || unfs_find(name, &e) < 0) return 0u;
    uint16_t n = (e.size > max_len) ? max_len : (uint16_t)e.size;
    if (!n) return 0u;
    if (!unfs_raw_read((uint32_t)e.start_blk * UNFS_BLK_SZ, spi_dst, n)) return 0u;
    return n;
}

/* Resize UNOSFS container from inside UNOS (in KiB, e.g. 64..3840) */
static uint8_t unfs_resize_kb(uint16_t kb) __attribute__((noinline));
static uint8_t unfs_resize_kb(uint16_t kb) {
    if (!unfs_mounted) return 0u;
    uint16_t new_blks = (uint16_t)((kb + 3u) >> 2);
    if (new_blks < 8u) new_blks = 8u;
    if (new_blks > UNFS_MAX_BLOCKS) new_blks = UNFS_MAX_BLOCKS;
    if (new_blks > (uint16_t)unfs_sd_max_blks) return 0u;

    UnfsSuper *sb = (UnfsSuper *)tx_buf;
    UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    /* Refuse to shrink below highest allocated block */
    for (uint16_t b = new_blks; b < sb->total_blocks; b++) {
        if (sb->bitmap[b >> 3] & (uint8_t)(1u << (b & 7u))) return 0u;
    }
    sb->total_blocks = new_blks;
    UosSpiWrite(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
    unfs_recount_used();
    return unfs_flush_meta();
}

/* Populate Files window cache (FS_SPI_ADDR) from U:/ (UNOSFS container) */
static void unfs_list_to_files(void) __attribute__((noinline));
static void unfs_list_to_files(void) {
    fs_count = 0u;
    files_sel = 0u;
    files_scroll = 0u;
    strcpy_P(fs_cur_path, unfs_mounted == 2u ? PSTR("U:/ (UNOSFS.IMG)") : PSTR("U:/ (UNOS.UZE)"));
    if (!unfs_mounted) return;
    UnfsEntry ue;
    for (uint8_t i = 0; i < UNFS_MAX_FILES && fs_count < FS_MAX_FILES; i++) {
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(UNFS_SUPER_SPI + 256u + (uint16_t)i * sizeof(ue)), &ue, sizeof(ue));
        if (!ue.name[0]) continue;
        FsEntry fe;
        memset(&fe, 0, sizeof(fe));
        memcpy(fe.name, ue.name, 13u);
        fe.type = ue.type;
        fe.size = (ue.size > 65535ul) ? 65535u : (uint16_t)ue.size;
        fe.target = (uint8_t)(0x80u | i); /* Bit 7 => lives in UNOSFS! */
        fe.cluster = ue.start_blk;
        fs_write_entry(fs_count++, &fe);
    }
}

/* Seed starter HELLO.C inside fresh UNOSFS container */
static const char hello_c_pgm[] PROGMEM =
    "int main(){int s=0;int i=1;while(i<=10){s=s+i;i=i+1;}return s;}\n";

static void unfs_seed_default_files(void) __attribute__((noinline));
static void unfs_seed_default_files(void) {
    char nm[10]; strcpy_P(nm, PSTR("HELLO.C"));
    uint16_t n = (uint16_t)strlen_P(hello_c_pgm);
    memcpy_P(rx_buf, hello_c_pgm, n + 1u);
    UosSpiWrite(DOC_SPI_BANK, UNFS_DATA_SPI, rx_buf, n + 1u);
    (void)unfs_write_file_spi(nm, FS_TYPE_TXT, UNFS_DATA_SPI, n);
}
