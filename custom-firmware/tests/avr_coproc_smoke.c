#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include "../client/un_coproc_avr.h"

/* Bare-metal ATmega644 smoke-test ROM for cuzebox-ex (--headless).
 * Exercises the FULL live stack over emulated USART0 + PA7:
 *   AT+COPROC? -> AT+COPROC=1 -> PING (CRC + NO_CRC) -> DIRTY_XOR ->
 *   SET_BAUD(1.79 Mbps) -> PA7_STAGE/TX_ARM burst -> SM83 + MMIO_LOG ->
 *   FB_TILE_BLIT + BTC4 delta -> 0xA6 short PING + compact MMIO_LOG -> SET_BAUD(0) -> EXIT -> AT OK.
 * Mailbox at SRAM 0x0500: "PASS", mask_lo (0xFF), mask_hi (0x3F). */

#define MAILBOX ((volatile uint8_t *)0x0500)
#define RX_BUF_CAP 256u

static uint8_t g_rx_buf[RX_BUF_CAP];
static uint8_t g_fb[16u * 8u];
static uint8_t g_at_is_115200;
static ucp_avr_rx_t g_rx;

static void uart_init_9600(void) {
    UCSR0A = 0;
    UBRR0H = 0;
    UBRR0L = 185; /* 28.63636 MHz / (16 * 186) = 9622 bps */
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void uart_init_115200(void) {
    UCSR0A = _BV(U2X0);
    UBRR0H = 0;
    UBRR0L = 30; /* 28.63636 MHz / (8 * 31) = 115469 bps */
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void uart_tx_drain(void) {
    while (!(UCSR0A & _BV(UDRE0))) {}
    for (volatile uint32_t i = 0; i < 16000ul; i++) {}
    while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
}

static void uart_put(void *user, uint8_t b) {
    (void)user;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = b;
}

static void uart_puts(const char *s) {
    while (*s) uart_put(0, (uint8_t)*s++);
}

static int uart_get_timeout(uint8_t *out, uint32_t spins) {
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            *out = UDR0;
            return 1;
        }
    }
    return 0;
}

static int wait_substr(const char *needle, uint32_t max_spins) {
    uint8_t nlen = (uint8_t)strlen(needle);
    uint8_t match = 0;
    uint8_t b;
    while (max_spins) {
        if (!uart_get_timeout(&b, 4096ul)) {
            max_spins = (max_spins > 4096ul) ? (max_spins - 4096ul) : 0;
            continue;
        }
        if (b == (uint8_t)needle[match]) {
            match++;
            if (match == nlen) return 1;
        } else {
            match = (b == (uint8_t)needle[0]) ? 1 : 0;
        }
    }
    return 0;
}

static int wait_coproc_rsp(uint8_t expect_op, uint8_t expect_seq) {
    uint8_t b;
    uint32_t idle = 0;
    while (idle < 1200000ul) {
        if (!uart_get_timeout(&b, 1024ul)) {
            idle += 1024ul;
            continue;
        }
        idle = 0;
        if (ucp_avr_rx_feed(&g_rx, b)) {
            if (g_rx.hdr.opcode == expect_op && g_rx.hdr.seq == expect_seq) return 1;
            return 0;
        }
    }
    return 0;
}

static void fail(uint8_t step) {
    MAILBOX[0] = 'F'; MAILBOX[1] = 'A'; MAILBOX[2] = 'I'; MAILBOX[3] = 'L';
    MAILBOX[4] = step;
    for (;;) {}
}

typedef struct {
    uint8_t  hits;
    uint16_t addr;
    uint8_t  val;
} sfx_cap_t;

static void sfx_cb(void *user, uint16_t addr, uint8_t val) {
    sfx_cap_t *s = (sfx_cap_t *)user;
    s->hits++;
    s->addr = addr;
    s->val = val;
}

int main(void) {
    uint8_t mlo = 0, mhi = 0;
    MAILBOX[0] = 'R'; MAILBOX[1] = 'U'; MAILBOX[2] = 'N'; MAILBOX[3] = ' ';
    MAILBOX[4] = 0; MAILBOX[5] = 0;

    /* Release PA7, reset ESP8266 via PD3 (low -> high) */
    UnPa7Release();
    DDRD |= _BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
    for (volatile uint32_t i = 0; i < 60000ul; i++) {}
    PORTD |= _BV(PD3);
    for (volatile uint32_t i = 0; i < 400000ul; i++) {}

    /* Stage 0: AT handshake (try 115200 then 9600) */
    uart_init_115200();
    g_at_is_115200 = 1;
    uart_puts("AT\r\n");
    if (!wait_substr("OK", 800000ul)) {
        uart_init_9600();
        g_at_is_115200 = 0;
        uart_puts("AT\r\n");
        if (!wait_substr("OK", 1200000ul)) fail(1);
    }
    mlo |= (1u << 0); MAILBOX[4] = mlo;

    /* Stage 1+2: Binary Coprocessor Open via CRC-8 COPROC_CMD_PING (no AT+COPROC!) */
    ucp_avr_rx_init(&g_rx, g_rx_buf, RX_BUF_CAP);
    ucp_avr_tx_open(1, 0ul, 16384u, 0u, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_PONG, 1)) fail(2);
    mlo |= (1u << 1); MAILBOX[4] = mlo;

    /* Stage 2: Binary Diagnostics query COPROC_CMD_DIAG (replaces AT+UNDIAG?) */
    {
        uint8_t p0 = 0u;
        ucp_avr_tx_frame(COPROC_CMD_DIAG, 19, 0u, &p0, 1u, uart_put, 0);
        if (!wait_coproc_rsp(COPROC_RSP_DIAG, 19)) fail(3);
    }
    mlo |= (1u << 2); MAILBOX[4] = mlo;

    /* Stage 3: Follow-up PING (CRC + NO_CRC) */
    ucp_avr_ping(2, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_PONG, 2)) fail(5);
    mlo |= (1u << 3); MAILBOX[4] = mlo;

    /* Stage 4: FB_CONFIG + FB_DRAW + DIRTY_XOR decode */
    coproc_cmd_fb_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.width = 16; cfg.height = 8; cfg.out_fmt = COPROC_FMT_8BPP;
    cfg.flags = COPROC_FB_FLAG_KEEP_PREV;
    ucp_avr_tx_frame(COPROC_CMD_FB_CONFIG, 3, COPROC_FLAG_NO_CRC, &cfg, sizeof(cfg), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 3)) fail(6);
    coproc_fb_op_rect_t rc = { COPROC_FB_OP_RECT, 0x5A, 2, 1, 6, 3 };
    ucp_avr_tx_frame(COPROC_CMD_FB_DRAW, 4, COPROC_FLAG_NO_CRC, &rc, sizeof(rc), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 4)) fail(7);
    coproc_cmd_fb_read_lines_t rl = { 0, 8, COPROC_FB_PACK_DIRTY_XOR, 0 };
    ucp_avr_tx_frame(COPROC_CMD_FB_READ_LINES, 5, COPROC_FLAG_NO_CRC, &rl, sizeof(rl), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_FB_LINES, 5)) fail(8);
    memset(g_fb, 0, sizeof(g_fb));
    coproc_rsp_fb_lines_t fl;
    memcpy(&fl, ucp_avr_rx_payload(&g_rx), sizeof(fl));
    if (ucp_avr_decode_fb_lines(&fl, ucp_avr_rx_payload(&g_rx) + sizeof(fl),
                                (uint16_t)(g_rx.hdr.length - sizeof(fl)), g_fb, 1) != 3 ||
        g_fb[2u * 16u + 4u] != 0x5A || g_fb[0] != 0) fail(9);
    mlo |= (1u << 4); MAILBOX[4] = mlo;

    /* Stage 5: Live SET_BAUD -> 1,789,772 bps + PING at 1.79 Mbps */
    ucp_avr_set_baud(6, 1789772ul, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, uart_put, 0);
    uart_tx_drain();
    ucp_avr_set_uart_baud_1m79();
    ucp_avr_rx_reset(&g_rx);
    ucp_avr_ping(7, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_PONG, 7)) fail(10);
    mlo |= (1u << 5); MAILBOX[4] = mlo;

    /* Stage 6: PA7_MODE(TX_ARM, RAW) + PA7_STAGE("BURST!") + PA7 falling edge */
    ucp_avr_pa7_mode(8, COPROC_PA7_TX_ARM, COPROC_PA7_FLAG_RAW, 6,
                     COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 8)) fail(11);
    ucp_avr_tx_frame(COPROC_CMD_PA7_STAGE, 9, COPROC_FLAG_NO_CRC, "BURST!", 6, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 9)) fail(12);
    /* Hold PA7 low long enough for ESP poll cadence to see falling edge, then release */
    UnPa7Assert();
    if (!wait_substr("BURST!", 600000ul)) { UnPa7Release(); fail(13); }
    UnPa7Release();
    ucp_avr_pa7_mode(10, COPROC_PA7_FLOW, 0, 0, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 10)) fail(14);
    mlo |= (1u << 6); MAILBOX[4] = mlo;

    /* Stage 7: SM83 writes 0xFF11=0x7E -> MMIO_LOG drain -> mixer callback */
    uint8_t sm83_mem[64];
    memset(sm83_mem, 0, sizeof(sm83_mem));
    sm83_mem[0] = 0x3E; sm83_mem[1] = 0x7E; /* LD A, 0x7E */
    sm83_mem[2] = 0xE0; sm83_mem[3] = 0x11; /* LDH (0x11), A -> 0xFF11 */
    sm83_mem[4] = 0x76;                     /* HALT */
    uint8_t abuf[sizeof(coproc_cmd_arena_load_t) + sizeof(sm83_mem)];
    coproc_cmd_arena_load_t al = { 0, COPROC_BUF_CPU_MEM, 0, sizeof(sm83_mem) };
    memcpy(abuf, &al, sizeof(al)); memcpy(abuf + sizeof(al), sm83_mem, sizeof(sm83_mem));
    ucp_avr_tx_frame(COPROC_CMD_ARENA_LOAD, 11, COPROC_FLAG_NO_CRC, abuf, sizeof(abuf), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 11)) fail(15);
    coproc_cmd_cpu_config_t cc = {
        COPROC_CPU_Z80, 0, 0, 0x003F, COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83
    };
    ucp_avr_tx_frame(COPROC_CMD_CPU_CONFIG, 12, COPROC_FLAG_NO_CRC, &cc, sizeof(cc), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 12)) fail(16);
    ucp_avr_mmio_log_req(13, 1, COPROC_MMIO_LOG_PASS_THROUGH, 0xFF10u, 0xFF3Fu,
                         COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 13)) fail(17);
    coproc_cmd_cpu_step_t cs = { 100, 0, 0 };
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, 14, COPROC_FLAG_NO_CRC, &cs, sizeof(cs), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_CPU_RESULT, 14)) fail(18);
    ucp_avr_mmio_log_req(15, 1, COPROC_MMIO_LOG_DRAIN, 0xFF10u, 0xFF3Fu,
                         COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_MMIO_LOG, 15)) fail(19);
    sfx_cap_t sc = { 0, 0, 0 };
    ucp_avr_apply_mmio_log(ucp_avr_rx_payload(&g_rx), g_rx.hdr.length, sfx_cb, &sc);
    if (sc.hits != 1 || sc.addr != 0xFF11u || sc.val != 0x7Eu) fail(20);
    mlo |= (1u << 7); MAILBOX[4] = mlo;

    /* Stage 8 (mhi bit 0): FB_TILE_BLIT (2bpp) + BTC4 delta decode */
    cfg.flags = 0;
    ucp_avr_tx_frame(COPROC_CMD_FB_CONFIG, 16, COPROC_FLAG_NO_CRC, &cfg, sizeof(cfg), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 16)) fail(21);
    uint8_t vram[32];
    memset(vram, 0, sizeof(vram));
    vram[0] = 0xFF; vram[1] = 0xFF; /* tile 0 row 0: all 8 pixels idx 3 */
    coproc_cmd_arena_load_t al2 = { 1, COPROC_BUF_RAW, 0, sizeof(vram) };
    uint8_t vbuf[sizeof(al2) + sizeof(vram)];
    memcpy(vbuf, &al2, sizeof(al2)); memcpy(vbuf + sizeof(al2), vram, sizeof(vram));
    ucp_avr_tx_frame(COPROC_CMD_ARENA_LOAD, 17, COPROC_FLAG_NO_CRC, vbuf, sizeof(vbuf), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 17)) fail(22);
    coproc_cmd_fb_tile_blit_t tb;
    memset(&tb, 0, sizeof(tb));
    tb.mem_slot = 1; tb.fmt = COPROC_TILE_FMT_2BPP;
    tb.flags = COPROC_TILE_FLAG_CLEAR_FIRST;
    tb.map_w_tiles = 2; tb.map_h_tiles = 1;
    tb.tile_off = 0; tb.map_off = 16; tb.line_count = 4; tb.attr_off = 0xFFFFu;
    tb.bg_pal[3] = 0xE7u;
    ucp_avr_tx_frame(COPROC_CMD_FB_TILE_BLIT, 18, COPROC_FLAG_NO_CRC, &tb, sizeof(tb), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 18)) fail(23);
    rl.pack_mode = COPROC_FB_PACK_BTC4; rl.reserved = COPROC_FB_READ_DELTA;
    ucp_avr_tx_frame(COPROC_CMD_FB_READ_LINES, 19, COPROC_FLAG_NO_CRC, &rl, sizeof(rl), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_FB_LINES, 19)) fail(24);
    memset(g_fb, 0, sizeof(g_fb));
    memcpy(&fl, ucp_avr_rx_payload(&g_rx), sizeof(fl));
    if (ucp_avr_decode_btc4(&fl, ucp_avr_rx_payload(&g_rx) + sizeof(fl),
                            (uint16_t)(g_rx.hdr.length - sizeof(fl)),
                            g_fb, 16, 8, 1) == 0 || g_fb[0] != 0xE7u) fail(25);
    mhi |= (1u << 0); MAILBOX[5] = mhi;

    /* Stage 9 (mhi bit 1): Live 3,579,545 bps (U2X0=1, UBRR0=0) + PING */
    ucp_avr_set_baud(22, 3579545ul, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, uart_put, 0);
    uart_tx_drain();
    ucp_avr_set_uart_baud_3m58();
    ucp_avr_rx_reset(&g_rx);
    ucp_avr_ping(23, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_PONG, 23)) fail(28);
    mhi |= (1u << 1); MAILBOX[5] = mhi;

    /* Stage 10 (mhi bit 2): PA7_MODE(IRQ_OUT) asserts PA7 low when staged, high on FLOW */
    ucp_avr_pa7_mode(24, COPROC_PA7_IRQ_OUT, 0, 4, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 24)) fail(29);
    ucp_avr_tx_frame(COPROC_CMD_PA7_STAGE, 25, COPROC_FLAG_NO_CRC, "RDY!", 4, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 25)) fail(30);
    /* Wait briefly for simulated ESP reply delay to release IRQ_OUT low */
    uint32_t w = 0;
    while (UnPa7IsHigh() && w < 50000ul) w++;
    if (UnPa7IsHigh()) fail(31);
    ucp_avr_pa7_mode(26, COPROC_PA7_FLOW, 0, 0, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 26)) fail(32);
    w = 0;
    while (!UnPa7IsHigh() && w < 50000ul) w++;
    if (!UnPa7IsHigh()) fail(33);
    mhi |= (1u << 2); MAILBOX[5] = mhi;

    /* Stage 11 (mhi bit 3): Verify simulated ESP8266 latency is non-zero via Timer1 */
    TCCR1A = 0;
    TCCR1B = _BV(CS11) | _BV(CS10); /* prescaler /64 (~447 kHz) */
    TCNT1 = 0;
    ucp_avr_ping(27, COPROC_FLAG_NO_CRC, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_PONG, 27)) fail(34);
    uint16_t dt_ping = TCNT1;
    /* Run a 2000-cycle SM83 loop (JR -2) inside already-loaded slot 0 */
    sm83_mem[0] = 0x18; sm83_mem[1] = 0xFE; /* JR -2 (infinite busy loop) */
    memcpy(abuf + sizeof(al), sm83_mem, 4);
    ucp_avr_tx_frame(COPROC_CMD_ARENA_LOAD, 28, COPROC_FLAG_NO_CRC, abuf, sizeof(al) + 4u, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 28)) fail(35);
    ucp_avr_tx_frame(COPROC_CMD_CPU_CONFIG, 29, COPROC_FLAG_NO_CRC, &cc, sizeof(cc), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 29)) fail(36);
    cs.cycle_budget = 20000ul;
    TCNT1 = 0;
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, 30, COPROC_FLAG_NO_CRC, &cs, sizeof(cs), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_CPU_RESULT, 30)) fail(37);
    uint16_t dt_cpu = TCNT1;
    MAILBOX[6] = (uint8_t)(dt_ping & 0xFFu);
    MAILBOX[7] = (uint8_t)(dt_cpu & 0xFFu);
    MAILBOX[8] = (uint8_t)(dt_cpu >> 8);
    if (dt_cpu <= dt_ping) fail(38);
    mhi |= (1u << 3); MAILBOX[5] = mhi;

    /* Stage 11b (mhi bit 5): 0xA6 short-frame PING + compact 2B MMIO_LOG drain */
    ucp_avr_tx_short(COPROC_CMD_PING, 0, 0, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_PONG, 0) || g_rx.hdr.magic != COPROC_SYNC_SHORT) fail(39);
    sm83_mem[0] = 0x3E; sm83_mem[1] = 0x5A; /* LD A, 0x5A */
    sm83_mem[2] = 0xE0; sm83_mem[3] = 0x12; /* LDH (0x12), A -> 0xFF12 */
    sm83_mem[4] = 0x76;                     /* HALT */
    memcpy(abuf + sizeof(al), sm83_mem, 6);
    ucp_avr_tx_short(COPROC_CMD_ARENA_LOAD, abuf, (uint8_t)(sizeof(al) + 6u), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 0) || g_rx.hdr.magic != COPROC_SYNC_SHORT) fail(40);
    ucp_avr_tx_short(COPROC_CMD_CPU_CONFIG, &cc, (uint8_t)sizeof(cc), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 0) || g_rx.hdr.magic != COPROC_SYNC_SHORT) fail(41);
    uint8_t ml_cfg[8] = { 1, COPROC_MMIO_LOG_PASS_THROUGH, 0x10, 0xFF, 0x3F, 0xFF, 0, 0 };
    ucp_avr_tx_short(COPROC_CMD_CPU_MMIO_LOG, ml_cfg, sizeof(ml_cfg), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 0) || g_rx.hdr.magic != COPROC_SYNC_SHORT) fail(42);
    cs.cycle_budget = 100ul;
    ucp_avr_tx_short(COPROC_CMD_CPU_STEP, &cs, (uint8_t)sizeof(cs), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_CPU_RESULT, 0) || g_rx.hdr.magic != COPROC_SYNC_SHORT) fail(43);
    ml_cfg[1] = COPROC_MMIO_LOG_PASS_THROUGH | COPROC_MMIO_LOG_DRAIN | COPROC_MMIO_LOG_COMPACT;
    ucp_avr_tx_short(COPROC_CMD_CPU_MMIO_LOG, ml_cfg, sizeof(ml_cfg), uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_MMIO_LOG_COMPACT, 0) || g_rx.hdr.magic != COPROC_SYNC_SHORT) fail(44);
    sc.hits = 0; sc.addr = 0; sc.val = 0;
    ucp_avr_apply_mmio_log_compact(ucp_avr_rx_payload(&g_rx), g_rx.hdr.length, 0xFF10u, sfx_cb, &sc);
    if (sc.hits != 1 || sc.addr != 0xFF12u || sc.val != 0x5Au) fail(45);
    mhi |= (1u << 5); MAILBOX[5] = mhi;

    /* Stage 12 (mhi bit 4): SET_BAUD(0) restore -> EXIT -> AT OK */
    ucp_avr_set_baud(20, 0, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, uart_put, 0);
    uart_tx_drain();
    if (g_at_is_115200) uart_init_115200(); else uart_init_9600();
    ucp_avr_rx_reset(&g_rx);
    ucp_avr_tx_frame(COPROC_CMD_EXIT, 21, 0, 0, 0, uart_put, 0);
    if (!wait_coproc_rsp(COPROC_RSP_ACK, 21)) fail(26);
    uart_puts("AT\r\n");
    if (!wait_substr("OK", 800000ul)) fail(27);
    mhi |= (1u << 4); MAILBOX[5] = mhi;

    MAILBOX[0] = 'P'; MAILBOX[1] = 'A'; MAILBOX[2] = 'S'; MAILBOX[3] = 'S';
    for (;;) {}
}
