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
#define UNFS_FLASH_BASE   0x010000ul   /* Starts at 64 KiB in ESP 4 MiB Flash */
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
static uint32_t unfs_sd_start_lba = 0ul;
static uint32_t unfs_sd_max_blks = 0ul;
static uint32_t unfs_sd_dir_lba = 0ul;
static uint16_t unfs_sd_dir_off = 0u;

/* Low-level SD single-sector write (CMD24) for SD:/UNOSFS.IMG persistence */
static uint8_t sd_write_sector(const mb_sdc_t *sd, uint32_t lba, const uint8_t *buf) __attribute__((noinline));
static uint8_t sd_write_sector(const mb_sdc_t *sd, uint32_t lba, const uint8_t *buf) {
    uint8_t sreg = SREG;
    cli();
    uint32_t arg = (sd->flags & 0x02u) ? lba : (lba << 9);
    uint8_t r = MBSD_Command(24u, arg);
    if (r != 0x00u) { MBSD_Release(); SREG = sreg; return 1u; }
    SPDR = 0xFEu; while (!(SPSR & _BV(SPIF))) {}
    for (uint16_t i = 0; i < 512u; i++) {
        SPDR = buf[i]; while (!(SPSR & _BV(SPIF))) {}
    }
    SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {}
    uint8_t resp = (uint8_t)(SPDR & 0x1Fu);
    uint16_t wait = 60000u;
    while (wait--) {
        SPDR = 0xFFu; while (!(SPSR & _BV(SPIF))) {}
        if (SPDR != 0x00u) break;
    }
    MBSD_Release();
    SREG = sreg;
    return (uint8_t)(resp != 0x05u);
}

/* Read or write byte slice within UNOSFS container (SD UNOSFS.IMG or ESP Flash) */
static uint8_t unfs_raw_io(uint8_t is_wr, uint32_t off, uint16_t spi_adr, uint16_t len) __attribute__((noinline));
static uint8_t unfs_raw_io(uint8_t is_wr, uint32_t off, uint16_t spi_adr, uint16_t len) {
    if (unfs_mounted == 2u) {
        DDRA |= _BV(PA4); PORTA |= _BV(PA4);
        mb_sdc_t sd;
        if (sd_mount_bl5(&sd) != 0u) { MBSD_Release(); return 0u; }
        uint16_t pos = 0u;
        while (pos < len) {
            uint32_t lba = unfs_sd_start_lba + ((off + pos) >> 9);
            uint16_t so = (uint16_t)((off + pos) & 511u);
            uint16_t n = (uint16_t)(512u - so);
            if (n > (uint16_t)(len - pos)) n = (uint16_t)(len - pos);
            if (!is_wr || so != 0u || n < 512u) {
                if (MBSD_ReadSector(&sd, lba) != 0u) { MBSD_Release(); return 0u; }
            }
            MBSD_Release();
            if (is_wr) UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_adr + pos), rx_buf + so, n);
            else       UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_adr + pos), rx_buf + so, n);
            DDRA |= _BV(PA4); PORTA |= _BV(PA4);
            if (is_wr && sd_write_sector(&sd, lba, rx_buf) != 0u) { MBSD_Release(); return 0u; }
            pos = (uint16_t)(pos + n);
        }
        MBSD_Release();
        return 1u;
    }
    if (unfs_mounted == 1u) {
        return is_wr ? coproc_flash_write_spi(UNFS_FLASH_BASE + off, spi_adr, len)
                     : coproc_flash_read_spi(UNFS_FLASH_BASE + off, spi_adr, len);
    }
    return 0u;
}
#define unfs_raw_read(off, dst, len)  unfs_raw_io(0u, (off), (dst), (len))
#define unfs_raw_write(off, src, len) unfs_raw_io(1u, (off), (src), (len))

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
    if (unfs_mounted == 2u && total_blks > (uint16_t)unfs_sd_max_blks) total_blks = (uint16_t)unfs_sd_max_blks;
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
    /* 1. Check SD root for UNOSFS.IMG container file (UzeSID style!) */
    if (fs_sd_mounted && MBFS_HasLoader()) {
        DDRA |= _BV(PA4); PORTA |= _BV(PA4);
        mb_sdc_t sd;
        if (sd_mount_bl5(&sd) == 0u) {
            MBFS_Select_Root(&sd);
            for (uint8_t sec = 0; sec < 16u; sec++) {
                if (sec > 0u && MBFS_Next_Sector(&sd) != 0u) break;
                if (MBFS_Read_Sector(&sd) != 0u) break;
                for (uint16_t off = 0; off < 512u; off += 32u) {
                    if (rx_buf[off] == 0u) { sec = 16u; break; }
                    if (memcmp_P(&rx_buf[off], PSTR("UNOSFS  IMG"), 11u) == 0) {
                        uint32_t clus = MBFS_Get_File_Cluster(&sd, &rx_buf[off]);
                        uint32_t sz = rd_u32_le(&rx_buf[off + 28u]);
                        if (clus >= 2ul && sz >= 32768ul) {
                            unfs_sd_start_lba = sd.datap + (clus - 2ul) * (uint32_t)sd.csize;
                            unfs_sd_max_blks = sz / UNFS_BLK_SZ;
                            if (unfs_sd_max_blks > UNFS_MAX_BLOCKS) unfs_sd_max_blks = UNFS_MAX_BLOCKS;
                            unfs_sd_dir_lba = (sd.flags & 0x04u)
                                ? (sd.datap + (sd.cclus - 2ul) * (uint32_t)sd.csize + sd.csec)
                                : (sd.rootp + sd.csec);
                            unfs_sd_dir_off = off;
                            unfs_mounted = 2u;
                            sec = 16u;
                            break;
                        }
                    }
                }
            }
        }
        MBSD_Release();
    }
    /* 2. Fallback to ESP8266 4 MiB Flash container (always available on ESP & Web Emu!) */
    if (!unfs_mounted && coproc_flash_ok) {
        unfs_mounted = 1u;
    }
    if (!unfs_mounted) return;

    /* Load superblock + 48-entry table (2 KiB) into SPI RAM Bank 1 */
    if (unfs_raw_read(0ul, UNFS_SUPER_SPI, 2048u)) {
        UnfsSuper *sb = (UnfsSuper *)tx_buf;
        UosSpiRead(DOC_SPI_BANK, UNFS_SUPER_SPI, sb, sizeof(*sb));
        if (sb->magic == UNFS_MAGIC && sb->version == 1u &&
            sb->total_blocks >= 8u && sb->total_blocks <= UNFS_MAX_BLOCKS) {
            unfs_recount_used();
            return;
        }
    }
    /* First boot: format default 256 KiB container & seed starter DEMO.ASM + HELLO.C */
    uint16_t init_blks = (unfs_mounted == 2u) ? (uint16_t)unfs_sd_max_blks : 64u;
    unfs_format(init_blks);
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
    if (unfs_mounted == 2u && new_blks > (uint16_t)unfs_sd_max_blks) return 0u;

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
    strcpy_P(fs_cur_path, unfs_mounted == 2u ? PSTR("U:/ (UNOSFS.IMG)") : PSTR("U:/ (ESP Flash)"));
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

/* Seed starter DEMO.ASM and HELLO.C inside fresh UNOSFS container */
static const char demo_asm_pgm[] PROGMEM =
    "; Coprocessor VM ASM\n"
    "LDI r1, 6\n"
    "LDI r2, 7\n"
    "LDI r3, 0\n"
    "loop:\n"
    "ADD r3, r3, r1\n"
    "LDI r4, 1\n"
    "SUB r2, r2, r4\n"
    "BNE loop\n"
    "ST32 r3, r0, 0\n"
    "HALT\n";

static const char hello_c_pgm[] PROGMEM =
    "// Tiny-C for UNOS VM\n"
    "int main() {\n"
    "  int s = 0;\n"
    "  int i = 1;\n"
    "  while (i <= 10) {\n"
    "    s = s + i;\n"
    "    i = i + 1;\n"
    "  }\n"
    "  return s;\n"
    "}\n";

static void unfs_seed_one_P(PGM_P name_p, PGM_P body_p) {
    char nm[13]; strcpy_P(nm, name_p);
    uint16_t n = (uint16_t)strlen_P(body_p);
    memcpy_P(rx_buf, body_p, n + 1u);
    UosSpiWrite(DOC_SPI_BANK, UNFS_DATA_SPI, rx_buf, n + 1u);
    (void)unfs_write_file_spi(nm, FS_TYPE_TXT, UNFS_DATA_SPI, n);
}

static void unfs_seed_default_files(void) {
    unfs_seed_one_P(PSTR("DEMO.ASM"), demo_asm_pgm);
    unfs_seed_one_P(PSTR("HELLO.C"),  hello_c_pgm);
}

/* =========================================================================
 * 100% On-Device Offline Coprocessor 16-bit VM Assembler (`vmasm src out`)
 * Assembles real COPROC_VM_OP_* mnemonics & labels straight into a .UAP file!
 * ========================================================================= */
static uint8_t parse_vm_reg(const char **pp) {
    const char *p = *pp;
    while (*p == ' ' || *p == ',') p++;
    if (*p == 'r' || *p == 'R') p++;
    uint8_t r = 0u;
    while (*p >= '0' && *p <= '9') { r = (uint8_t)(r * 10u + (uint8_t)(*p - '0')); p++; }
    *pp = p;
    return (uint8_t)(r & 0x0Fu);
}

static int16_t parse_vm_imm(const char **pp) {
    const char *p = *pp;
    while (*p == ' ' || *p == ',') p++;
    int8_t neg = 0;
    if (*p == '-') { neg = 1; p++; }
    int16_t v = 0;
    while (*p >= '0' && *p <= '9') { v = (int16_t)(v * 10 + (*p - '0')); p++; }
    *pp = p;
    return neg ? (int16_t)(-v) : v;
}

/* Compact Table-Driven 2-Pass Coprocessor 16-bit VM Assembler */
typedef struct {
    char    mnem[5];
    uint8_t fmt;  /* 0=SYS, 1=LDI, 2=RRR, 3=BIT, 4=MEM, 5=BR */
    uint8_t op;
} VmOpDef;

static const VmOpDef vm_ops_pgm[] PROGMEM = {
    { "HALT", 0, COPROC_VM_SYS_HALT }, { "YLD",  0, COPROC_VM_SYS_YIELD },
    { "LDI",  1, COPROC_VM_OP_LDI8  },
    { "ADD",  2, COPROC_VM_OP_ADD   }, { "SUB",  2, COPROC_VM_OP_SUB },
    { "MULQ", 2, COPROC_VM_OP_MULQ16}, { "DIVQ", 2, COPROC_VM_OP_DIVQ16 },
    { "AND",  3, COPROC_VM_BIT_AND  }, { "OR",   3, COPROC_VM_BIT_OR },
    { "XOR",  3, COPROC_VM_BIT_XOR  }, { "SHL",  3, COPROC_VM_BIT_SHL },
    { "SHR",  3, COPROC_VM_BIT_SHR  }, { "MOV",  3, COPROC_VM_BIT_MOV },
    { "CMP",  3, COPROC_VM_BIT_CMP  },
    { "LD8",  4, COPROC_VM_OP_LD8   }, { "LD16", 4, COPROC_VM_OP_LD16 },
    { "LD32", 4, COPROC_VM_OP_LD32  }, { "ST8",  4, COPROC_VM_OP_ST8 },
    { "ST16", 4, COPROC_VM_OP_ST16  }, { "ST32", 4, COPROC_VM_OP_ST32 },
    { "BEQ",  5, COPROC_VM_BR_EQ    }, { "BNE",  5, COPROC_VM_BR_NE },
    { "BLT",  5, COPROC_VM_BR_LT    }, { "BGE",  5, COPROC_VM_BR_GE },
    { "BGT",  5, COPROC_VM_BR_GT    }, { "BLE",  5, COPROC_VM_BR_LE },
    { "JMP",  5, COPROC_VM_BR_ALWAYS}
};

static uint16_t vmasm_assemble_unfs(const char *src_name, const char *out_name) __attribute__((noinline));
static uint16_t vmasm_assemble_unfs(const char *src_name, const char *out_name) {
    uint16_t slen = unfs_read_file_spi(src_name, UNFS_DATA_SPI, 255u);
    if (!slen) return 0u;
    UosSpiRead(DOC_SPI_BANK, UNFS_DATA_SPI, rx_buf, slen);
    rx_buf[slen] = 0;

    /* rx_buf[0..255]=source, [256..383]=code[64], [384..447]=lbl_name, [448..455]=lbl_pc, [456..477]=hdr */
    uint16_t *code = (uint16_t *)(rx_buf + 256u);
    char (*lbl_name)[8] = (char (*)[8])(rx_buf + 384u);
    uint8_t *lbl_pc = rx_buf + 448u;
    uint8_t lbl_cnt = 0u, pc = 0u;

    for (uint8_t pass = 0u; pass < 2u; pass++) {
        pc = 0u;
        const char *p = (const char *)rx_buf;
        while (*p && pc < 64u) {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            if (!*p) break;
            if (*p == ';' || (*p == '/' && p[1] == '/')) { while (*p && *p != '\n') p++; continue; }
            char tok[10]; uint8_t tl = 0u;
            while (*p && *p > ' ' && *p != ':' && tl < 9u) tok[tl++] = *p++;
            tok[tl] = 0;
            if (*p == ':') {
                p++;
                if (pass == 0u && lbl_cnt < 8u) { strncpy(lbl_name[lbl_cnt], tok, 7u); lbl_name[lbl_cnt][7] = 0; lbl_pc[lbl_cnt++] = pc; }
                continue;
            }
            for (uint8_t oi = 0u; oi < (uint8_t)(sizeof(vm_ops_pgm) / sizeof(vm_ops_pgm[0])); oi++) {
                if (!ci_eq_P(tok, vm_ops_pgm[oi].mnem)) continue;
                uint8_t fmt = pgm_read_byte(&vm_ops_pgm[oi].fmt);
                uint8_t op  = pgm_read_byte(&vm_ops_pgm[oi].op);
                uint16_t ins = 0u;
                if (fmt == 0u) ins = VM_IMM(COPROC_VM_OP_SYS, 0, op);
                else if (fmt == 1u) { uint8_t rd = parse_vm_reg(&p); ins = VM_IMM(op, rd, (uint8_t)(int8_t)parse_vm_imm(&p)); }
                else if (fmt == 2u) { uint8_t rd = parse_vm_reg(&p), ra = parse_vm_reg(&p), rb = parse_vm_reg(&p); ins = VM_INS(op, rd, ra, rb); }
                else if (fmt == 3u) { uint8_t rd = parse_vm_reg(&p), ra = parse_vm_reg(&p); ins = VM_INS(COPROC_VM_OP_BIT, rd, ra, op); }
                else if (fmt == 4u) { uint8_t rd = parse_vm_reg(&p), ra = parse_vm_reg(&p); ins = VM_INS(op, rd, ra, (uint8_t)(parse_vm_imm(&p) & 0x0Fu)); }
                else {
                    while (*p == ' ' || *p == ',') p++;
                    char tgt[8]; uint8_t k = 0u;
                    while (*p > ' ' && k < 7u) tgt[k++] = *p++;
                    tgt[k] = 0;
                    int8_t rel = 0;
                    if (pass == 1u) {
                        for (uint8_t i = 0; i < lbl_cnt; i++) {
                            if (ci_eq_ram(lbl_name[i], tgt)) { rel = (int8_t)((int16_t)lbl_pc[i] - (int16_t)(pc + 1u)); break; }
                        }
                    }
                    ins = VM_IMM(COPROC_VM_OP_BR, op, (uint8_t)rel);
                }
                if (pass == 1u) code[pc] = ins;
                pc++;
                break;
            }
            while (*p && *p != '\n') p++;
        }
    }
    if (!pc) return 0u;
    uint16_t clen = (uint16_t)(pc * 2u);
    uint8_t *hdr = rx_buf + 456u; memset(hdr, 0, 22u);
    hdr[0] = 'U'; hdr[1] = 'A'; hdr[2] = 'P'; hdr[3] = 'P';
    hdr[4] = UAPP_KIND_VM;
    hdr[8] = (uint8_t)(clen & 0xFFu); hdr[9] = (uint8_t)(clen >> 8);
    strncpy((char *)(hdr + 10), out_name, 11u);
    UosSpiWrite(DOC_SPI_BANK, UNFS_DATA_SPI, hdr, 22u);
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(UNFS_DATA_SPI + 22u), code, clen);
    return unfs_write_file_spi(out_name, FS_TYPE_UAPP, UNFS_DATA_SPI, (uint16_t)(22u + clen)) ? (uint16_t)(22u + clen) : 0u;
}
