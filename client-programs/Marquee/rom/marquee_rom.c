/*
 * marquee_rom.c - the ATmega644 side of Marquee (milestone 3, solo play).
 *
 * Boot, with the display off:
 *   1. put the ESP8266 in coprocessor mode at 3.58 Mbaud;
 *   2. read MARQUEE.DAT, which packrom appended to MARQUEE.UZE, from the SD
 *      card through the resident bootloader, and load the VM program and art
 *      into the coprocessor (the held weapon's frames go to SPI RAM);
 *   3. configure the 128x80 framebuffer and the VM.
 * Then, every frame: send the pad, step the VM renderer until it yields,
 * read the frame back as CCC blocks into a back buffer in SPI RAM, flip.
 *
 * The display is UzenetTube's CCC kernel (video_ccc.S) cut to 24 block rows:
 * the 128x80 view centred in the 192-pixel line, and a 16-line HUD under it
 * that the 644 draws itself.
 *
 * The 644 can only receive at 3.58 Mbaud on blank scanlines, and the
 * coprocessor answers as soon as it finishes, so every request that gets an
 * answer is sized to finish inside the current blank window: the renderer
 * runs in slices of VM fuel measured against how many steps the coprocessor
 * manages per scanline. Sends can happen any time; ARENA_LOAD for weapon
 * swaps uses NO_ACK.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <string.h>
#include "uzenettube_config.h"
#include "snes_pad.h"

/* ---- display geometry (must match video_ccc.S) ------------------------- */
#define NTSC_CYCLES_PER_LINE 1820
#define TOTAL_LINES     262
#define PREFETCH_START  64            /* 6 lines x 32 B: row 0 into ccc_row_buf[0] */
#define ACTIVE_START    70
#define ACTIVE_END      166           /* 24 block rows x 4 lines */
#define ROWS            24
#define ROW_BYTES       192           /* 96 fg/bg + 48 pattern hi + 48 pattern lo */
#define FB_BYTES        (ROWS * ROW_BYTES)
#define VIEW_BX         8             /* the 32-block view starts at block 8 of 48 */
#define VIEW_ROWS       20
#define FB0             0x1E000UL
#define FB1             0x1C000UL
#define WPN_SPI         0x00000UL     /* weapons.bin: each weapon's two frames */

/* blank windows for transfers that get an answer: after the picture, and
 * after vertical sync up to the row-0 prefetch */
#define WIN_A0 168
#define WIN_A1 258
#define WIN_B0 10
#define WIN_B1 60

/* ---- coprocessor protocol (custom-firmware/include/uzenet_coproc.h) ---- */
#define CP_MAGIC        0xA5
#define CP_SHORT        0xA6
#define CP_NO_ACK       0x01
#define CP_NO_CRC       0x04
#define CMD_PING        0x01
#define CMD_ARENA_LOAD  0x03
#define CMD_SET_BAUD    0x14
#define CMD_FB_CONFIG   0x20
#define CMD_FB_READ     0x22
#define CMD_VM_CONFIG   0x30
#define CMD_VM_STEP     0x31
#define RSP_PONG        0x81
#define RSP_ACK         0x82
#define RSP_FB_LINES    0xA0
#define RSP_VM_RESULT   0xB0
#define VM_YIELDED      0x01
#define VM_NO_FUEL      0x02
#define FB_PACK_CCC     0x06
#define FMT_8BPP        0x04

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32)
 * so the official UzeNet ROM catalog and Try UzeNet web emulator identify it. */
static const uint8_t k_marquee_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'M','A','R','Q','U','E','E','1',
    0x02u, 0x00u, 0x00u, 0x00u
};

/* error colours shown full screen if boot fails (Uzebox BBGGGRRR) */
#define ERR_AT     0x07               /* red: the ESP did not enter coprocessor mode */
#define ERR_LINK   0x3F               /* yellow: no answer at 3.58 Mbaud */
#define ERR_BOOTLD 0xC0               /* blue: no Bootloader 5.0.06+ */
#define ERR_SD     0x38               /* green: SD/FAT or MARQUEE.UZE not found */
#define ERR_DATA   0xC7               /* magenta: MARQUEE.DAT bad, or a load failed */

/* ---- shared with video_ccc.S -------------------------------------------- */
volatile uint16_t g_scanline;
volatile uint8_t  g_video_spi_enable;
volatile uint8_t  g_video_mode;
volatile uint8_t  g_in_stream_mode;
uint8_t           g_jitter_base = 255;
uint8_t           g_spi_trash[48];
uint8_t           ccc_row_buf[2][ROW_BYTES];
volatile uint8_t  g_audio_ring[1];
volatile uint16_t g_audio_rpos;
volatile uint8_t  g_uart_isr_catch_en;
volatile uint8_t  g_uart_isr_q[8];
volatile uint8_t  g_uart_isr_qh;
volatile uint8_t  g_uart_isr_qt;

static volatile uint32_t g_fb_base = FB0;   /* the buffer on screen */
static volatile uint8_t  g_field;           /* counts fields */

/* ---- SPI RAM -------------------------------------------------------------- */
static inline uint8_t spi(uint8_t b)
{
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static inline void ram_cs_low(void)  { SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT); }
static inline void ram_cs_high(void) { SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT); }

static uint8_t window_left(void);

static void ram_begin_raw(uint8_t cmd, uint32_t addr)
{
    ram_cs_low();
    spi(cmd);
    spi((uint8_t)(addr >> 16));
    spi((uint8_t)(addr >> 8));
    spi((uint8_t)addr);
}

/* The kernel streams the picture from SPI RAM on visible lines, so the main
 * loop touches it only in blank windows. Keep each transfer short. */
static void ram_begin(uint8_t cmd, uint32_t addr)
{
    while (window_left() < 3) { }
    ram_begin_raw(cmd, addr);
}

static void ram_write(uint32_t addr, const uint8_t *p, uint16_t n)
{
    ram_begin(0x02, addr);
    while (n--)
        spi(*p++);
    ram_cs_high();
}

static void ram_read(uint32_t addr, uint8_t *p, uint16_t n)
{
    ram_begin(0x03, addr);
    while (n--)
        *p++ = spi(0xFF);
    ram_cs_high();
}

static void ram_fill(uint32_t addr, uint8_t v, uint16_t n)
{
    ram_begin(0x02, addr);
    while (n--)
        spi(v);
    ram_cs_high();
}

static void ram_init(void)
{
    SD_CS_DDR |= (1 << SD_CS_BIT);
    SD_CS_PORT |= (1 << SD_CS_BIT);
    SPIRAM_CS_DDR |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    DDRB |= (1 << PB4) | (1 << PB5) | (1 << PB7);
    DDRB &= ~(1 << PB6);
    PORTB |= (1 << PB4);
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);
    ram_cs_low();
    spi(0x01);                                   /* WRMR: sequential mode */
    spi(0x40);
    ram_cs_high();
}

/* ---- video ISR hooks (called from video_ccc.S on blank lines) ------------ */
static inline void delay_loops8(uint8_t loops)
{
    __asm__ __volatile__("1: dec %0\n\tbrne 1b\n\t" : "+r"(loops));
}

static inline void delay_loops16(uint16_t loops)
{
    __asm__ __volatile__("1: sbiw %0, 1\n\tbrne 1b\n\t" : "+w"(loops));
}

static void __attribute__((noinline)) isr_vsync_line(uint16_t line)
{
    if (line < 3 || (line >= 6 && line < 9)) {
        delay_loops8(7);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops16(209);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops8(22);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else {
        delay_loops16(180);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops8(45);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops16(193);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    }
}

static void __attribute__((noinline)) isr_prefetch_row0(uint8_t chunk)
{
    uint8_t *dst = &ccc_row_buf[0][(uint8_t)(chunk << 5)];
    uint8_t i;
    if (chunk == 0)
        ram_begin_raw(0x03, g_fb_base);          /* left open: the kernel reads on */
    for (i = 0; i < 32; i++) {
        SPDR = 0xFF;
        while (!(SPSR & (1 << SPIF))) { }
        *dst++ = SPDR;
    }
}

void isr_blank_line_c(void)
{
    uint16_t line = g_scanline;
    if (line < 9u)
        isr_vsync_line(line);
    else if (g_video_spi_enable && line >= PREFETCH_START && line < ACTIVE_START)
        isr_prefetch_row0((uint8_t)(line - PREFETCH_START));
    if (line == ACTIVE_END)
        g_field++;
    if (++line >= TOTAL_LINES)
        line = 0;
    g_scanline = line;
}

static uint16_t scanline(void)
{
    uint8_t s = SREG;
    uint16_t l;
    cli();
    l = g_scanline;
    SREG = s;
    return l;
}

/* scanlines left in the current blank window, 0 outside one */
static uint8_t window_left(void)
{
    uint16_t l;
    if (!g_video_spi_enable)
        return 200;                              /* display off: always safe */
    l = scanline();
    if (l >= WIN_A0 && l < WIN_A1)
        return (uint8_t)(WIN_A1 - l);
    if (l >= WIN_B0 && l < WIN_B1)
        return (uint8_t)(WIN_B1 - l);
    return 0;
}

static void video_start(void)
{
    g_video_spi_enable = 1;
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A = NTSC_CYCLES_PER_LINE - 1;
    TCNT1 = 0;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

/* ---- UART ----------------------------------------------------------------- */
static void uart_init(uint16_t ubrr)
{
    UCSR0B = 0;
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    UCSR0A = (1 << U2X0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);
}

static void uart_flush(void)
{
    cli();
    g_uart_isr_qh = g_uart_isr_qt = 0;
    while (UCSR0A & (1 << RXC0))
        (void)UDR0;
    if (g_video_spi_enable)
        sei();
}

static inline void tx(uint8_t b)
{
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static void tx_pstr(const char *p)
{
    char c;
    while ((c = (char)pgm_read_byte(p++)))
        tx((uint8_t)c);
}

/* one received byte, from the ISR's catch queue or UDR0; 0 if none in
 * `spins` polls (about 12 cycles each) */
static uint8_t rx(uint8_t *out, uint32_t spins)
{
    while (spins--) {
        if (g_uart_isr_qt != g_uart_isr_qh || (UCSR0A & (1 << RXC0))) {
            uint8_t s = SREG;
            cli();
            if (g_uart_isr_qt != g_uart_isr_qh)
                *out = g_uart_isr_q[g_uart_isr_qt++ & 7u];
            else
                *out = UDR0;
            SREG = s;
            return 1;
        }
    }
    return 0;
}

#define SPINS_PER_MS 2400UL
#define UBRR_9600    372                         /* U2X: 28.636 MHz / (8 * 373) */

static uint8_t wait_ok(uint16_t ms)
{
    uint8_t prev = 0, c;
    while (rx(&c, SPINS_PER_MS * ms)) {
        if (prev == 'O' && c == 'K')
            return 1;
        prev = c;
    }
    return 0;
}

/* ---- coprocessor packets -------------------------------------------------- */
static uint8_t cp_seq;
static uint8_t rsp_op;
static uint16_t rsp_len;

static void cp_send(uint8_t op, uint8_t flags, const void *a, uint16_t na,
                    const void *b, uint16_t nb, uint8_t b_in_spi)
{
    const uint8_t *p;
    uint16_t n = na + nb;
    tx(CP_MAGIC);
    tx(op);
    tx(cp_seq++);
    tx(flags | CP_NO_CRC);
    tx((uint8_t)n);
    tx((uint8_t)(n >> 8));
    for (p = (const uint8_t *)a; na; na--)
        tx(*p++);
    (void)b_in_spi;
    for (p = (const uint8_t *)b; nb; nb--)
        tx(*p++);
}

/* Reads one answer: its payload goes to dst (up to cap bytes, the rest is
 * dropped). Returns 0 on timeout or garbage. */
static uint8_t cp_recv(uint8_t *dst, uint16_t cap, uint32_t spins)
{
    uint8_t h[6], c;
    uint16_t i;
    do {
        if (!rx(&h[0], spins))
            return 0;
    } while (h[0] != CP_MAGIC && h[0] != CP_SHORT);
    if (h[0] == CP_SHORT) {
        if (!rx(&h[1], spins) || !rx(&h[2], spins))
            return 0;
        rsp_op = h[1];
        rsp_len = h[2];
        h[3] = CP_NO_CRC;
    } else {
        for (i = 1; i < 6; i++)
            if (!rx(&h[i], spins))
                return 0;
        rsp_op = h[1];
        rsp_len = (uint16_t)(h[4] | (h[5] << 8));
    }
    for (i = 0; i < rsp_len; i++) {
        if (!rx(&c, spins))
            return 0;
        if (i < cap)
            dst[i] = c;
    }
    if (!(h[3] & CP_NO_CRC) && !rx(&c, spins))
        return 0;
    return 1;
}

static uint8_t cp_cmd(uint8_t op, const void *a, uint16_t na, const void *b, uint16_t nb)
{
    uint8_t r[8];
    cp_send(op, 0, a, na, b, nb, 0);
    return cp_recv(r, sizeof(r), SPINS_PER_MS * 200) &&
           (rsp_op == RSP_ACK || rsp_op == RSP_PONG);
}

static uint8_t coproc_enter(void)
{
    uint16_t ms;
    uint8_t baud[8] = { 0x99, 0x9E, 0x36, 0x00, 0, 0, 0, 0 };   /* 3,579,545 */
    uint8_t c;
    DDRD |= (1 << PD3);
    PORTD |= (1 << PD3);
    uart_init(UBRR_115200);
    for (ms = 0; ms < 350; ms++) {            /* let the ESP finish booting */
        while (UCSR0A & (1 << RXC0))
            (void)UDR0;
        _delay_ms(1);
    }
    {
        static const uint8_t p64[15] PROGMEM = {
            0xA5u, 0x01u, 0x00u, 0x00u, 0x08u, 0x00u,
            0, 0, 0, 0, 0xFFu, 0xFFu, 0, 0, 0x06u
        };
        uint8_t r[24], ok = 0;
        for (uint8_t bm = 0; bm < 2 && !ok; bm++) {
            if (bm == 1) uart_init(UBRR_9600);
            uart_flush();
            for (c = 0; c < 15; c++) tx(pgm_read_byte(p64 + c));
            if (cp_recv(r, sizeof(r), SPINS_PER_MS * 800) && rsp_op == RSP_PONG) ok = 1;
        }
        if (!ok) return ERR_AT;
    }
    tx(CP_SHORT);
    tx(CMD_SET_BAUD);
    tx(8);
    for (c = 0; c < 8; c++)
        tx(baud[c]);
    for (c = 0; c < 4; c++)
        (void)rx(&baud[0], SPINS_PER_MS * 15);
    _delay_ms(5);
    uart_init(UZENETTUBE_TURBO_UBRR);
    uart_flush();
    if (!cp_cmd(CMD_PING, 0, 0, 0, 0) && !cp_cmd(CMD_PING, 0, 0, 0, 0))
        return ERR_LINK;
    return 0;
}

/* ---- SD: the bootloader's FAT routines ----------------------------------- */
typedef struct __attribute__((packed)) {
    uint8_t flags;
    uint8_t *bufp;
    uint8_t csize;
    uint16_t fatp;
    uint32_t datap, rootp, fclus, cclus;
    uint8_t csec;
} sdc_t;

uint8_t bl_present(void);
uint8_t bl_fat_init(sdc_t *s);
uint8_t bl_read_sector(sdc_t *s);
uint8_t bl_next_sector(sdc_t *s);
void bl_select_root(sdc_t *s);
void bl_select_cluster(sdc_t *s, uint32_t cluster);
uint32_t bl_get_file_cluster(sdc_t *s, uint8_t *entry);
void bl_sd_release(void);

static uint8_t sec[512];
static sdc_t sd;
uint8_t sd_err;                                  /* for the debugger */

/* CUzeBox models an SD power-up interval that can outlast the resident
 * library's ACMD41 retry loop (error 4), leaving the card initializing. Do not
 * send CMD0 again: finish with CMD1, which its SDSC model accepts, and rebuild
 * the FAT16 geometry from the boot sector, as MegaBomber does. Real hardware
 * where the bootloader initializes normally never comes here. */
uint8_t bl_sd_command(uint8_t cmd, uint32_t arg);
uint8_t bl_sd_read_abs(sdc_t *s, uint32_t sector);

static uint8_t sd_read_abs(uint32_t lba)
{
    sd.bufp = sec;
    return bl_sd_read_abs(&sd, lba);
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }

static uint8_t fat16_boot_ok(void)
{
    uint8_t spc = sec[0x0d];
    return sec[0x0b] == 0 && sec[0x0c] == 2 && sec[0x10] == 2 && spc && !(spc & (spc - 1)) && le16(sec + 0x0e);
}

static uint8_t sd_recover(void)
{
    uint16_t base = 0, reserved, fatsz, rootents;
    uint8_t i;
    _delay_ms(600);
    PORTA |= (1 << PA4);                          /* SPI RAM deselected */
    PORTD |= (1 << PD6);
    DDRD |= (1 << PD6);
    SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR0);
    SPSR = (1 << SPI2X);
    i = bl_sd_command(1, 0);
    bl_sd_release();
    sd_err = 0x10;
    if (i)
        return 0;
    sd.flags = 0x01;                              /* initialized, SDSC, FAT16 */
    sd_err = 0x11;
    if (sd_read_abs(0))
        return 0;
    sd_err = 0x12;
    if (!fat16_boot_ok()) {
        base = le16(sec + 0x1c6);                /* the first partition */
        if (!base || sd_read_abs(base) || !fat16_boot_ok())
            return 0;
    }
    reserved = le16(sec + 0x0e);
    fatsz = le16(sec + 0x16);
    rootents = le16(sec + 0x11);
    sd_err = 0x13;
    if (!fatsz || !rootents)
        return 0;
    memset(&sd, 0, sizeof(sd));
    sd.flags = 0x01;                              /* initialized, SDSC, FAT16 */
    sd.bufp = sec;
    sd.csize = sec[0x0d];
    sd.fatp = base + reserved;
    sd.rootp = (uint32_t)sd.fatp + ((uint32_t)fatsz << 1);
    sd.datap = sd.rootp + ((rootents + 15u) >> 4);
    return 1;
}

#define UZE_ROM_SECTORS 121           /* (512-byte header + 61,440 ROM) / 512 */

static uint8_t open_uze(void)
{
    static const char name[] PROGMEM = "MARQUEE UZE";
    uint8_t i, j, *e;
    sd.bufp = sec;
    sd_err = bl_fat_init(&sd);
    if (sd_err == 4 && sd_recover())
        sd_err = 0;
    if (sd_err)
        return 0;
    sd_err = 0x20;
    sd_err = 0x80;
    bl_select_root(&sd);
    for (;;) {
        if (bl_read_sector(&sd))
            return 0;
        for (i = 0; i < 16; i++) {
            e = sec + (i << 5);
            if (e[0] == 0)
                return 0;
            sd_err++;                            /* entries seen */
            if (e[0] == 0xE5 || e[11] == 0x0F || (e[11] & 0x18))
                continue;
            for (j = 0; j < 11 && e[j] == pgm_read_byte(name + j); j++) { }
            if (j == 11) {
                uint32_t cl = bl_get_file_cluster(&sd, e);
                if (!cl)
                    return 0;
                bl_select_cluster(&sd, cl);
                for (j = 0; j < UZE_ROM_SECTORS; j++)
                    if (bl_next_sector(&sd))
                        return 0;
                return 1;
            }
        }
        if (bl_next_sector(&sd))
            return 0;
    }
}

/* ---- loading MARQUEE.DAT (see tools/pack_data.py) ------------------------ */
struct dat_hdr {
    char magic[8];
    uint16_t records, pad_in, play_hud, frame_no, stack_top;
    uint8_t code_slot, data_slot;
    uint16_t weapon_bytes;
    uint8_t pad[10];
};

static struct dat_hdr dh;

struct arena_load { uint8_t slot, type; uint16_t off, total; };

static uint8_t load_data(void)
{
    uint16_t pos, n, take, rec = 0;
    uint8_t rh[8], rhn = 0, kind = 0;
    uint32_t left = 0, done = 0;
    struct arena_load al;
    if (bl_read_sector(&sd))
        return 0;
    memcpy(&dh, sec, sizeof(dh));
    if (memcmp_P(dh.magic, PSTR("MQDAT1"), 6))
        return 0;
    pos = sizeof(dh);
    for (;;) {
        if (pos == 512) {                         /* next sector */
            if (bl_next_sector(&sd) || bl_read_sector(&sd))
                return 0;
            pos = 0;
        }
        if (left == 0) {                          /* a record header, maybe split */
            if (rec == dh.records)
                return 1;
            rh[rhn++] = sec[pos++];
            if (rhn < 8)
                continue;
            rhn = 0;
            kind = rh[0];
            al.slot = rh[1];
            al.type = rh[2];
            left = (uint32_t)rh[4] | (uint32_t)rh[5] << 8 | (uint32_t)rh[6] << 16 | (uint32_t)rh[7] << 24;
            al.total = (uint16_t)left;
            done = 0;
            rec++;
            continue;
        }
        n = 512 - pos;
        take = left < n ? (uint16_t)left : n;
        bl_sd_release();
        if (kind == 1) {
            al.off = (uint16_t)done;
            if (!cp_cmd(CMD_ARENA_LOAD, &al, sizeof(al), sec + pos, take))
                return 0;
        } else {
            ram_write(WPN_SPI + done, sec + pos, take);
        }
        pos += take;
        left -= take;
        done += take;
    }
}

static uint8_t coproc_setup(void)
{
    uint8_t fc[20];
    uint8_t vc[8];
    memset(fc, 0, sizeof(fc));
    fc[0] = 128;                                 /* width */
    fc[2] = 80;                                  /* height */
    fc[4] = FMT_8BPP;
    if (!cp_cmd(CMD_FB_CONFIG, fc, sizeof(fc), 0, 0))
        return 0;
    vc[0] = dh.code_slot;
    vc[1] = dh.data_slot;
    vc[2] = vc[3] = 0;                           /* entry pc */
    vc[4] = (uint8_t)dh.stack_top;
    vc[5] = (uint8_t)(dh.stack_top >> 8);
    vc[6] = vc[7] = 0;
    return cp_cmd(CMD_VM_CONFIG, vc, sizeof(vc), 0, 0);
}

/* ---- the screen ----------------------------------------------------------- */

/* the coprocessor's colours are rrrgggbb; the Uzebox DAC is bbgggrrr */
static uint8_t to_dac(uint8_t v)
{
    return (uint8_t)(((v >> 5) & 7) | (((v >> 2) & 7) << 3) | ((v & 3) << 6));
}

/* one CCC block: two colours (DAC order) and a 4x4 pattern, row 0 in the top
 * nibble, bit 3 of each nibble leftmost, 1 = fg */
static void put_block(uint32_t fb, uint8_t row, uint8_t bx, uint8_t fg, uint8_t bg, uint16_t pat)
{
    uint32_t r = fb + (uint32_t)row * ROW_BYTES;
    uint8_t c[2];
    c[0] = fg;
    c[1] = bg;
    ram_write(r + 2u * bx, c, 2);
    c[0] = (uint8_t)(pat >> 8);
    ram_write(r + 96u + bx, c, 1);
    c[0] = (uint8_t)pat;
    ram_write(r + 144u + bx, c, 1);
}

/* 3x4 digits, a nibble per row, bit 3 leftmost */
static const uint16_t digits[10] PROGMEM = {
    0xEAAE, 0x4C4E, 0xE2CE, 0xE26E, 0xAAE2, 0xEC2E, 0x8EAE, 0xE244, 0xEAEE, 0xEAE2
};

#define HUD_BG    0x09                /* dark warm brown */
#define HUD_EDGE  0x1F                /* brass */
#define HUD_DIM   0x52
#define HUD_LIT   0x3F

static uint8_t cur_weapon = 1;               /* in SLOT_WEAPON: the spawn shotgun */
static uint8_t drawn_weapon = 1, drawn_fps;

static void draw_hud(uint32_t fb, uint8_t weapon, uint8_t fps)
{
    uint8_t bx, w;
    for (bx = VIEW_BX; bx < VIEW_BX + 32; bx++) {
        put_block(fb, 20, bx, HUD_EDGE, HUD_BG, 0xF000);
        put_block(fb, 23, bx, HUD_BG, HUD_BG, 0);
    }
    for (w = 0; w < 7; w++) {                    /* the weapon slots */
        for (bx = 0; bx < 3; bx++) {
            uint8_t col = w == weapon ? HUD_LIT : HUD_DIM;
            put_block(fb, 21, VIEW_BX + 1 + w * 4 + bx, col, HUD_BG, 0x0FFF);
            put_block(fb, 22, VIEW_BX + 1 + w * 4 + bx, col, HUD_BG, 0xFFF0);
        }
        put_block(fb, 21, VIEW_BX + 4 + w * 4, HUD_BG, HUD_BG, 0);
        put_block(fb, 22, VIEW_BX + 4 + w * 4, HUD_BG, HUD_BG, 0);
    }
    put_block(fb, 21, VIEW_BX + 30, HUD_LIT, HUD_BG, pgm_read_word(&digits[fps / 10 % 10]));
    put_block(fb, 21, VIEW_BX + 31, HUD_LIT, HUD_BG, pgm_read_word(&digits[fps % 10]));
    put_block(fb, 22, VIEW_BX + 30, HUD_BG, HUD_BG, 0);
    put_block(fb, 22, VIEW_BX + 31, HUD_BG, HUD_BG, 0);
}

static void clear_fb(uint32_t fb, uint8_t col)
{
    uint8_t row;
    for (row = 0; row < ROWS; row++) {
        ram_fill(fb + (uint32_t)row * ROW_BYTES, col, 96);
        ram_fill(fb + (uint32_t)row * ROW_BYTES + 96, 0, 96);
    }
}

uint8_t boot_stage, boot_err;                    /* for the debugger */

static void __attribute__((noreturn)) fail(uint8_t col)
{
    boot_err = col;
    clear_fb(FB0, col);
    g_fb_base = FB0;
    video_start();
    for (;;) { }
}

/* ---- the frame loop -------------------------------------------------------- */
struct vm_step {
    uint16_t fuel, in_off, in_bytes, out_off, out_bytes;
    uint8_t reset_pc, reserved;
};

struct fb_read { uint16_t start, lines; uint8_t pack, reserved; };

static SnesPadState pad;
static uint8_t strip[8 + 2 * 128];
static uint16_t spl = 120;                       /* VM steps per scanline, measured */
static uint8_t first_step = 1;
static uint16_t vm_frames;                       /* frames the VM has finished */

/* receive an answer that must arrive in this window */
static uint8_t recv_in_window(uint8_t *dst, uint16_t cap)
{
    uint8_t left = window_left();
    if (!left)
        return 0;
    return cp_recv(dst, cap, (uint32_t)left * 160u + 400u);
}

#define SLICE_WAIT  0                 /* no room in this window */
#define SLICE_MORE  1                 /* the frame needs more fuel */
#define SLICE_DONE  2                 /* the VM yielded: the frame is ready */
#define SLICE_LOST  3                 /* the answer did not arrive in time */

/* the held weapon changed: swap its frames in from SPI RAM (no answer) */
static void swap_weapon(uint8_t w)
{
    struct arena_load al = { 13, 0x06, 0, dh.weapon_bytes };
    uint16_t off, n;
    for (off = 0; off < dh.weapon_bytes; off += 256) {
        n = dh.weapon_bytes - off > 256 ? 256 : dh.weapon_bytes - off;
        ram_read(WPN_SPI + (uint32_t)w * dh.weapon_bytes + off, strip, n);
        al.off = off;
        cp_send(CMD_ARENA_LOAD, CP_NO_ACK, &al, sizeof(al), strip, n, 0);
    }
    cur_weapon = w;
}

/* One slice of the renderer, with the pad if it starts a frame; or, with
 * resync set, a zero-fuel step that only reads frame_no. */
static uint8_t vm_slice(uint8_t new_frame, uint8_t resync)
{
    struct vm_step s;
    uint8_t r[8 + 8], left, t0, t1;
    int32_t pad_in = (int32_t)(pad.held | 0x8000u);
    uint32_t fuel;
    left = window_left();
    if (left < 12)
        return SLICE_WAIT;
    fuel = resync ? 0 : (uint32_t)spl * (left - 8);
    if (fuel > 65000u)
        fuel = 65000u;
    memset(&s, 0, sizeof(s));
    s.fuel = (uint16_t)fuel;
    s.reset_pc = first_step;
    s.out_off = resync ? dh.frame_no : dh.play_hud;
    s.out_bytes = 8;
    if (new_frame && !resync) {
        s.in_off = dh.pad_in;
        s.in_bytes = 4;
    }
    uart_flush();
    t0 = (uint8_t)scanline();
    cp_send(CMD_VM_STEP, 0, &s, sizeof(s), &pad_in, s.in_bytes, 0);
    if (!recv_in_window(r, sizeof(r)) || rsp_op != RSP_VM_RESULT) {
        spl = spl > 40 ? spl / 2 : 20;            /* too optimistic: back off */
        return SLICE_LOST;
    }
    first_step = 0;
    if (resync) {
        uint16_t f = (uint16_t)(r[8] | (r[9] << 8));
        if (f != vm_frames) {
            vm_frames = f;
            return SLICE_DONE;
        }
        return SLICE_MORE;
    }
    t1 = (uint8_t)scanline();
    if (r[0] == VM_NO_FUEL && t1 > t0 + 3) {     /* measure steps per scanline */
        uint16_t steps = (uint16_t)(r[2] | (r[3] << 8));
        uint16_t est = steps / (uint8_t)(t1 - t0 - 2);
        spl = (uint16_t)((3u * spl + est) / 4u);
        if (spl < 20)
            spl = 20;
    }
    if (r[0] == VM_YIELDED) {
        vm_frames++;
        if (r[8] != cur_weapon && r[8] < 7 && dh.weapon_bytes)
            swap_weapon(r[8]);
        return SLICE_DONE;
    }
    if (r[0] != VM_NO_FUEL)
        fail(ERR_DATA);
    return SLICE_MORE;
}

/* Reads block rows [row, row+2) of the finished frame into back buffer fb.
 * Returns 1 when done, 0 if there was no room in this window, 0xFF if the
 * answer was lost (try again). */
static uint8_t read_strip(uint32_t fb, uint8_t row)
{
    struct fb_read q = { (uint16_t)(row * 4), 8, FB_PACK_CCC, 0 };
    uint8_t i, k, *p;
    uint32_t base;
    if (window_left() < 18)
        return 0;
    uart_flush();
    cp_send(CMD_FB_READ, 0, &q, sizeof(q), 0, 0, 0);
    if (!recv_in_window(strip, sizeof(strip)) || rsp_op != RSP_FB_LINES)
        return 0xFF;
    for (k = 0; k < 2; k++) {
        p = strip + 8 + k * 128;
        for (i = 0; i < 64; i++)
            p[i] = to_dac(p[i]);
        base = fb + (uint32_t)(row + k) * ROW_BYTES;
        ram_write(base + 2 * VIEW_BX, p, 64);          /* fg, bg */
        ram_write(base + 96 + VIEW_BX, p + 64, 32);    /* rows 0, 1 */
        ram_write(base + 144 + VIEW_BX, p + 96, 32);   /* rows 2, 3 */
    }
    return 1;
}

int main(void)
{
    uint8_t err, row = 0, state = 0, r, frames = 0, fps = 0, last_field = 0, fields = 0;
    uint8_t new_frame = 1, resync = 0;
    uint32_t back = FB1;

    VIDEO_DDR = 0xFF;
    VIDEO_PORT = 0;
    SYNC_DDR |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);
    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128;
    ram_init();
    snes_pad_init();

    boot_stage = 1;
    err = coproc_enter();
    if (err)
        fail(err);
    boot_stage = 2;
    if (!bl_present())
        fail(ERR_BOOTLD);
    boot_stage = (pgm_read_byte(&k_marquee_rom_id[0]) == 'U') ? 3 : 3;
    if (!open_uze())
        fail(ERR_SD);
    boot_stage = 4;
    if (!load_data())
        fail(ERR_DATA);
    boot_stage = 5;
    if (!coproc_setup())
        fail(ERR_DATA);
    boot_stage = 6;
    bl_sd_release();
    ram_init();

    clear_fb(FB0, 0);
    clear_fb(FB1, 0);
    draw_hud(FB0, cur_weapon, 0);
    draw_hud(FB1, cur_weapon, 0);
    g_fb_base = FB0;
    g_uart_isr_catch_en = 1;
    video_start();

    for (;;) {
        if (g_field != last_field) {               /* once a field: pad, frame rate */
            last_field = g_field;
            snes_pad_poll(&pad);
            if (++fields >= 60) {
                fields = 0;
                fps = frames;
                frames = 0;
            }
        }
        if (state == 0) {                          /* rendering */
            r = vm_slice(new_frame, resync);
            if (r == SLICE_LOST) {
                resync = 1;                        /* did that slice finish the frame? */
            } else if (r != SLICE_WAIT) {
                resync = 0;
                new_frame = 0;                     /* the pad goes with the first slice */
                if (r == SLICE_DONE) {
                    state = 1;
                    row = 0;
                }
            }
        } else {                                   /* reading the frame back */
            r = read_strip(back, row);
            if (r == 1 && (row += 2) >= VIEW_ROWS) {
                if (cur_weapon != drawn_weapon || fps != drawn_fps) {
                    drawn_weapon = cur_weapon;
                    drawn_fps = fps;
                    draw_hud(back, drawn_weapon, drawn_fps);
                    draw_hud(back == FB0 ? FB1 : FB0, drawn_weapon, drawn_fps);
                }
                while (!window_left()) { }
                g_fb_base = back;                  /* flip */
                back = back == FB0 ? FB1 : FB0;
                frames++;
                state = 0;
                new_frame = 1;
            }
        }
    }
}
