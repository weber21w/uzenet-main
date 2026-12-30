/* UzeNet Coprocessor 6502 + VM I/O backend for UPETem.
 * Offloads MOS 6502 execution, 32 KiB RAM + 1 KiB VRAM + 14 KiB ROM-2 sparse
 * memory map, and vmcc-compiled PET PIA1/PIA2/VIA/timers to the ESP8266. */

#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "pet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "pet_io_vm_gen.h"
#include "pet_ieee.c"

extern uint8_t mix_buf[512];
extern volatile uint8_t mix_rd_lo;
extern volatile uint8_t mix_rd_hi;
extern volatile uint8_t mix_wr_lo;
extern volatile uint8_t mix_wr_hi;

static const uint8_t PROGMEM k_cp_adpcm4_steps[16] = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t PROGMEM k_cp_adpcm4_adj[8] = {
    -1, -1, -1, 0, 1, 2, 3, 4
};
static uint8_t g_cp_adpcm_state = 0u;
static uint8_t g_cp_adpcm_accum = 0x80u;
static uint8_t g_cp_apu_ready = 0u;

#define PET_CP_SLOT_RAM     0u
#define PET_CP_SLOT_VRAM    1u
#define PET_CP_SLOT_ROM     2u
#define PET_CP_SLOT_VM_CODE 3u
#define PET_CP_SLOT_VM_DATA 4u
#define PET_CP_VM_READ_BASE 0xA000u /* Page 10 RO alias to VM data slot for AVR reads */

#define PET_CP_RX_CAP 80u
static uint8_t g_cp_rx_buf[PET_CP_RX_CAP];
static ucp_avr_rx_t g_cp_rx;
static uint8_t g_cp_seq = 1u;
static uint8_t g_cp_ready = 0u;
static uint8_t g_cp_keys_dirty = 1u;
static uint8_t g_cp_in_session = 0u;
static uint8_t g_cp_ieee_present = 0u;

static void cp_uart_9600(void)
{
    UCSR0A = 0;
    UBRR0H = 0;
    UBRR0L = 185; /* 28.63636 MHz / (16 * 186) = 9622 bps */
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_115200(void)
{
    UCSR0A = _BV(U2X0);
    UBRR0H = 0;
    UBRR0L = 30; /* 28.63636 MHz / (8 * 31) = 115469 bps */
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_1789k(void)
{
    /* Exact 1,789,772.5 bps (U2X0=1, UBRR0=1): 160 AVR cycles/byte (~179 B/ms).
     * Fits CPU_STEP + READ_DIRTY + 131-byte ADPCM4 APU_RENDER inside one 3.94 ms
     * Mode 44 VBlank for continuous 60 Hz execution + glitch-free 15,734 Hz audio. */
    UCSR0A = _BV(U2X0);
    UBRR0H = 0;
    UBRR0L = 1;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_put(void* user, uint8_t b)
{
    (void)user;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = b;
}

static void cp_puts_P(const char* s)
{
    uint8_t c;
    while ((c = pgm_read_byte(s++)) != 0u) {
        cp_put(0, c);
    }
}

static void cp_tx_drain(void)
{
    while (!(UCSR0A & _BV(UDRE0))) {}
    WaitVsync(3u);
    while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
}

static uint8_t cp_getc_timeout(uint8_t* out, uint32_t spins)
{
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            *out = UDR0;
            return 1u;
        }
    }
    return 0u;
}

static uint8_t cp_wait_substr_P(const char* needle, uint32_t max_spins)
{
    uint8_t nlen = (uint8_t)strlen_P(needle);
    uint8_t match = 0u;
    uint8_t b;

    while (max_spins) {
        if (!cp_getc_timeout(&b, 4096ul)) {
            max_spins = (max_spins > 4096ul) ? (max_spins - 4096ul) : 0ul;
            continue;
        }
        if (b == pgm_read_byte(needle + match)) {
            match++;
            if (match == nlen) return 1u;
        } else {
            match = (b == pgm_read_byte(needle)) ? 1u : 0u;
        }
    }
    return 0u;
}

static uint8_t cp_next_seq(void)
{
    uint8_t s = g_cp_seq++;
    if (g_cp_seq == 0u) g_cp_seq = 1u;
    return s;
}

static uint8_t cp_wait_rsp(uint8_t expect_op, uint8_t expect_seq)
{
    uint8_t b;
    uint32_t idle = 0ul;

    ucp_avr_rx_reset(&g_cp_rx);
    while (idle < 1200000ul) {
        if (!cp_getc_timeout(&b, 1024ul)) {
            idle += 1024ul;
            continue;
        }
        idle = 0ul;
        if (ucp_avr_rx_feed(&g_cp_rx, b)) {
            if (g_cp_rx.hdr.opcode == expect_op && g_cp_rx.hdr.seq == expect_seq) {
                return 1u;
            }
            return 0u;
        }
    }
    return 0u;
}

static uint8_t cp_send_cmd(uint8_t op, const void* payload, uint16_t len, uint8_t expect_rsp)
{
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(op, seq, COPROC_FLAG_NO_CRC, payload, len, cp_put, 0);
    if (expect_rsp == 0u) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}

/* Stream a framed ARENA_LOAD directly from PROGMEM or a constant fill byte (0 RAM buffer). */
static uint8_t cp_arena_load_stream(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                    uint16_t byte_offset, uint16_t chunk_len,
                                    const uint8_t* pgm_src, uint8_t fill_byte, uint8_t use_pgm)
{
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + chunk_len);
    coproc_cmd_arena_load_t cmd;
    uint8_t hdr[COPROC_HDR_SIZE];
    const uint8_t* cp = (const uint8_t*)&cmd;

    cmd.slot_id = slot_id;
    cmd.buf_type = buf_type;
    cmd.total_bytes = total_bytes;
    cmd.byte_offset = byte_offset;

    hdr[0] = COPROC_SYNC_MAGIC;
    hdr[1] = COPROC_CMD_ARENA_LOAD;
    hdr[2] = seq;
    hdr[3] = COPROC_FLAG_NO_CRC;
    hdr[4] = (uint8_t)(plen & 0xFFu);
    hdr[5] = (uint8_t)(plen >> 8);

    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0u; i < chunk_len; i++) {
        cp_put(0, use_pgm ? pgm_read_byte(pgm_src + i) : fill_byte);
    }
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_arena_load_ram(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                 uint16_t byte_offset, const uint8_t* src, uint16_t chunk_len,
                                 uint8_t no_ack)
{
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + chunk_len);
    coproc_cmd_arena_load_t cmd;
    uint8_t hdr[COPROC_HDR_SIZE];
    const uint8_t* cp = (const uint8_t*)&cmd;

    cmd.slot_id = slot_id;
    cmd.buf_type = buf_type;
    cmd.total_bytes = total_bytes;
    cmd.byte_offset = byte_offset;

    hdr[0] = COPROC_SYNC_MAGIC;
    hdr[1] = COPROC_CMD_ARENA_LOAD;
    hdr[2] = seq;
    hdr[3] = COPROC_FLAG_NO_CRC | (no_ack ? COPROC_FLAG_NO_ACK : 0u);
    hdr[4] = (uint8_t)(plen & 0xFFu);
    hdr[5] = (uint8_t)(plen >> 8);

    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0u; i < chunk_len; i++) cp_put(0, src[i]);
    if (no_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_enter_session(void)
{
    if (g_cp_in_session) {
        uint8_t seq = cp_next_seq();
        ucp_avr_ping(seq, COPROC_FLAG_NO_CRC, cp_put, 0);
        if (cp_wait_rsp(COPROC_RSP_PONG, seq)) return 1u;
        g_cp_in_session = 0u;
    }

    ucp_avr_rx_init(&g_cp_rx, g_cp_rx_buf, PET_CP_RX_CAP);
    if (ucp_boot_open(UCP_BAUD_1790K, 20u, 56u, COPROC_OPEN_FLAG_AUTO_BORROW, NULL) != UCP_BOOT_OK) {
        return 0u;
    }

    g_cp_in_session = 1u;
    return 1u;
}

static uint8_t cp_get_regs(coproc_cpu_regs_6502_t* out)
{
    coproc_cmd_cpu_ctl_t ctl;
    ctl.op = COPROC_CPU_CTL_GET_REGS;
    ctl.arg0 = 0u;
    ctl.arg1 = 0u;
    if (!cp_send_cmd(COPROC_CMD_CPU_CTL, &ctl, sizeof(ctl), COPROC_RSP_CPU_REGS)) return 0u;
    if (g_cp_rx.hdr.length < sizeof(*out)) return 0u;
    memcpy(out, ucp_avr_rx_payload(&g_cp_rx), sizeof(*out));
    return 1u;
}

static uint8_t cp_set_regs(const coproc_cpu_regs_6502_t* r)
{
    struct {
        coproc_cmd_cpu_ctl_t h;
        coproc_cpu_regs_6502_t r;
    } pkt;
    pkt.h.op = COPROC_CPU_CTL_SET_REGS;
    pkt.h.arg0 = 0u;
    pkt.h.arg1 = 0u;
    pkt.r = *r;
    return cp_send_cmd(COPROC_CMD_CPU_CTL, &pkt, sizeof(pkt), COPROC_RSP_ACK);
}

u8 PetCoprocIsReady(void)
{
    return g_cp_ready;
}

void PetCoprocMarkKeyrowsDirty(void)
{
    g_cp_keys_dirty = 1u;
}

static uint8_t cp_read_vm_data(uint16_t vm_off, uint8_t* dst, uint8_t len)
{
    coproc_cmd_cpu_mem_io_t mio;
    if (!g_cp_ready || len == 0u) return 0u;
    mio.op = COPROC_MEM_OP_READ;
    mio.flags = 0u;
    mio.addr = (uint16_t)(PET_CP_VM_READ_BASE + vm_off);
    mio.len = len;
    mio.reserved = 0u;
    if (!cp_send_cmd(COPROC_CMD_CPU_MEM_IO, &mio, sizeof(mio), COPROC_RSP_CPU_MEM)) return 0u;
    if (g_cp_rx.hdr.length < (uint16_t)(sizeof(coproc_rsp_cpu_mem_t) + len)) return 0u;
    memcpy(dst, ucp_avr_rx_payload(&g_cp_rx) + sizeof(coproc_rsp_cpu_mem_t), len);
    return 1u;
}

void PetCoprocSetIeeeDisk(PetD64* d64)
{
    PetIeeeReset(d64);
    g_cp_ieee_present = (d64 != 0) ? 1u : 0u;
    if (g_cp_ready) {
        (void)cp_arena_load_ram(PET_CP_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                PET_IO_VM_DATA_BYTES, PET_IO_VM_host_ieee_present,
                                &g_cp_ieee_present, 1u, 0u);
    }
}

static void cp_service_ieee(void)
{
    uint8_t mb[PET_IO_VM_host_ieee_fn - PET_IO_VM_host_ieee_present + 20u];
    uint8_t cmd, sa, fn_len;
    uint8_t hdr_out[7];
    const uint8_t* fn_ptr = mb + (PET_IO_VM_host_ieee_fn - PET_IO_VM_host_ieee_present);

    if (!cp_read_vm_data(PET_IO_VM_host_ieee_present, mb, (uint8_t)sizeof(mb))) return;
    cmd = mb[PET_IO_VM_host_ieee_cmd - PET_IO_VM_host_ieee_present];
    sa = mb[PET_IO_VM_host_ieee_sa - PET_IO_VM_host_ieee_present];
    fn_len = mb[PET_IO_VM_host_ieee_fn_len - PET_IO_VM_host_ieee_present];
    if (fn_len > 20u) fn_len = 20u;

    hdr_out[0] = g_cp_ieee_present;
    hdr_out[1] = PET_IEEE_CMD_NONE;
    hdr_out[2] = sa;
    hdr_out[3] = fn_len;
    hdr_out[4] = 0u; /* pos */
    hdr_out[5] = 0u; /* len */
    hdr_out[6] = 1u; /* eof */

    if (cmd == PET_IEEE_CMD_OPEN) {
        PetIeeeHandleOpen(sa, fn_ptr, fn_len);
    } else if (cmd == PET_IEEE_CMD_CLOSE) {
        PetIeeeHandleClose(sa);
    } else if (cmd == PET_IEEE_CMD_EXEC) {
        PetIeeeHandleOpen(15u, fn_ptr, fn_len);
    } else if (cmd == PET_IEEE_CMD_REFILL) {
        uint8_t chunk[PET_IEEE_CHUNK_MAX];
        uint8_t eof = 1u;
        uint8_t n = PetIeeeRefill(sa, chunk, &eof);
        hdr_out[5] = n;
        hdr_out[6] = eof;
        if (n > 0u) {
            (void)cp_arena_load_ram(PET_CP_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                    PET_IO_VM_DATA_BYTES, PET_IO_VM_host_ieee_buf,
                                    chunk, n, 1u);
        }
    }

    (void)cp_arena_load_ram(PET_CP_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                            PET_IO_VM_DATA_BYTES, PET_IO_VM_host_ieee_present,
                            hdr_out, sizeof(hdr_out), 0u);
}

u8 PetCoprocReadByte(u16 addr)
{
    coproc_cmd_cpu_mem_io_t mio;
    if (!g_cp_ready) return 0x55u;
    mio.op = COPROC_MEM_OP_READ;
    mio.flags = 0u;
    mio.addr = addr;
    mio.len = 1u;
    mio.reserved = 0u;
    if (!cp_send_cmd(COPROC_CMD_CPU_MEM_IO, &mio, sizeof(mio), COPROC_RSP_CPU_MEM)) {
        return 0x55u;
    }
    if (g_cp_rx.hdr.length < sizeof(coproc_rsp_cpu_mem_t) + 1u) return 0x55u;
    return ucp_avr_rx_payload(&g_cp_rx)[sizeof(coproc_rsp_cpu_mem_t)];
}

void PetCoprocWriteByte(u16 addr, u8 value)
{
    PetCoprocWriteBlock(addr, &value, 1u);
}

void PetCoprocWriteBlock(u16 addr, const u8* src, u16 len)
{
    if (!g_cp_ready || len == 0u) return;
    while (len > 0u) {
        uint16_t chunk = (len > 256u) ? 256u : len;
        uint8_t seq = cp_next_seq();
        uint16_t plen = (uint16_t)(sizeof(coproc_cmd_cpu_mem_io_t) + chunk);
        coproc_cmd_cpu_mem_io_t mio;
        uint8_t hdr[COPROC_HDR_SIZE];
        const uint8_t* mp = (const uint8_t*)&mio;

        mio.op = COPROC_MEM_OP_WRITE;
        mio.flags = 0u;
        mio.addr = addr;
        mio.len = chunk;
        mio.reserved = 0u;

        hdr[0] = COPROC_SYNC_MAGIC;
        hdr[1] = COPROC_CMD_CPU_MEM_IO;
        hdr[2] = seq;
        hdr[3] = COPROC_FLAG_NO_CRC;
        hdr[4] = (uint8_t)(plen & 0xFFu);
        hdr[5] = (uint8_t)(plen >> 8);

        for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
        for (uint8_t i = 0u; i < (uint8_t)sizeof(mio); i++) cp_put(0, mp[i]);
        for (uint16_t i = 0u; i < chunk; i++) cp_put(0, src[i]);
        (void)cp_wait_rsp(COPROC_RSP_ACK, seq);

        addr = (u16)(addr + chunk);
        src += chunk;
        len = (u16)(len - chunk);
    }
}

/* Stream dirty 32-byte VRAM chunks directly from UDR0 into Mode 44 vram[1024] (0 B extra RAM). */
void PetCoprocSyncVram(u8 force_all)
{
    coproc_cmd_cpu_mem_io_t mio;
    uint8_t seq = cp_next_seq();
    uint8_t hdr[COPROC_HDR_SIZE];
    coproc_rsp_cpu_mem_t rsp;
    uint8_t* rp = (uint8_t*)&rsp;
    uint8_t b;
    uint16_t plen;
    uint16_t body_rem;

    if (!g_cp_ready) return;

    mio.op = COPROC_MEM_OP_READ_DIRTY;
    mio.flags = COPROC_MEM_FLAG_CLEAR | (force_all ? COPROC_MEM_FLAG_FORCE_ALL : 0u);
    mio.addr = 0u;
    mio.len = 0u;
    mio.reserved = 0u;
    ucp_avr_tx_frame(COPROC_CMD_CPU_MEM_IO, seq, COPROC_FLAG_NO_CRC, &mio, sizeof(mio), cp_put, 0);

    /* Sync on 0xA5 header */
    for (;;) {
        if (!cp_getc_timeout(&b, 800000ul)) return;
        if (b == COPROC_SYNC_MAGIC) break;
    }
    hdr[0] = b;
    for (uint8_t i = 1u; i < COPROC_HDR_SIZE; i++) {
        if (!cp_getc_timeout(&hdr[i], 400000ul)) return;
    }
    plen = (uint16_t)hdr[4] | (uint16_t)((uint16_t)hdr[5] << 8);
    if (hdr[1] != COPROC_RSP_CPU_MEM || plen < sizeof(rsp)) {
        /* Drain unexpected packet body */
        while (plen--) {
            if (!cp_getc_timeout(&b, 200000ul)) break;
        }
        return;
    }
    for (uint8_t i = 0u; i < (uint8_t)sizeof(rsp); i++) {
        if (!cp_getc_timeout(&rp[i], 400000ul)) return;
    }
    body_rem = (uint16_t)(plen - sizeof(rsp));
    for (uint8_t c = 0u; c < 32u && body_rem > 0u; c++) {
        if (!(rsp.dirty_mask & (1UL << c))) continue;
        uint16_t base = (uint16_t)c * 32u;
        for (uint8_t j = 0u; j < 32u && body_rem > 0u; j++) {
            if (!cp_getc_timeout(&b, 400000ul)) return;
            vram[base + j] = b;
            body_rem--;
        }
    }
    while (body_rem--) {
        if (!cp_getc_timeout(&b, 200000ul)) break;
    }
}

static void cp_audio_reset_buf(void)
{
    uint8_t sreg = SREG;
    cli();
    mix_rd_lo = 0u;
    mix_rd_hi = 0u;
    mix_wr_lo = 0u;
    mix_wr_hi = 0u;
    SREG = sreg;
    g_cp_adpcm_state = 0u;
    g_cp_adpcm_accum = 0x80u;
}

static uint8_t cp_adpcm4_decode_nib(uint8_t code)
{
    uint8_t step = pgm_read_byte(&k_cp_adpcm4_steps[g_cp_adpcm_state & 15u]);
    uint8_t mag = (uint8_t)(code & 7u);
    uint16_t prod = (uint16_t)((uint8_t)(mag * 2u + 1u)) * (uint16_t)step;
    uint8_t delta = (uint8_t)((prod + 4u) >> 3);
    int8_t ns;

    if (delta == 0u) delta = 1u;
    else if (delta > 127u) delta = 127u;
    if (code & 8u) {
        g_cp_adpcm_accum = (uint8_t)(g_cp_adpcm_accum - delta);
    } else {
        g_cp_adpcm_accum = (uint8_t)(g_cp_adpcm_accum + delta);
    }
    ns = (int8_t)(g_cp_adpcm_state & 15u) + (int8_t)pgm_read_byte(&k_cp_adpcm4_adj[mag]);
    if (ns < 0) ns = 0;
    else if (ns > 15) ns = 15;
    g_cp_adpcm_state = (uint8_t)ns;
    return g_cp_adpcm_accum;
}

/* Stream ADPCM4 audio from coprocessor APU directly into 512-byte HSYNC ring buffer. */
static void PetCoprocRenderAudio(void)
{
    coproc_cmd_apu_render_t cmd;
    uint8_t seq;
    uint8_t hdr[COPROC_HDR_SIZE];
    coproc_rsp_apu_pcm_t rsp;
    uint8_t* rp = (uint8_t*)&rsp;
    uint8_t b;
    uint16_t plen;
    uint16_t body_rem;
    uint16_t rd, wr, used, free_sp, want, produced;
    uint8_t sreg;

    if (!g_cp_ready || !g_cp_apu_ready) return;

    sreg = SREG;
    cli();
    rd = (uint16_t)mix_rd_lo | ((uint16_t)(mix_rd_hi & 1u) << 8);
    wr = (uint16_t)mix_wr_lo | ((uint16_t)(mix_wr_hi & 1u) << 8);
    SREG = sreg;

    used = (uint16_t)((wr - rd) & 511u);
    free_sp = (uint16_t)(511u - used);
    if (free_sp < 248u) return;

    want = 262u;
    if (used < 48u && free_sp >= 276u) want = 276u;
    else if (used > 180u) want = 248u;

    cmd.sample_count = want;
    cmd.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    cmd.flags = 0u;
    seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_APU_RENDER, seq, COPROC_FLAG_NO_CRC, &cmd, sizeof(cmd), cp_put, 0);

    for (;;) {
        if (!cp_getc_timeout(&b, 800000ul)) return;
        if (b == COPROC_SYNC_MAGIC) break;
    }
    hdr[0] = b;
    for (uint8_t i = 1u; i < COPROC_HDR_SIZE; i++) {
        if (!cp_getc_timeout(&hdr[i], 400000ul)) return;
    }
    plen = (uint16_t)hdr[4] | (uint16_t)((uint16_t)hdr[5] << 8);
    if (hdr[1] != COPROC_RSP_APU_PCM || plen < sizeof(rsp)) {
        while (plen--) {
            if (!cp_getc_timeout(&b, 200000ul)) break;
        }
        return;
    }
    for (uint8_t i = 0u; i < (uint8_t)sizeof(rsp); i++) {
        if (!cp_getc_timeout(&rp[i], 400000ul)) return;
    }
    body_rem = (uint16_t)(plen - sizeof(rsp));
    produced = 0u;

    if (rsp.out_fmt == COPROC_APU_OUT_MONO_ADPCM4_FAST16) {
        while (body_rem--) {
            if (!cp_getc_timeout(&b, 400000ul)) break;
            if (produced < rsp.sample_count) {
                mix_buf[wr] = cp_adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
                wr = (uint16_t)((wr + 1u) & 511u);
                produced++;
            }
            if (produced < rsp.sample_count) {
                mix_buf[wr] = cp_adpcm4_decode_nib((uint8_t)(b >> 4));
                wr = (uint16_t)((wr + 1u) & 511u);
                produced++;
            }
            if ((produced & 31u) == 0u) {
                sreg = SREG;
                cli();
                mix_wr_lo = (uint8_t)(wr & 0xFFu);
                mix_wr_hi = (uint8_t)((wr >> 8) & 1u);
                SREG = sreg;
            }
        }
    } else {
        while (body_rem--) {
            if (!cp_getc_timeout(&b, 400000ul)) break;
            if (produced < rsp.sample_count) {
                mix_buf[wr] = b;
                wr = (uint16_t)((wr + 1u) & 511u);
                produced++;
            }
        }
    }

    sreg = SREG;
    cli();
    mix_wr_lo = (uint8_t)(wr & 0xFFu);
    mix_wr_hi = (uint8_t)((wr >> 8) & 1u);
    SREG = sreg;
}

u8 PetCoprocResetPet(PetEmu* emu)
{
    const uint8_t* rom = PetGetRomImage(PET_ROM_VERSION_2);
    uint16_t off;

    if (!g_cp_in_session) {
        if (!cp_enter_session()) {
            g_cp_ready = 0u;
            return 0u;
        }
    }

    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) return 0u;

    /* Slot 0: 32 KiB PET RAM; zero $0000-$07FF (zero page + stack + BASIC workspace) */
    if (!cp_arena_load_stream(PET_CP_SLOT_RAM, COPROC_BUF_CPU_MEM, PET_MAX_RAM_SIZE,
                              0u, 1024u, 0, 0x00u, 0u)) return 0u;
    if (!cp_arena_load_stream(PET_CP_SLOT_RAM, COPROC_BUF_CPU_MEM, PET_MAX_RAM_SIZE,
                              1024u, 1024u, 0, 0x00u, 0u)) return 0u;

    /* Slot 1: 1 KiB PET VRAM filled with PET spaces (0x20) */
    if (!cp_arena_load_stream(PET_CP_SLOT_VRAM, COPROC_BUF_RAW, PET_VIDRAM_SIZE,
                              0u, PET_VIDRAM_SIZE, 0, 0x20u, 0u)) return 0u;

    /* Slot 2: 14 KiB PET ROM-2 streamed directly from PROGMEM */
    for (off = 0u; off < PET_ROM_SIZE; off = (uint16_t)(off + 1024u)) {
        uint16_t n = (PET_ROM_SIZE - off > 1024u) ? 1024u : (uint16_t)(PET_ROM_SIZE - off);
        if (!cp_arena_load_stream(PET_CP_SLOT_ROM, COPROC_BUF_RAW, PET_ROM_SIZE,
                                  off, n, rom + off, 0u, 1u)) return 0u;
    }

    /* Slot 3: vmcc-compiled PET I/O VM bytecode streamed from PROGMEM */
    for (off = 0u; off < PET_IO_VM_CODE_BYTES; off = (uint16_t)(off + 1024u)) {
        uint16_t n = (PET_IO_VM_CODE_BYTES - off > 1024u)
                         ? 1024u : (uint16_t)(PET_IO_VM_CODE_BYTES - off);
        if (!cp_arena_load_stream(PET_CP_SLOT_VM_CODE, COPROC_BUF_VM_CODE, PET_IO_VM_CODE_BYTES,
                                  off, n, pet_io_vm_code + off, 0u, 1u)) return 0u;
    }

    /* Slot 4: PET I/O VM data + stack */
    if (!cp_arena_load_stream(PET_CP_SLOT_VM_DATA, COPROC_BUF_VM_DATA, PET_IO_VM_DATA_BYTES,
                              0u, PET_IO_VM_DATA_BYTES, pet_io_vm_data, 0u, 1u)) return 0u;

    /* Configure 16-page sparse 4 KiB memory map */
    {
        struct {
            coproc_cmd_cpu_mem_map_t h;
            coproc_mem_region_t r[16];
        } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u;
        mm.h.first_page = 0u;
        mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0x55u;
        }
        /* $0000-$7FFF: 32 KiB RAM */
        for (uint8_t p = 0u; p < 8u; p++) {
            mm.r[p].kind = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id = PET_CP_SLOT_RAM;
            mm.r[p].slot_off = (uint16_t)((uint16_t)p * 4096u);
        }
        /* $8000-$83FF: 1 KiB VRAM, rest of page 8 unmapped 0x55 */
        mm.r[8].kind = COPROC_MAP_ARENA_RW;
        mm.r[8].slot_id = PET_CP_SLOT_VRAM;
        mm.r[8].slot_off = 0u;
        mm.r[8].limit_bytes = PET_VIDRAM_SIZE;
        /* $A000-$AFFF: read-only alias to VM data slot for AVR mailbox reads */
        mm.r[10].kind = COPROC_MAP_ARENA_RO;
        mm.r[10].slot_id = PET_CP_SLOT_VM_DATA;
        mm.r[10].slot_off = 0u;
        mm.r[10].limit_bytes = PET_IO_VM_DATA_BYTES;
        /* $C000-$DFFF: 8 KiB ROM-2 */
        mm.r[12].kind = COPROC_MAP_ARENA_RO;
        mm.r[12].slot_id = PET_CP_SLOT_ROM;
        mm.r[12].slot_off = 0x0000u;
        mm.r[13].kind = COPROC_MAP_ARENA_RO;
        mm.r[13].slot_id = PET_CP_SLOT_ROM;
        mm.r[13].slot_off = 0x1000u;
        /* $E000-$E7FF: 2 KiB ROM-2 ($E800-$EFFF handled by IO_HOOK_VM) */
        mm.r[14].kind = COPROC_MAP_ARENA_RO;
        mm.r[14].slot_id = PET_CP_SLOT_ROM;
        mm.r[14].slot_off = 0x2000u;
        mm.r[14].limit_bytes = 2048u;
        /* $F000-$FFFF: 4 KiB ROM-2 (includes 6502 vectors) */
        mm.r[15].kind = COPROC_MAP_ARENA_RO;
        mm.r[15].slot_id = PET_CP_SLOT_ROM;
        mm.r[15].slot_off = 0x2800u;

        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* Watch $8000-$83FF in 32-byte dirty chunks */
    {
        coproc_cmd_cpu_mem_io_t wc;
        wc.op = COPROC_MEM_OP_WATCH_CFG;
        wc.flags = 0u;
        wc.addr = PET_VIDRAM_ADDR;
        wc.len = PET_VIDRAM_SIZE;
        wc.reserved = 0u;
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_IO, &wc, sizeof(wc), COPROC_RSP_ACK)) return 0u;
    }

    /* Configure APU + cycle-accurate CB2 pin-stream integrator BEFORE IO_HOOK INIT_TICK */
    cp_audio_reset_buf();
    g_cp_apu_ready = 0u;
    {
        coproc_cmd_apu_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.num_voices = 1u;
        ac.flags = COPROC_APU_FLAG_SOFT_CLIP;
        ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.oversample = 1u;
        ac.out_rate = COPROC_APU_DEFAULT_RATE;
        ac.master_vol = 230u;
        ac.filt_mode = COPROC_APU_FILT_LP1_HP1;
        ac.lp_alpha = 192u;
        ac.hp_alpha = 250u;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
            coproc_apu_op_pin_cfg_t pc;
            pc.op = COPROC_APU_W_PIN_CFG;
            pc.flags = COPROC_APU_PIN_ENABLE | COPROC_APU_PIN_FILT_EN | COPROC_APU_PIN_AUTO_CPU_CYC;
            pc.vol = 220u;
            pc.pan = 0;
            pc.cpu_hz = 1000000ul;
            pc.init_cycle = 0ul;
            if (cp_send_cmd(COPROC_CMD_APU_WRITE, &pc, sizeof(pc), COPROC_RSP_ACK)) {
                g_cp_apu_ready = 1u;
            }
        }
    }

    /* Install vmcc PET I/O VM on $E800-$EFFF and run INIT tick */
    {
        coproc_cmd_cpu_io_hook_t ih;
        ih.mode = COPROC_IO_HOOK_VM;
        ih.flags = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo = PET_IO_ADDR;
        ih.io_hi = (uint16_t)(PET_IO_ADDR + PET_IO_SIZE - 1u);
        ih.code_slot = PET_CP_SLOT_VM_CODE;
        ih.data_slot = PET_CP_SLOT_VM_DATA;
        ih.entry_pc = PET_IO_VM_ENTRY_main;
        ih.stack_top = PET_IO_VM_STACK_TOP;
        ih.mbox_off = PET_IO_VM_io_mbox;
        ih.fuel_limit = 1024u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    /* Reset 6502 through sparse map ($FFFC/$FFFD reset vector) */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = PET_CP_SLOT_RAM;
        cc.init_pc = 0xFFFFu;
        cc.init_sp = 0xFDu;
        cc.flags = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* Install PC breakpoint for fast cold-start RAM probe (runtime LOAD runs via real PIA2 IEEE-488!) */
    {
        struct {
            coproc_cmd_cpu_ctl_t h;
            uint16_t bp[1];
        } bpc;
        uint8_t nbp = 0u;
#if (PET_FAST_COLD_START != 0)
        bpc.bp[nbp++] = 0xE165u; /* PET_ROM2_RAMTEST_PC */
#endif
        bpc.h.op = COPROC_CPU_CTL_SET_BREAKPOINTS;
        bpc.h.arg0 = nbp;
        bpc.h.arg1 = 0u;
        if (!cp_send_cmd(COPROC_CMD_CPU_CTL, &bpc,
                         (uint16_t)(sizeof(bpc.h) + (uint16_t)nbp * 2u), COPROC_RSP_ACK)) {
            return 0u;
        }
    }

    g_cp_ready = 1u;
    g_cp_keys_dirty = 1u;

    /* Sync IEEE-488 drive presence into VM data slot */
    if (g_cp_ieee_present) {
        (void)cp_arena_load_ram(PET_CP_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                PET_IO_VM_DATA_BYTES, PET_IO_VM_host_ieee_present,
                                &g_cp_ieee_present, 1u, 0u);
    }

    /* Sync initial CPU state */
    if (emu && emu->cpu) {
        coproc_cpu_regs_6502_t r;
        if (cp_get_regs(&r)) {
            emu->cpu->pc = r.pc;
            emu->cpu->cycles = r.total_cycles;
            emu->cpu->jammed = r.halted;
        }
    }
    return 1u;
}

u8 PetCoprocInit(PetEmu* emu)
{
    return PetCoprocResetPet(emu);
}

void PetCoprocRunVBlank(PetEmu* emu)
{
    uint32_t cycles_left = PET_CYCLES_PER_VBLANK;

    if (!g_cp_ready || !emu || !emu->cpu) return;

    /* Release held key matrix after PET_KEY_HOLD_CYCLES */
    if (emu->key_pending && emu->cpu->cycles >= emu->key_release_cycle) {
        PetKeyboardReleaseAll(emu);
    }

    while (cycles_left > 0ul) {
        if (g_cp_keys_dirty) {
            (void)cp_arena_load_ram(PET_CP_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                    PET_IO_VM_DATA_BYTES, PET_IO_VM_host_keyrows,
                                    emu->keyrows, 10u, 1u);
            g_cp_keys_dirty = 0u;
        }

        coproc_cmd_cpu_step_t cs;
        cs.cycle_budget = cycles_left;
        cs.out_offset = 0u;
        cs.out_bytes = 0u;
        if (!cp_send_cmd(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), COPROC_RSP_CPU_RESULT)) {
            break;
        }
        if (g_cp_rx.hdr.length < sizeof(coproc_rsp_cpu_result_t)) break;
        coproc_rsp_cpu_result_t cr;
        memcpy(&cr, ucp_avr_rx_payload(&g_cp_rx), sizeof(cr));

        emu->cpu->pc = cr.pc;
        emu->cpu->cycles += cr.cycles_run;
        if (cr.cycles_run >= cycles_left) cycles_left = 0ul;
        else cycles_left -= cr.cycles_run;

        if (cr.status == COPROC_CPU_STATUS_OK) {
            break;
        } else if (cr.status == COPROC_CPU_STATUS_HALTED) {
            emu->cpu->jammed = 1u;
            break;
        } else if (cr.status == COPROC_CPU_STATUS_IO_TRAP) {
            coproc_cpu_regs_6502_t r;
            if (cp_get_regs(&r)) {
                uint8_t cs_id = (uint8_t)(r.trap_val & 0x0Fu);
                uint8_t blk = (uint8_t)((r.trap_val >> 4) & 1u);
                if (cs_id == PET_CHARSET_1 || cs_id == PET_CHARSET_2) {
                    emu->charset_id = cs_id;
                }
                emu->video_blank = blk;
                if (r.trap_val & 0x80u) {
                    cp_service_ieee();
                }
            }
        } else if (cr.status == COPROC_CPU_STATUS_BREAKPOINT) {
#if (PET_FAST_COLD_START != 0)
            if (cr.pc == 0xE165u) {
                uint8_t top[2] = { (uint8_t)(emu->ram_size & 0xFFu), (uint8_t)(emu->ram_size >> 8) };
                coproc_cpu_regs_6502_t r;
                PetCoprocWriteBlock(0x0011u, top, 2u);
                if (cp_get_regs(&r)) {
                    r.pc = 0xE174u;
                    (void)cp_set_regs(&r);
                    emu->cpu->pc = r.pc;
                }
                continue;
            }
#endif
#if (PET_RUNTIME_D64_TRAP != 0)
            if (cr.pc == PET_ROM2_LOAD_SUBROUTINE) {
                if (PetPlatformRom2LoadTrap(emu) != 0u) {
                    coproc_cpu_regs_6502_t r;
                    if (cp_get_regs(&r)) {
                        uint8_t lo = PetCoprocReadByte((uint16_t)(0x0100u | (uint8_t)(r.sp + 1u)));
                        uint8_t hi = PetCoprocReadByte((uint16_t)(0x0100u | (uint8_t)(r.sp + 2u)));
                        r.sp = (uint8_t)(r.sp + 2u);
                        r.pc = (uint16_t)((((uint16_t)hi << 8) | lo) + 1u);
                        r.p &= (uint8_t)~0x01u; /* clear Carry = success */
                        (void)cp_set_regs(&r);
                        emu->cpu->pc = r.pc;
                    }
                }
                /* If trap returned 0, bp_skip_once lets the next CPU_STEP run $F322 normally. */
                continue;
            }
#endif
        } else {
            break;
        }
    }

    PetCoprocSyncVram(0u);
    PetCoprocRenderAudio();
    PetEmuSyncVideo(emu, 0u);
}
