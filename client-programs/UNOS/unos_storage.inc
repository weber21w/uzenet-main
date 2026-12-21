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
#define MINE_SPI_ADDR  0x0B00u    /* 0x0B00..0x0B3F: 48 B Minesweeper grid */
#define PAINT_SPI_ADDR 0x1000u    /* 0x1000..0x153F: 96x56 2bpp active canvas (1344 B) */
#define PAINT_UNDO_ADR 0x1600u    /* 0x1600..0x1B3F: 96x56 2bpp undo canvas (1344 B) */
#define CMD_SPI_ADDR   0x1C00u    /* 0x1C00..0x1FFF: 32 x 32 B Cmd scrollback (1024 B) */
#define CMD_MAX_LINES      32u
#define CMD_LINE_STRIDE    32u
#define CHAT_SPI_ADDR  0x2000u    /* 0x2000..0x27FF: 64 x 32 B Chat scrollback */
#define CHAT_MAX_LINES     64u
#define CHAT_LINE_STRIDE   32u
#define WEB_SPI_ADDR   0x2800u    /* 0x2800..0x37FF: 128 x 32 B Web/Gopher page */
#define WEB_MAX_LINES     128u
#define WEB_LINE_STRIDE    32u
#define Z80_SPI_ADDR   0x3800u    /* 0x3800..0x3BFF: 32 x 32 B Z80/UAPP terminal */
#define Z80_MAX_LINES      32u
#define Z80_LINE_STRIDE    32u
#define RADIO_SPI_ADDR 0x4000u    /* 0x4000..0x7FFF: 16 KiB Radio PCM ring */
#define RADIO_RING_SZ   16384u
#define RADIO_RING_MSK  (RADIO_RING_SZ - 1u)
#define IMG_SPI_ADDR   0x8000u    /* 0x8000..0x853F: 96x56 2bpp Image Viewer (1344 B) */

/* =========================================================================
 * ESP8266 4 MiB Flash Persistence Sectors (via COPROC_CMD_FLASH_*)
 * ========================================================================= */
#define FLASH_OFF_PREFS   0x000000ul /* Sector 0: Theme, Custom 4+4, Wallpaper, Window pos */
#define FLASH_OFF_DOCS    0x001000ul /* Sector 1: 3 x 512 B Text Editor docs */
#define FLASH_OFF_PAINT   0x002000ul /* Sector 2: 96x56 2bpp Paint canvas */
#define FLASH_OFF_UAPP0   0x004000ul /* Sector 4: User-saved .UAPP slot */
#define FLASH_MAGIC_PREFS 0x554E5032ul /* "UNP2" */
#define FLASH_MAGIC_DOCS  0x554E4432ul /* "UND2" */
#define FLASH_MAGIC_PAINT 0x554E4332ul /* "UNC2" */

static uint8_t  coproc_flash_ok = 0u;
static uint32_t coproc_flash_bytes = 0ul;
static uint32_t coproc_arena_cap = 20480ul;
static uint32_t coproc_arena_used = 0ul;
static uint8_t  uart_at_is_9600 = 0u;

/* Persistent custom 4+4 RGB332 palette & wallpaper */
#define NUM_WALLPAPERS 5u
static uint8_t custom_ws[4] = { 0x00, 0xFF, 0xAD, 0x49 };
static uint8_t custom_tb[4] = { 0x00, 0xFF, 0x90, 0x37 };
static uint8_t cur_wallpaper = 1u; /* 0=Solid, 1=Checker, 2=Dots, 3=Grid, 4=Diag */
static uint8_t uze_return_en = 1u; /* Bootloader 6 AT+UNRETURN="UNOS.UZE" */
static uint8_t ctrl_pal_sel = 0u;  /* 0..3 = WS[0..3], 4..7 = TB[0..3] */

/* Clipboard state (text lives in SPI RAM Bank 1 at CLIP_SPI_ADDR) */
static uint8_t clip_len = 0u;

static void clip_set_buf(const char *src, uint8_t len) {
    char z = 0;
    if (len) UosSpiWrite(DOC_SPI_BANK, CLIP_SPI_ADDR, src, len);
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(CLIP_SPI_ADDR + len), &z, 1u);
    clip_len = len;
}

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
static uint8_t  fs_sd_mounted = 0u;
static uint8_t  fs_first_uze = 0xFFu;
static uint8_t  files_sel = 0u;
static uint8_t  files_scroll = 0u;
static uint32_t fs_cur_dir_clus = 0ul; /* 0 = root */
static char     fs_cur_path[18] = "SD:/";

static void fs_read_entry(uint8_t idx, FsEntry *out) {
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(FS_SPI_ADDR + (uint16_t)idx * sizeof(FsEntry)),
               out, sizeof(FsEntry));
}
static void fs_write_entry(uint8_t idx, const FsEntry *in) {
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(FS_SPI_ADDR + (uint16_t)idx * sizeof(FsEntry)),
                in, sizeof(FsEntry));
}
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
 * ESP8266 Flash Read / Write Helpers (Chunked <= 224 B over 1.79M UART)
 * ========================================================================= */
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len);
static uint8_t coproc_recv_reply(uint8_t expect_op, uint32_t max_spins);

static void coproc_flash_probe(void) {
    coproc_flash_ok = 0u;
    coproc_flash_bytes = 0ul;
    coproc_tx_frame(COPROC_CMD_FLASH_INFO, NULL, 0u);
    if (coproc_recv_reply(COPROC_RSP_FLASH_INFO, 300000ul) &&
        ucp_rx.hdr.length >= sizeof(coproc_rsp_flash_info_t)) {
        coproc_rsp_flash_info_t info;
        memcpy(&info, ucp_avr_rx_payload(&ucp_rx), sizeof(info));
        coproc_flash_bytes = info.total_bytes;
        if (info.writable && info.total_bytes >= 32768ul) coproc_flash_ok = 1u;
    }
}

static uint8_t coproc_flash_write(uint32_t off, const void *ram_src, uint16_t spi_addr, uint16_t len) __attribute__((noinline));
static uint8_t coproc_flash_write(uint32_t off, const void *ram_src, uint16_t spi_addr, uint16_t len) {
    if (!coproc_flash_ok) return 0u;
    uint16_t pos = 0u;
    while (pos < len) {
        uint16_t n = (len - pos > 224u) ? 224u : (uint16_t)(len - pos);
        coproc_cmd_flash_write_t fw = { off + pos, n, 0u };
        memcpy(tx_buf, &fw, sizeof(fw));
        if (ram_src) memcpy(tx_buf + sizeof(fw), (const uint8_t *)ram_src + pos, n);
        else UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_addr + pos), tx_buf + sizeof(fw), n);
        if (!coproc_send_and_ack(COPROC_CMD_FLASH_WRITE, tx_buf, (uint16_t)(sizeof(fw) + n))) return 0u;
        pos = (uint16_t)(pos + n);
    }
    return 1u;
}

static uint8_t coproc_flash_read(uint32_t off, void *ram_dst, uint16_t spi_addr, uint16_t len) __attribute__((noinline));
static uint8_t coproc_flash_read(uint32_t off, void *ram_dst, uint16_t spi_addr, uint16_t len) {
    if (!coproc_flash_ok) return 0u;
    uint16_t pos = 0u;
    while (pos < len) {
        uint16_t n = (len - pos > 128u) ? 128u : (uint16_t)(len - pos);
        coproc_cmd_flash_load_t fl = { off + pos, n, 0xFFu, 0u };
        coproc_tx_frame(COPROC_CMD_FLASH_LOAD, &fl, sizeof(fl));
        if (!coproc_recv_reply(COPROC_RSP_DATA_BLOB, 300000ul) || ucp_rx.hdr.length < n) return 0u;
        if (ram_dst) memcpy((uint8_t *)ram_dst + pos, ucp_avr_rx_payload(&ucp_rx), n);
        else UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_addr + pos), ucp_avr_rx_payload(&ucp_rx), n);
        pos = (uint16_t)(pos + n);
    }
    return 1u;
}

#define coproc_flash_write_ram(off, src, len) coproc_flash_write((off), (src), 0u, (len))
#define coproc_flash_read_ram(off, dst, len)  coproc_flash_read((off), (dst), 0u, (len))
#define coproc_flash_write_spi(off, adr, len) coproc_flash_write((off), NULL, (adr), (len))
#define coproc_flash_read_spi(off, adr, len)  coproc_flash_read((off), NULL, (adr), (len))

/* Shared SPI RAM 32-byte-line scrolling log pusher (used by Cmd, Chat, Z80) */
static void log_push_line(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                          uint8_t *cnt, uint8_t *scroll, const char *s) __attribute__((noinline));
static void log_push_line(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                          uint8_t *cnt, uint8_t *scroll, const char *s) {
    char tmp[32];
    memset(tmp, 0, sizeof(tmp));
    strncpy(tmp, s, 31u);
    if (*cnt < max_lines) {
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)(*cnt) * 32u), tmp, 32u);
        (*cnt)++;
    } else {
        char sh[32];
        for (uint8_t i = 1u; i < max_lines; i++) {
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)i * 32u), sh, 32u);
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)(i - 1u) * 32u), sh, 32u);
        }
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)(max_lines - 1u) * 32u), tmp, 32u);
    }
    *scroll = (*cnt > vis_lines) ? (uint8_t)(*cnt - vis_lines) : 0u;
}

static void log_push_line_P(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                            uint8_t *cnt, uint8_t *scroll, PGM_P s) __attribute__((noinline));
static void log_push_line_P(uint16_t spi_base, uint8_t max_lines, uint8_t vis_lines,
                            uint8_t *cnt, uint8_t *scroll, PGM_P s) {
    char tmp[32];
    memset(tmp, 0, sizeof(tmp));
    strncpy_P(tmp, s, 31u);
    log_push_line(spi_base, max_lines, vis_lines, cnt, scroll, tmp);
}
