/* Unified PA7 0x7E / 0xA5 / 0xA6 Coprocessor UART link for MegaBomber.
 *
 * Uses only 2 bytes of static SRAM (mb_cp_flags, mb_cp_seq).
 * Holds PA7 HIGH (released) during 0xA5/0xA6 coprocessor traffic so the ESP
 * pauses 0x7E UzeNet replies; any stray in-flight 0x7E bytes are seamlessly
 * routed into uart_rx_buf for pipeline_client.h.
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <string.h>
#include <uzebox.h>
#include "coproc_link.h"
#include "un_coproc_boot.h"
#include "../data/coproc_audio.inc"
#include "../kernel/spiram.h"
#include "../scanlineMixer/coprocMixer.h"
#if UART
#include "../kernel/uart_ring.h"
#endif
#include "../network/v4/un_wire.h"

extern volatile unsigned char sync_pulse;
extern volatile unsigned char sync_phase;

uint8_t MbCoprocInBottomVblank(void) {
    uint8_t sp = sync_pulse;
    return (uint8_t)(sync_phase == 3u && sp >= 4u && sp <= 22u);
}

/* Never start a multi-byte 894,886 bps UART RX during active video scanout,
 * where 1,200-1,550 cycle HSync ISRs exceed the 2-byte (640-cycle) UART FIFO.
 * During VBlank, HSync ISRs are only 176 cycles (<< 640 cycles), so this
 * returns in 0 cycles during VBlank and guarantees zero DOR0 overruns.
 * guard_lines reserves enough lines before active scanout for the reply size:
 *   6 lines (~0.38 ms) for short ACKs / 0x7E net replies (<= 30 B)
 *  24 lines (~1.52 ms) for 132 B APU PCM / 128 B flash loads. */
#ifndef MEGABOMBER_INTRO
extern volatile uint8_t mb_chat_color;
#endif

void MbCoprocWaitVblankLines(uint8_t guard_lines) {
    const uint8_t top = (uint8_t)(SYNC_HSYNC_PULSES - FIRST_RENDER_LINE + guard_lines);
#ifdef MEGABOMBER_INTRO
    const uint8_t low = (uint8_t)(SYNC_HSYNC_PULSES - FIRST_RENDER_LINE - FRAME_LINES);
#else
    const uint8_t low = (uint8_t)(SYNC_HSYNC_PULSES - FIRST_RENDER_LINE - FRAME_LINES - (mb_chat_color ? 10u : 0u));
#endif
    if (!(TIMSK1 & _BV(OCIE1A))) return;
    while (sync_pulse >= low && sync_pulse < top) { }
}
#define cp_wait_vblank_safe() MbCoprocWaitVblankLines(6u)

uint8_t  mb_cp_flags;
uint32_t mb_cp_flash_base;
static uint8_t mb_cp_seq = 1u;

static inline void cp_push_net_byte(uint8_t b) {
#if UART
    uint8_t h = uart_rx_head;
    uart_rx_buf[h & (UART_RX_BUFFER_SIZE - 1u)] = b;
    uart_rx_head = (uint8_t)(h + 1u);
#else
    (void)b;
#endif
}

void MbCoprocSetPa7Low(uint8_t low) {
    if (low) {
        PORTA &= (uint8_t)~_BV(PA7);
        DDRA  |= _BV(PA7);
    } else {
        /* Open-drain release without internal pull-up (matches un_pa7.h). */
        DDRA  &= (uint8_t)~_BV(PA7);
        PORTA &= (uint8_t)~_BV(PA7);
    }
}

void MbCoprocUartConfig(uint16_t ubrr) {
    DDRD  &= (uint8_t)~_BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
    PORTD |= _BV(PD1);
    DDRD  |= _BV(PD1);
    UCSR0B = 0u;
    UCSR0A = _BV(U2X0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
}

static inline void cp_tx_u8(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) { }
    UDR0 = b;
}

#ifdef MEGABOMBER_INTRO
static inline void cp_tx_flush(void) {
    while (!(UCSR0A & _BV(UDRE0))) { }
    UCSR0A |= _BV(TXC0);
    while (!(UCSR0A & _BV(TXC0))) { }
}

static void cp_tx_pstr(const char *p) {
    uint8_t c;
    while ((c = pgm_read_byte(p++)) != 0u) cp_tx_u8(c);
}

static void cp_delay_ms(uint16_t ms) {
    while (ms--) {
        _delay_ms(1);
        (void)PINA;
    }
}
#endif

static int16_t cp_rx_u8_ms(uint16_t ms) {
    while (ms--) {
        uint16_t spins = 1800u;
        while (spins--) {
            if (UCSR0A & _BV(RXC0)) {
                return (int16_t)UDR0;
            }
        }
    }
    return -1;
}

#ifdef MEGABOMBER_INTRO
static void cp_send_7e_esc(uint8_t c) {
    if (c == UN_DELIM || c == UN_ESCAPE) {
        cp_tx_u8(UN_ESCAPE);
        cp_tx_u8((uint8_t)(c ^ 0x20u));
    } else {
        cp_tx_u8(c);
    }
}

static uint8_t cp_crc8_7e(uint8_t crc, uint8_t byte) {
    crc ^= byte;
    for (uint8_t i = 0u; i < 8u; i++)
        crc = (uint8_t)((crc << 1) ^ ((crc & 0x80u) ? 7u : 0u));
    return crc;
}

static void cp_send_7e_frame(const uint8_t *body, uint8_t len) {
    uint8_t crc = 0u;
    cp_tx_u8(UN_DELIM);
    for (uint8_t i = 0u; i < len; i++) {
        cp_send_7e_esc(body[i]);
        crc = cp_crc8_7e(crc, body[i]);
    }
    cp_send_7e_esc(crc);
    cp_tx_u8(UN_DELIM);
}

static uint8_t cp_recv_7e_reply(uint8_t *out, uint8_t cap, uint16_t timeout_ms) {
    MbCoprocSetPa7Low(1u);
    uint8_t started = 0u, esc = 0u, n = 0u;
    uint16_t budget = timeout_ms;
    while (budget > 0u) {
        int16_t r = cp_rx_u8_ms(1u);
        if (r < 0) { budget--; continue; }
        uint8_t b = (uint8_t)r;
        if (b == UN_DELIM) {
            if (started && n >= 2u) { MbCoprocSetPa7Low(0u); return (uint8_t)(n - 1u); }
            started = 1u; esc = 0u; n = 0u;
            continue;
        }
        if (!started) continue;
        if (esc) { b ^= 0x20u; esc = 0u; }
        else if (b == UN_ESCAPE) { esc = 1u; continue; }
        if (n < cap) out[n++] = b;
    }
    MbCoprocSetPa7Low(0u);
    return 0u;
}
#endif

void MbCoprocTxShortBegin(uint8_t opcode, uint8_t len) {
    /* Async PA7 VM_STEP only transmits (no immediate RX) — skip VBlank wait so
     * ESP8266 runs the VM in parallel during the 14.2 ms active video scan! */
    if (!(opcode == COPROC_CMD_VM_STEP && MbCoprocPa7Active())) {
        MbCoprocWaitVblankLines((opcode == COPROC_CMD_FLASH_LOAD || opcode == COPROC_CMD_VOICE_APU_TICK) ? 14u :
                                (opcode == COPROC_CMD_APU_RENDER) ? 9u : 6u);
    }
    MbCoprocSetPa7Low(0u);
    cp_tx_u8(COPROC_SYNC_SHORT);
    cp_tx_u8(opcode);
    cp_tx_u8(len);
}

void MbCoprocTxRawU8(uint8_t b) {
    cp_tx_u8(b);
}

void MbCoprocTxRawU16(uint16_t v) {
    cp_tx_u8((uint8_t)(v & 0xFFu));
    cp_tx_u8((uint8_t)(v >> 8));
}

void __attribute__((noinline)) MbCoprocTxRawBuf(const void *p, uint8_t n) {
    const uint8_t *s = (const uint8_t *)p;
    while (n--) cp_tx_u8(*s++);
}

static void __attribute__((noinline)) cp_tx_vm_step_body(uint16_t budget, uint16_t in_bytes,
                                                         uint16_t resp_off, uint16_t out_bytes) {
    uint16_t w[5] = { budget, MB_COPROC_BOT_VM_REQ_OFF, in_bytes, resp_off, out_bytes };
    MbCoprocTxRawBuf(w, 10u);
    cp_tx_u8(1u); /* reset_pc = 1 */
    cp_tx_u8(0u); /* reserved */
}

void __attribute__((noinline)) MbCoprocTxVmStepHdr(uint16_t in_bytes, uint16_t out_bytes) {
    MbCoprocTxShortBegin(COPROC_CMD_VM_STEP,
                         (uint8_t)(sizeof(coproc_cmd_vm_step_t) + in_bytes));
    cp_tx_vm_step_body(65000u, in_bytes, MB_COPROC_BOT_VM_RESP_OFF, out_bytes);
}

void __attribute__((noinline)) MbCoprocTxVmStepNoAckHdr(uint16_t in_bytes) {
    uint16_t total = (uint16_t)(sizeof(coproc_cmd_vm_step_t) + in_bytes);
    MbCoprocSetPa7Low(0u);
    uint8_t seq = mb_cp_seq++;
    if (!seq) seq = mb_cp_seq++;
    uint8_t fh[6] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_VM_STEP, seq,
        (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK),
        (uint8_t)total, (uint8_t)(total >> 8)
    };
    MbCoprocTxRawBuf(fh, 6u);
    cp_tx_vm_step_body(8192u, in_bytes, 0u, 0u);
}

static const struct {
    uint32_t off;
    uint16_t len;
    uint8_t  slot;
    uint8_t  type;
} k_vm_loads[2] PROGMEM = {
    { MB_COPROC_BOT_VM_CODE_OFF, MB_COPROC_BOT_VM_CODE_BYTES, COPROC_SLOT_VM_XIP, COPROC_BUF_VM_CODE },
    { MB_COPROC_BOT_VM_DATA_OFF, MB_COPROC_BOT_VM_DATA_BYTES, 1u,                 COPROC_BUF_VM_DATA }
};

uint8_t __attribute__((noinline)) MbCoprocLoadVm(void) {
    if (!MbCoprocReady() || !MbCoprocFlashReady()) return 0u;
    coproc_cmd_flash_load_t fl;
    for (uint8_t i = 0u; i < 2u; i++) {
        fl.flash_offset = mb_cp_flash_base + pgm_read_dword(&k_vm_loads[i].off);
        fl.byte_len     = pgm_read_word(&k_vm_loads[i].len);
        fl.dst_slot     = pgm_read_byte(&k_vm_loads[i].slot);
        fl.buf_type     = pgm_read_byte(&k_vm_loads[i].type);
        if (!MbCoprocCmdShortAck(COPROC_CMD_FLASH_LOAD, &fl, (uint8_t)sizeof(fl))) return 0u;
    }
    static const coproc_cmd_vm_config_t k_vc PROGMEM = {
        COPROC_SLOT_VM_XIP, 1u, MB_COPROC_BOT_VM_ENTRY,
        MB_COPROC_BOT_VM_STACK_TOP, MB_COPROC_BOT_VM_TICK_ENTRY
    };
    coproc_cmd_vm_config_t vc;
    memcpy_P(&vc, &k_vc, sizeof(vc));
    return MbCoprocCmdShortAck(COPROC_CMD_VM_CONFIG, &vc, (uint8_t)sizeof(vc));
}

void MbCoprocTxShort(uint8_t opcode, const void *payload, uint8_t len) {
    MbCoprocTxShortBegin(opcode, len);
    const uint8_t *p = (const uint8_t *)payload;
    for (uint8_t i = 0u; i < len; i++) cp_tx_u8(p[i]);
}

void MbCoprocTxFrame(uint8_t opcode, const void *payload, uint16_t len) {
    uint8_t fl = (opcode & 0x80u) ? (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK) : COPROC_FLAG_NO_CRC;
    opcode &= 0x7Fu;
    if (!(fl & COPROC_FLAG_NO_ACK))
        MbCoprocWaitVblankLines((opcode == COPROC_CMD_FLASH_LOAD) ? 14u : 6u);
    MbCoprocSetPa7Low(0u);
    uint8_t seq = mb_cp_seq++;
    if (!seq) seq = mb_cp_seq++;
    cp_tx_u8(COPROC_SYNC_MAGIC);
    cp_tx_u8(opcode);
    cp_tx_u8(seq);
    cp_tx_u8(fl);
    cp_tx_u8((uint8_t)(len & 0xFFu));
    cp_tx_u8((uint8_t)(len >> 8));
    const uint8_t *p = (const uint8_t *)payload;
    for (uint16_t i = 0u; i < len; i++) cp_tx_u8(p[i]);
}

static uint8_t __attribute__((noinline)) cp_rx_hdr(uint8_t *out_op, uint16_t *out_len,
                                                   uint8_t *out_flags, uint16_t timeout_ms) {
    MbCoprocSetPa7Low(1u);
    uint8_t in_7e = 0u, magic = 0u;
    for (uint16_t tries = 0u; tries < 256u; tries++) {
        int16_t r = cp_rx_u8_ms((tries == 0u) ? timeout_ms : 2u);
        if (r < 0) goto fail;
        uint8_t b = (uint8_t)r;
        if (b == UN_DELIM) { in_7e ^= 1u; }
        else if (!in_7e) {
            if (b == COPROC_SYNC_SHORT || b == COPROC_SYNC_MAGIC) { magic = b; break; }
            continue;
        }
        cp_push_net_byte(b);
    }
    if (!magic) goto fail;

    uint8_t hdr[5];
    uint8_t need = (magic == COPROC_SYNC_SHORT) ? 2u : 5u;
    for (uint8_t i = 0u; i < need; i++) {
        int16_t r = cp_rx_u8_ms(10u);
        if (r < 0) goto fail;
        hdr[i] = (uint8_t)r;
    }
    *out_op    = hdr[0];
    *out_flags = (magic == COPROC_SYNC_SHORT) ? COPROC_FLAG_NO_CRC : hdr[2];
    *out_len   = (magic == COPROC_SYNC_SHORT) ? (uint16_t)hdr[1]
                                              : ((uint16_t)hdr[3] | ((uint16_t)hdr[4] << 8));
    return 1u;
fail:
    MbCoprocSetPa7Low(0u);
    return 0u;
}

static void cp_rx_end(uint8_t flags) {
    if (!(flags & COPROC_FLAG_NO_CRC)) {
        (void)cp_rx_u8_ms(6u);
    }
    MbCoprocSetPa7Low(0u);
}

uint8_t MbCoprocRxFrame(uint8_t *out_op, uint8_t *buf, uint16_t cap,
                        uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t op = 0u, flags = COPROC_FLAG_NO_CRC;
    uint16_t plen = 0u;
    if (!cp_rx_hdr(&op, &plen, &flags, timeout_ms)) return 0u;
    for (uint16_t i = 0u; i < plen; i++) {
        int16_t d = cp_rx_u8_ms(10u);
        if (d < 0) {
            MbCoprocSetPa7Low(0u);
            return 0u;
        }
        if (buf && i < cap) buf[i] = (uint8_t)d;
    }
    cp_rx_end(flags);
    if (out_op)  *out_op  = op;
    if (out_len) *out_len = plen;
    return 1u;
}

static void cp_spi_tx(uint8_t v) {
    SPDR = v;
    while (!(SPSR & _BV(SPIF))) { }
}

void MbCoprocSpiWriteRing(uint8_t wr, const uint8_t *src, uint8_t n) {
    while (n) {
        uint8_t chunk = (uint8_t)(256u - wr);
        if (chunk == 0u || chunk > n) chunk = n;
        PORTA &= (uint8_t)~_BV(PA4);
        cp_spi_tx(0x02u); /* SPI RAM WRITE */
        cp_spi_tx(0u);    /* Bank 0 */
        cp_spi_tx(0u);    /* Hi addr 0x00 */
        cp_spi_tx(wr);
        for (uint8_t i = 0u; i < chunk; i++) cp_spi_tx(*src++);
        PORTA |= _BV(PA4);
        wr = (uint8_t)(wr + chunk);
        n = (uint8_t)(n - chunk);
    }
}

uint8_t __attribute__((noinline)) MbCoprocRxVoiceApu(uint8_t st_talk[2], uint8_t mute, uint8_t *apu_dst) {
    uint8_t op = 0u, flags = COPROC_FLAG_NO_CRC;
    uint16_t plen16 = 0u;
    if (!cp_rx_hdr(&op, &plen16, &flags, 30u)) return 0u;
    uint8_t plen = (uint8_t)plen16;
    uint8_t is_va = (uint8_t)(op == COPROC_RSP_VOICE_APU);
    uint8_t valid = (uint8_t)(is_va || op == COPROC_RSP_VOICE_TICK);
    uint8_t hlen = is_va ? 8u : 2u;
    uint8_t vlen = (plen > 2u) ? (uint8_t)(plen - 2u) : 0u;
    uint8_t apu_got = 0u, wr = uvc_wr;
    for (uint8_t i = 0u; i < plen; i++) {
        int16_t d = cp_rx_u8_ms(10u);
        if (d < 0) { MbCoprocSetPa7Low(0u); return 0u; }
        uint8_t b = (uint8_t)d;
        if (!valid) continue;
        if (i < hlen) {
            if (i < 2u) st_talk[i] = b;
            else if (i == 2u) vlen = b;
            else if (i == 3u && apu_dst) apu_dst[0] = b;
        } else if (vlen) {
            vlen--;
            if (!mute) {
                uint8_t nwr = (uint8_t)((wr + 1u) & UVC_RING_MASK);
                if (nwr != uvc_rd) { uvc_ring[wr] = (int8_t)b; wr = nwr; }
            }
        } else if (is_va && apu_dst && apu_got < 84u) {
            apu_dst[1u + apu_got++] = b;
        }
    }
    cp_rx_end(flags);
    if (!mute) uvc_wr = wr;
    if (is_va && apu_dst && apu_got == 84u) return 2u;
    return (uint8_t)(valid && !is_va && plen >= 2u);
}

#ifdef MEGABOMBER_INTRO
static uint8_t cp_ping_probe(uint16_t timeout_ms) {
    MbCoprocTxShort(COPROC_CMD_PING, (const void *)0, 0u);
    coproc_rsp_pong_t pong;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!MbCoprocRxFrame(&op, (uint8_t *)&pong, sizeof(pong), &plen, timeout_ms)) return 0u;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0u;
    if (pong.capabilities & COPROC_CAP_FLASH_CACHE) mb_cp_flags |= MB_CP_FLAG_FLASH_OK;
    if (pong.capabilities & COPROC_CAP_VOICE)       mb_cp_flags |= MB_CP_FLAG_VOICE_CAP;
    if (pong.reserved & COPROC_EXT_CAP_APU)         mb_cp_flags |= MB_CP_FLAG_APU_OK;
    return 1u;
}
#endif

uint8_t MbCoprocCmdAck(uint8_t opcode, const void *payload, uint16_t len) {
    MbCoprocTxFrame(opcode, payload, len);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    return MbCoprocRxFrame(&op, (uint8_t *)0, 0u, &plen, 60u) && op == COPROC_RSP_ACK;
}

uint8_t MbCoprocCmdShortAck(uint8_t opcode, const void *payload, uint8_t len) {
    MbCoprocTxShort(opcode, payload, len);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    return MbCoprocRxFrame(&op, (uint8_t *)0, 0u, &plen, 60u) && op == COPROC_RSP_ACK;
}

#ifdef MEGABOMBER_INTRO
extern void WaitVsync(int count);

uint8_t MbCoprocFlashSlotOpen(uint32_t byte_len, uint32_t crc32) {
    coproc_cmd_flash_slot_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(cmd.tag, PSTR("MBCPAUD1"), 8u);
    cmd.byte_len = byte_len;
    cmd.crc32    = crc32;
    WaitVsync(1);
    MbCoprocTxFrame(COPROC_CMD_FLASH_SLOT, &cmd, sizeof(cmd));
    coproc_rsp_flash_slot_t rsp;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!MbCoprocRxFrame(&op, (uint8_t *)&rsp, sizeof(rsp), &plen, 200u)) return 0u;
    if (op == COPROC_RSP_ERROR) {
        /* Older firmware without COPROC_CMD_FLASH_SLOT: fall back to raw offset 0. */
        mb_cp_flash_base = 0UL;
        return 1u;
    }
    if (op != COPROC_RSP_FLASH_SLOT || plen < sizeof(rsp)) return 0u;
    if (rsp.status == COPROC_FSLOT_ST_HIT) {
        mb_cp_flash_base = rsp.flash_offset;
        MbCoprocSaveState();
        return 2u;
    }
    if (rsp.status == COPROC_FSLOT_ST_MISS) {
        mb_cp_flash_base = rsp.flash_offset;
        MbCoprocSaveState();
        return 1u;
    }
    return 0u;
}

uint8_t MbCoprocFlashSlotCommit(uint32_t crc32) {
    coproc_cmd_flash_slot_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.op = COPROC_FSLOT_OP_COMMIT;
    memcpy_P(cmd.tag, PSTR("MBCPAUD1"), 8u);
    cmd.crc32 = crc32;
    WaitVsync(1);
    MbCoprocTxFrame(COPROC_CMD_FLASH_SLOT, &cmd, sizeof(cmd));
    coproc_rsp_flash_slot_t rsp;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!MbCoprocRxFrame(&op, (uint8_t *)&rsp, sizeof(rsp), &plen, 600u)) return 0u;
    if (op == COPROC_RSP_ERROR) return 1u; /* older firmware fallback */
    return (uint8_t)(op == COPROC_RSP_FLASH_SLOT && plen >= sizeof(rsp) &&
                     rsp.status == COPROC_FSLOT_ST_COMMITTED);
}

uint8_t MbCoprocFlashWrite(uint32_t offset, const uint8_t *src, uint16_t len) {
    coproc_cmd_flash_write_t cmd;
    cmd.flash_offset = mb_cp_flash_base + offset;
    cmd.byte_len     = len;
    cmd.reserved     = 0u;
    uint16_t total = (uint16_t)(sizeof(cmd) + len);
    cp_wait_vblank_safe();
    MbCoprocSetPa7Low(0u);
    uint8_t seq = mb_cp_seq++;
    if (!seq) seq = mb_cp_seq++;
    cp_tx_u8(COPROC_SYNC_MAGIC);
    cp_tx_u8(COPROC_CMD_FLASH_WRITE);
    cp_tx_u8(seq);
    cp_tx_u8(COPROC_FLAG_NO_CRC);
    cp_tx_u8((uint8_t)(total & 0xFFu));
    cp_tx_u8((uint8_t)(total >> 8));
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_tx_u8(cp[i]);
    for (uint16_t i = 0u; i < len; i++) cp_tx_u8(src[i]);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    return MbCoprocRxFrame(&op, (uint8_t *)0, 0u, &plen, 200u) && op == COPROC_RSP_ACK;
}
#endif

uint8_t __attribute__((noinline)) MbCoprocFlashLoad(uint32_t offset, uint8_t *dst, uint16_t len) {
    coproc_cmd_flash_load_t cmd;
    cmd.flash_offset = mb_cp_flash_base + offset;
    cmd.byte_len     = len;
    cmd.dst_slot     = 0xFFu;
    cmd.buf_type     = 0u;
    MbCoprocTxShort(COPROC_CMD_FLASH_LOAD, &cmd, (uint8_t)sizeof(cmd));
    uint8_t op = 0u;
    uint16_t plen = 0u;
    return MbCoprocRxFrame(&op, dst, len, &plen, 120u) && op == COPROC_RSP_DATA_BLOB && plen == len;
}

void __attribute__((noinline)) MbCoprocSaveState(void) {
    if (mb_cp_bot_pending) MbCoprocBotCollect();
    uint8_t st[2] = { UBRR0L, mb_cp_flags };
    SpiRamWriteFrom(MB_CP_SPI_BANK, MB_CP_SPI_UBRR_ADDR, st, 2u);
    SpiRamWriteFrom(MB_CP_SPI_BANK, MB_CP_SPI_FBASE_ADDR, (uint8_t *)&mb_cp_flash_base, 4u);
}

#ifdef MEGABOMBER_INTRO
static uint8_t try_pa7_mux_boot(uint16_t boot_ubrr) {
    MbCoprocUartConfig(boot_ubrr);
    MbCoprocSetPa7Low(0u);
    /* Wait up to ~500 ms (30 VSyncs) for ESP power-on chatter to settle and
     * guarantee >= 100 ms PA7 high arming time (UN_LINK_ARM_MS). */
    uint8_t quiet = 0u;
    for (uint8_t f = 0u; f < 30u && quiet < 7u; f++) {
        WaitVsync(1);
        uint8_t got = 0u;
        while (UCSR0A & _BV(RXC0)) { (void)UDR0; got = 1u; }
        if (got) quiet = 0u;
        else quiet++;
    }

    /* Try standard 50 ms TLS PA7 pulse (3 frames) first, then 600 ms no-TLS
     * coproc PA7 pulse (36 frames, un_coproc_pulse). NEVER transmit bytes
     * before seeing the ESP's 40 ms PA7 low ACK (UN_PA7_ACK_MS), and keep
     * draining UDR0 while PA7 is high so un_output_empty() clears! */
    static const uint8_t k_pulses[2] PROGMEM = { 3u, 36u };
    static const uint8_t k_waits[2]  PROGMEM = { 120u, 30u };
    uint8_t req = UN_CAPS;
    uint8_t rep[24];
    uint8_t rn = 0u;
    for (uint8_t p = 0u; p < 2u; p++) {
        MbCoprocSetPa7Low(1u);
        WaitVsync(pgm_read_byte(&k_pulses[p]));
        MbCoprocSetPa7Low(0u);
        uint8_t saw_ack = 0u;
        uint8_t max_f = pgm_read_byte(&k_waits[p]);
        for (uint8_t f = 0u; f < max_f; f++) {
            WaitVsync(1);
            while (UCSR0A & _BV(RXC0)) (void)UDR0;
            uint8_t hi = (PINA & _BV(PA7)) ? 1u : 0u;
            if (!hi) saw_ack = 1u;
            else if (saw_ack) break;
        }
        if (!saw_ack) continue;
        WaitVsync(1);
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        /* Drain the automatic UN_ENTERED banner queued by un_session_enter(). */
        (void)cp_recv_7e_reply(rep, sizeof(rep), 40u);

        for (uint8_t t = 0u; t < 2u; t++) {
            WaitVsync(1);
            cp_send_7e_frame(&req, 1u);
            rn = cp_recv_7e_reply(rep, sizeof(rep), 120u);
            if (rn >= 2u && rep[0] == (uint8_t)(UN_CAPS | 0x80u)) break;
            WaitVsync(2);
        }
        if (rn >= 2u && rep[0] == (uint8_t)(UN_CAPS | 0x80u)) break;
    }
    if (rn < 2u || rep[0] != (uint8_t)(UN_CAPS | 0x80u)) return 0u;

    /* Upgrade PA7 baud: 1,789,772 bps (UBRR0L=1, 0.00% error, 160 cyc/byte ->
     * 320 cyc 2-byte FIFO > 218-cyc VBlank HSync, 0.78 ms per 139 B APU frame!)
     * -> 894,886 -> 149,148 -> 115,200 fallback ladder. */
    static const uint32_t k_bauds[4] PROGMEM = { 1789772UL, 894886UL, 149148UL, 115200UL };
    static const uint16_t k_ubrrs[4] PROGMEM = {
        MB_CP_UBRR_1790K, MB_CP_UBRR_895K, MB_CP_UBRR_149148, MB_CP_UBRR_115200
    };
    for (uint8_t i = 0u; i < 4u; i++) {
        uint32_t baud = pgm_read_dword(&k_bauds[i]);
        uint16_t ubrr = pgm_read_word(&k_ubrrs[i]);
        uint8_t breq[5];
        breq[0] = UN_SET_BAUD;
        breq[1] = (uint8_t)(baud & 0xFFu);
        breq[2] = (uint8_t)((baud >> 8) & 0xFFu);
        breq[3] = (uint8_t)((baud >> 16) & 0xFFu);
        breq[4] = (uint8_t)((baud >> 24) & 0xFFu);
        WaitVsync(1);
        cp_send_7e_frame(breq, 5u);
        rn = cp_recv_7e_reply(rep, sizeof(rep), 140u);
        if (rn >= 2u && rep[0] == UN_SET_BAUD_REPLY) {
            WaitVsync(2);
            MbCoprocUartConfig(ubrr);
            WaitVsync(1);
            break;
        }
    }

    MbCoprocSetPa7Low(0u);
    WaitVsync(1);
    if (cp_ping_probe(160u)) {
        mb_cp_flags |= (uint8_t)(MB_CP_FLAG_READY | MB_CP_FLAG_PA7_MUX);
        return 1u;
    }
    return 0u;
}

static uint8_t try_at_coproc_boot(uint16_t boot_ubrr) {
    (void)boot_ubrr;
    uint8_t br = ucp_boot_open_exact(UCP_BAUD_895K, 0u, COPROC_OPEN_FLAG_AUTO_BORROW, NULL);
    if (br == UCP_BOOT_BAUD_FAIL) {
        br = ucp_boot_open_exact(0UL, 185u, 0u, 0u, COPROC_OPEN_FLAG_AUTO_BORROW, NULL);
    }
    if (br != UCP_BOOT_OK) return 0u;
    if (!cp_ping_probe(160u)) return 0u;
    mb_cp_flags |= MB_CP_FLAG_READY;
    return 1u;
}

uint8_t MbCoprocColdInit(void) {
    if (MbCoprocReady()) return 1u;
    mb_cp_flags = 0u;
    /* Cold boot: NEVER transmit raw UART bytes before PA7 ACK, because an
     * active unvarnished TLS translink would forward them to the room server. */
    if (try_pa7_mux_boot(MB_CP_UBRR_9600) || try_pa7_mux_boot(MB_CP_UBRR_115200) ||
        try_at_coproc_boot(MB_CP_UBRR_9600) || try_at_coproc_boot(MB_CP_UBRR_115200)) {
        MbCoprocSaveState();
        return 1u;
    }
    return 0u;
}
#endif /* MEGABOMBER_INTRO */

uint8_t  mb_cp_bot_pending;
uint8_t  mb_cp_bot_have_pads;
uint8_t  mb_cp_bot_need_load;
uint8_t  mb_cp_bot_tx_next;
uint16_t mb_cp_bot_pads[4];

void __attribute__((noinline)) MbCoprocBotCollect(void) {
    if (!mb_cp_bot_pending) return;
    mb_cp_bot_pending = 0u;
    uint8_t rx[20];
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!MbCoprocRxFrame(&op, rx, (uint16_t)sizeof(rx), &plen, 25u)) return;
    if (op == COPROC_RSP_ERROR) {
        mb_cp_bot_need_load = 1u;
        return;
    }
    if (op != COPROC_RSP_VM_RESULT || plen < 20u || rx[0] != COPROC_VM_STATUS_HALTED) return;
    if (rx[16] != 0x71u || rx[17] != 0xB0u) return;
    memcpy(mb_cp_bot_pads, rx + 8u, 8u);
    mb_cp_bot_have_pads = 1u;
}

uint8_t __attribute__((noinline)) MbCoprocWarmAttach(void) {
    uint8_t st[9];
    SpiRamReadInto(MB_CP_SPI_BANK, MB_CP_SPI_UBRR_ADDR, st, 9u);
#ifndef MEGABOMBER_INTRO
    mb_cp_rules = (st[8] == (uint8_t)((uint8_t)~st[7] ^ 0xA5u)) ? (uint8_t)(st[7] & 0x0Fu) : 0u;
#endif
    if ((st[1] & MB_CP_FLAG_READY) && st[0] && st[0] <= MB_CP_UBRR_115200) {
        mb_cp_flags = st[1];
        memcpy(&mb_cp_flash_base, st + 3u, 4u);
        MbCoprocUartConfig(st[0]);
        MbCoprocSetPa7Low(0u);
#ifdef MEGABOMBER_INTRO
        if (cp_ping_probe(40u)) {
            MbCoprocSaveState();
            return 1u;
        }
#else
        MbCoprocTxShort(COPROC_CMD_PING, (const void *)0, 0u);
        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (MbCoprocRxFrame(&op, (uint8_t *)0, 0u, &plen, 40u) && op == COPROC_RSP_PONG) {
            return 1u;
        }
#endif
    }
#ifdef MEGABOMBER_INTRO
    return MbCoprocColdInit();
#else
    mb_cp_flags = 0u;
    return 0u;
#endif
}

#ifndef MEGABOMBER_INTRO
extern void MbAdpcmSuspendForSpi(void);
extern void MbAdpcmResumeAfterSpi(void);

uint8_t  mb_cp_rules;
uint8_t  mb_replay_mode;
uint16_t mb_replay_seed;
uint16_t mb_replay_idx;
uint16_t mb_replay_total;

uint8_t mb_stat_local_p = 255u;
uint8_t mb_stat_rd[3];

void __attribute__((noinline)) MbCoprocSpiXfer(uint16_t addr, void *buf, uint8_t len, uint8_t flags) {
    uint8_t bank = (uint8_t)((flags >> 1) & 1u);
    MbAdpcmSuspendForSpi();
    if (flags & 1u) SpiRamWriteFrom(bank, addr, buf, len);
    else            SpiRamReadInto(bank, addr, (uint8_t *)buf, len);
    MbAdpcmResumeAfterSpi();
}

void __attribute__((noinline)) MbCoprocSetRules(uint8_t rules) {
    uint8_t rb[2];
    mb_cp_rules = (uint8_t)(rules & 0x0Fu);
    rb[0] = mb_cp_rules;
    rb[1] = (uint8_t)((uint8_t)~mb_cp_rules ^ 0xA5u);
    MbCoprocSpiXfer(MB_CP_SPI_RULES_ADDR, rb, 2u, 3u);
}

uint8_t __attribute__((noinline)) MbReplayStep(uint8_t pads[4]) {
    uint8_t m = mb_replay_mode;
    uint16_t idx = mb_replay_idx;
    if (m == 1u) {
        if (idx >= MB_REPLAY_MAX_FRAMES) return 0u;
        mb_replay_total = (uint16_t)(idx + 1u);
    } else if (m != 2u || idx >= mb_replay_total) {
        return 0u;
    }
    MbCoprocSpiXfer((uint16_t)(MB_REPLAY_HDR_ADDR + (idx << 2)), pads, 4u, (uint8_t)(m == 1u));
    mb_replay_idx = (uint16_t)(idx + 1u);
    return 1u;
}

#if MAP == 0
static const uint8_t k_fkv_put_hdr[20] PROGMEM = {
    COPROC_FKV_OP_PUT, 0u, (uint8_t)sizeof(MbCareerStats_t), 0u,
    'M','B','C','P','S','T','A','T','1', 0u,0u,0u,0u,0u,0u,0u
};

void __attribute__((noinline)) MbCoprocStatsXfer(uint8_t is_put, MbCareerStats_t *st) {
    /* Share ONE 36-byte union for TX pkt and RX reply (saves 24 B stack) and
     * flush dirty child-map updates iteratively (zero recursion!). */
    union {
        struct {
            coproc_cmd_flash_kv_t hdr;
            MbCareerStats_t       val;
        } pkt;
        uint8_t rx[8u + sizeof(MbCareerStats_t)];
    } u;
    uint8_t op = 0u, ok = 0u;
    uint16_t plen = 0u;

    if (!is_put) {
        MbCoprocSpiXfer(MB_CP_SPI_STATS_ADDR, st, (uint8_t)sizeof(*st), 2u);
        if (st->magic == 0xC7u && (st->ver & 0x80u)) {
            st->ver &= 0x7Fu;
            is_put = 1u; /* promote to PUT to flush dirty child-map stats! */
        }
    }
    if (is_put) MbCoprocSpiXfer(MB_CP_SPI_STATS_ADDR, st, (uint8_t)sizeof(*st), 3u);
    if (MbCoprocReady()) {
        memcpy_P(&u.pkt.hdr, k_fkv_put_hdr, 20u);
        if (!is_put) { u.pkt.hdr.op = COPROC_FKV_OP_GET; u.pkt.hdr.value_len = 0u; }
        else         { u.pkt.val = *st; }
        MbCoprocTxShort(COPROC_CMD_FLASH_KV, &u.pkt,
                        (uint8_t)(sizeof(u.pkt.hdr) + (is_put ? sizeof(u.pkt.val) : 0u)));
        if (MbCoprocRxFrame(&op, u.rx, (uint16_t)sizeof(u.rx), &plen, is_put ? 250u : 80u) &&
            !is_put && op == COPROC_RSP_FLASH_KV && plen >= 8u) {
            if (u.rx[0] == COPROC_FKV_ST_OK && plen >= (8u + sizeof(*st)) && u.rx[8u + 14u] == 0xC7u) {
                memcpy(st, u.rx + 8u, sizeof(*st));
                ok = 1u;
            } else if (u.rx[0] == COPROC_FKV_ST_NOT_FOUND) {
                memset(st, 0, sizeof(*st));
                st->magic = 0xC7u; st->ver = 1u;
                ok = 1u;
            }
        }
    }
    if (!is_put) {
        if (!ok && st->magic != 0xC7u) {
            memset(st, 0, sizeof(*st));
            st->magic = 0xC7u; st->ver = 1u;
        }
        MbCoprocSpiXfer(MB_CP_SPI_STATS_ADDR, st, (uint8_t)sizeof(*st), 3u);
    }
}

void __attribute__((noinline)) MbCoprocStatsPrime(void) {
    MbCareerStats_t st;
    MbCoprocStatsXfer(0u, &st);
}
#endif

void __attribute__((noinline)) MbCoprocStatsCommitRound(uint8_t flags) {
    if (mb_stat_local_p >= 4u) return;
    MbCareerStats_t st;
#if MAP == 0
    MbCoprocStatsXfer(0u, &st);
#else
    MbCoprocSpiXfer(MB_CP_SPI_STATS_ADDR, &st, (uint8_t)sizeof(st), 2u);
    if (st.magic != 0xC7u) { mb_stat_local_p = 255u; return; }
#endif
    uint8_t add[6] = {
        (uint8_t)((flags >> 1) & 1u),
        (uint8_t)(flags & 1u),
        (uint8_t)(((flags & 6u) == 6u) ? 1u : 0u),
        mb_stat_rd[0], mb_stat_rd[1], mb_stat_rd[2]
    };
    uint16_t *p = &st.matches;
    for (uint8_t i = 0u; i < 6u; i++) p[i] = (uint16_t)(p[i] + add[i]);
    if (flags & 2u) {
        if (flags & 4u) {
            if (++st.streak > st.best_streak) st.best_streak = st.streak;
        } else {
            st.streak = 0u;
        }
    }
    mb_stat_local_p = 255u;
#if MAP == 0
    MbCoprocStatsXfer(1u, &st);
#else
    st.ver |= 0x80u; /* flushed to ESP Flash KV on return to Setup/Extras */
    MbCoprocSpiXfer(MB_CP_SPI_STATS_ADDR, &st, (uint8_t)sizeof(st), 3u);
#endif
}
#endif /* !MEGABOMBER_INTRO */
