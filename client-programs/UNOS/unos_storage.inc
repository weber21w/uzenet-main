/*
 * UNOS — SPI RAM Bank 1 Map, ESP8266 4 MiB Flash Persistence,
 * System Clipboard, and SD/FAT Subdirectory Browser
 *
 * Keeps bulk buffers out of ATmega644 SRAM (leaving >600 B stack headroom).
 */

/* =========================================================================
 * SPI RAM Bank 1 Complete Memory Map (65,536 bytes)
 * ========================================================================= */
#define DOC_SPI_BANK        1u
#define DOC_SLOT_SIZE     512u
#define DOC_MAX_SLOTS       3u    /* 0x0000..0x05FF: 3 x 512 B docs */
#define CLIP_SPI_ADDR  0x0600u    /* 0x0600..0x06FF: 256 B system clipboard */
#define CLIP_MAX_LEN      255u
#define FS_SPI_ADDR    0x0700u    /* 0x0700..0x0AFF: 32 x 24 B directory cache */
#define FS_MAX_FILES       32u
#define DESK_PIN_SPI   0x1780u    /* 0x1780..0x17BF: 6 x 10 B customizable desktop pins */
#define CMD_HIST_SPI   0x1800u    /* 0x1800..0x1BFF: 16 x 64 B Cmd input history */
#define CMD_HIST_MAX       16u
#define CMD_SPI_ADDR   0x1C00u    /* 0x1C00..0x1FFF: 32 x 32 B Cmd scrollback (1024 B) */
#define CMD_MAX_LINES      32u
#define CMD_LINE_STRIDE    32u
#define CHAT_RX_SPI    0x2000u    /* 0x2000..0x20FF: 256 B Chat UMX1 packet FIFO */
#define WEB_RX_SPI     0x2400u    /* 0x2400..0x24FF: 256 B Web UMX1 packet FIFO */
#define Z80_SPI_ADDR   0x3800u    /* 0x3800..0x3BFF: 32 x 32 B Z80/UAPP terminal */
#define Z80_MAX_LINES      32u
#define Z80_LINE_STRIDE    32u
#define IMG_SPI_ADDR   0x8000u    /* 0x8000..0x853F: 96x56 2bpp Custom Wallpaper (1344 B) */
#define IMG_W              96u
#define IMG_H              56u
#define IMG_STRIDE         24u
#define IMG_BYTES        1344u
#define ASSET_SPI_ADDR  0xB800u   /* Bank 1: 1,322 B UNAS pack (font+icons+24 themes+songs) */
#define ASSET_OFF_FONT      16u   /* 475 B: 95 x 5-byte 5x7 glyphs */
#define ASSET_OFF_ICONS    491u   /* 192 B: 6 x 32-byte 16x16 desktop icons */
#define ASSET_OFF_THEMES   683u   /* 408 B: 24 x 17 B UnosTheme */
#define ASSET_OFF_NOTES   1091u   /*  36 B: 18 x uint16_t note_inc */
#define ASSET_OFF_LEAD    1127u   /*  48 B: 3 x 16 B lead notes */
#define ASSET_OFF_ARP     1175u   /*  48 B: 3 x 16 B arp notes */
#define ASSET_OFF_BASS    1223u   /*  48 B: 3 x 16 B bass notes */
#define ASSET_OFF_TNAMES  1271u   /*  51 B: 3 x 17 B track names */
#define ASSET_OFF_MCNT    1322u   /*   4 B: Start submenu counts[4] */
#define ASSET_OFF_MITEMS  1326u   /* 672 B: 56 x 12 B Start submenu labels */
#define ASSET_OFF_MACTS   1998u   /* 560 B: 56 x 10 B Start submenu actions */
#define ASSET_TOTAL_BYTES 2558u

static uint8_t  assets_loaded = 0u;

/* =========================================================================
 * Fixed-Size Concatenated SD Save Region inside UNOS.UZE (Sectors 192..735)
 * Zero ESP8266 Flash writes! State (16 KiB) + U:/ UNOSFS (256 KiB) live in UNOS.UZE.
 * ========================================================================= */
#define FLASH_OFF_PREFS   0x000000ul /* +0K..4K:  Theme, Custom 4+4, Wallpaper, Window pos */
#define FLASH_OFF_DOCS    0x001000ul /* +4K..8K:  3 x 512 B Text Editor docs */
#define FLASH_OFF_PAINT   0x002000ul /* +8K..12K: 96x56 2bpp Paint canvas */
#define FLASH_OFF_WALL    0x003000ul /* +12K..16K: 96x56 2bpp Custom Wallpaper */
#define FLASH_MAGIC_PREFS 0x554E5033ul /* "UNP3" (5-win microkernel) */
#define FLASH_MAGIC_DOCS  0x554E4432ul /* "UND2" */
#define FLASH_MAGIC_PAINT 0x554E4332ul /* "UNC2" */

static uint8_t  coproc_flash_ok = 0u; /* 1 when UNOS.UZE concatenated SD save region is valid */
static uint16_t unos_save_sec   = 0u; /* Starting 512B sector inside UNOS.UZE (192) */
static uint16_t unos_save_secs  = 0u; /* Total 512B sectors in concatenated save region (544) */
static uint32_t unfs_sd_clus    = 0ul;
static uint16_t unfs_sd_max_blks = 0u;
static uint32_t coproc_arena_cap = 20480ul;
static uint32_t coproc_arena_used = 0ul;

/* Persistent custom 4+4 RGB332 palette & wallpaper */
#define NUM_WALLPAPERS 6u
#define WP_CUSTOM_IMG  5u
static uint8_t custom_ws[4] = { 0x00, 0xFF, 0xAD, 0xD1 };
static uint8_t custom_tb[4] = { 0x00, 0xFF, 0x40, 0x2F };
static uint8_t cur_wallpaper = 0u; /* 0=Solid (default off), 1..4=Tiled, 5=Custom Image */
static uint8_t uze_return_en = 1u; /* 0=OFF, 1=1x RAM-only, 2=SHELL sticky (AT+UNRETURN) */
static uint8_t uze_hide_pres = 0u; /* 0=SHOW (default ON), 1=HIDE (AT+UNPRESENCE) */
static uint8_t uze_bl6_sync  = 0u; /* bit0=sync theme, bit1=sync presence on BL6 exit */

/* Clipboard state (text lives in SPI RAM Bank 1 at CLIP_SPI_ADDR) */
static uint8_t clip_len = 0u;

static void clip_set_buf(const char *src, uint8_t len) __attribute__((noinline));
static void clip_set_buf(const char *src, uint8_t len) {
    char z = 0;
    if (len) UosSpiWrite(DOC_SPI_BANK, CLIP_SPI_ADDR, src, len);
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(CLIP_SPI_ADDR + len), &z, 1u);
    clip_len = len;
}

static uint8_t clip_get_buf(char *dst, uint8_t cap) __attribute__((noinline));
static uint8_t clip_get_buf(char *dst, uint8_t cap) {
    if (!cap) return 0u;
    uint8_t n = clip_len;
    if (n >= cap) n = (uint8_t)(cap - 1u);
    if (n) UosSpiRead(DOC_SPI_BANK, CLIP_SPI_ADDR, dst, n);
    dst[n] = 0;
    return n;
}

/* =========================================================================
 * SD/FAT Directory Entry (stored in SPI RAM Bank 1 at FS_SPI_ADDR)
 * ========================================================================= */
#define FS_TYPE_DIR  0u
#define FS_TYPE_APP  1u
#define FS_TYPE_TXT  2u
#define FS_TYPE_UZE  3u
#define FS_TYPE_UAPP 4u
#define FS_TYPE_BMP  5u

typedef struct {
    char     name[13]; /* 8.3 name */
    uint8_t  type;     /* FS_TYPE_* */
    uint8_t  target;   /* APP_* id, doc slot, or built-in .UAPP id */
    uint8_t  pad;
    uint16_t size;
    uint32_t cluster;  /* FAT starting cluster (0 = root/virtual) */
} FsEntry; /* 22 bytes */

static uint8_t  fs_count = 0u;
static uint8_t  fs_drive_unfs = 0u; /* 0=SD:/, 1=U:/ (UNOSFS) */
static uint8_t  fs_sd_mounted = 0u;
static uint8_t  fs_first_uze = 0xFFu;
static uint8_t  files_sel = 0u;
static uint8_t  files_scroll = 0u;
static uint32_t fs_cur_dir_clus = 0ul; /* 0 = root */
static char     fs_cur_path[18] = "SD:/";

static void fs_read_entry(uint8_t idx, FsEntry *out) __attribute__((noinline));
static void fs_read_entry(uint8_t idx, FsEntry *out) {
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(FS_SPI_ADDR + (uint16_t)idx * sizeof(FsEntry)),
               out, sizeof(FsEntry));
}
static void fs_write_entry(uint8_t idx, const FsEntry *in) __attribute__((noinline));
static void fs_write_entry(uint8_t idx, const FsEntry *in) {
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(FS_SPI_ADDR + (uint16_t)idx * sizeof(FsEntry)),
                in, sizeof(FsEntry));
}
static void fs_add_P(PGM_P name_p, uint16_t size, uint8_t type, uint8_t target, uint32_t cluster) __attribute__((noinline));
static void fs_add_P(PGM_P name_p, uint16_t size, uint8_t type, uint8_t target, uint32_t cluster) {
    if (fs_count >= FS_MAX_FILES) return;
    FsEntry e;
    memset(&e, 0, sizeof(e));
    strncpy_P(e.name, name_p, 12);
    e.size = size;
    e.type = type;
    e.target = target;
    e.cluster = cluster;
    fs_write_entry(fs_count, &e);
    if (type == FS_TYPE_UZE && fs_first_uze == 0xFFu) fs_first_uze = fs_count;
    fs_count++;
}

/* =========================================================================
 * Concatenated SD Save Region Read / Write Helpers (Inside UNOS.UZE on SD)
 * Implemented in unos_fs.inc using FAT-chain sector seek + CMD24 writes.
 * ========================================================================= */
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len);
static uint8_t coproc_recv_reply(uint8_t expect_op, uint16_t max_k);

static void sd_save_probe(void) __attribute__((noinline));
static uint8_t coproc_flash_io(uint8_t is_wr, uint32_t off, void *ram_buf, uint16_t spi_addr, uint16_t len) __attribute__((noinline));

#define coproc_flash_write_ram(off, src, len) coproc_flash_io(1u, (off), (void *)(src), 0u, (len))
#define coproc_flash_read_ram(off, dst, len)  coproc_flash_io(0u, (off), (dst), 0u, (len))
#define coproc_flash_write_spi(off, adr, len) coproc_flash_io(1u, (off), NULL, (adr), (len))
#define coproc_flash_read_spi(off, adr, len)  coproc_flash_io(0u, (off), NULL, (adr), (len))

extern uint8_t __bss_end;
static uint16_t avr_free_ram(void) {
    uint8_t sp_local;
    uint16_t sp = (uint16_t)&sp_local, he = (uint16_t)&__bss_end;
    return (sp > he) ? (uint16_t)(sp - he) : 0u;
}

static uint8_t img_dirty = 0u;

static void img_flush_to_esp(void) __attribute__((noinline));
static void img_flush_to_esp(void) {
    if (!img_dirty) return;
    uint8_t packed[12], buf[48];
    for (uint8_t y = 0u; y < IMG_H; y++) {
        for (uint8_t h = 0u; h < 2u; h++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)y * IMG_STRIDE + (uint16_t)h * 12u), packed, 12u);
            uint8_t *out = buf;
            for (uint8_t bx = 0u; bx < 12u; bx++) {
                uint8_t b = packed[bx];
                *out++ = (uint8_t)((b >> 6) & 3u);
                *out++ = (uint8_t)((b >> 4) & 3u);
                *out++ = (uint8_t)((b >> 2) & 3u);
                *out++ = (uint8_t)(b & 3u);
            }
            (void)coproc_upload_slot_ram(SLOT_IMAGE, COPROC_BUF_SPRITE_SHEET,
                    (uint16_t)((uint16_t)y * IMG_W + (uint16_t)h * 48u), buf, 48u, (uint16_t)(IMG_W * IMG_H));
        }
    }
    img_dirty = 0u;
}

static uint8_t spi_store_io(uint8_t is_wr, uint8_t slot_kb, uint16_t spi_addr, uint16_t len) __attribute__((noinline));
static uint8_t spi_store_io(uint8_t is_wr, uint8_t slot_kb, uint16_t spi_addr, uint16_t len) {
    uint32_t foff = (uint32_t)slot_kb << 12;
    uint32_t want = (slot_kb == 1u) ? FLASH_MAGIC_DOCS : FLASH_MAGIC_PAINT;
    uint32_t m = is_wr ? want : 0ul;
    if (!coproc_flash_io(is_wr, foff, &m, 0u, 4u) || (!is_wr && m != want)) return 0u;
    return coproc_flash_io(is_wr, foff + 4ul, NULL, spi_addr, len);
}
#define canvas_flash_io(is_wr, foff, spi) spi_store_io((is_wr), (uint8_t)((foff) >> 12), (spi), IMG_BYTES)

/* Shared SPI RAM 32-byte-line scrolling log pusher (used by Cmd, Chat, Z80) */
static void log_push_line(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                          uint8_t *cnt, uint8_t *scroll, const char *s) __attribute__((noinline));
static void log_push_line(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                          uint8_t *cnt, uint8_t *scroll, const char *s) {
    char tmp[32];
    if (*cnt >= max_lines) {
        for (uint8_t i = 1u; i < max_lines; i++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)i * 32u), tmp, 32u);
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)(i - 1u) * 32u), tmp, 32u);
        }
        *cnt = (uint8_t)(max_lines - 1u);
    }
    memset(tmp, 0, sizeof(tmp));
    strncpy(tmp, s, 31u);
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)(*cnt) * 32u), tmp, 32u);
    (*cnt)++;
    *scroll = (*cnt > vis_lines) ? (uint8_t)(*cnt - vis_lines) : 0u;
}

static void log_push_line_P(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                            uint8_t *cnt, uint8_t *scroll, PGM_P s) __attribute__((noinline));
static void log_push_line_P(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                            uint8_t *cnt, uint8_t *scroll, PGM_P s) {
    char tmp[32];
    strncpy_P(tmp, s, 31u);
    tmp[31] = 0;
    log_push_line(spi_base, max_lines, vis_lines, cnt, scroll, tmp);
}
