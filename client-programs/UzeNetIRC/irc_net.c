/*
 * UzeNetIRC — UzeNet Coprocessor (PA7 Binary @ 596,591 bps) + UMX1 Hub + Flash Store
 *
 * Shares the exact wire protocol of weber21w/uzenet-main:
 *   - Pure binary PA7 entry (zero AT fragility; works on ESP8266 & CUzeBoxEX)
 *   - COPROC_CMD_SET_BAUD -> 596,591 bps (UBRR0=2, U2X0=0, 480 cyc/B: 960-cyc FIFO
 *     headroom clears Mode 80 VBlank HSYNC+inline-mixer ISRs AND fits a 41 B UMX1
 *     chunk in ~15 scanlines with 10+ scanlines of VBlank margin!)
 *   - COPROC_CMD_STATE_HASH -> hardware TRNG for unique default nick
 *   - COPROC_CMD_FLASH_INFO / LOAD / WRITE -> persistent config in 4 MiB flash
 *   - COPROC_CMD_UMX_IO -> Stream 4 (outbound TCP IRC) & Stream 2 (NTP wall-clock)
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#include "irc_config.h"
#include "irc_coproc_defs.h"
#include "un_coproc_boot.h"
#include "irc_spiram.h"
#include "irc_net.h"
#include "irc_proto.h"

/* Compact AVR SRAM RX buffer for coprocessor frames (max reply <= 140 B) */
#define UCP_RX_CAP 160u
static uint8_t  rx_buf[UCP_RX_CAP];
static coproc_hdr_t rx_hdr;

/* Kernel sync position for safe VBlank UART budgeting (uzeboxVideoEngineCore.s) */
extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* UMX1 stream states: 0=closed, 1=opening, 2=open */
static uint8_t  chat_st = 0u;
static uint8_t  tcp_st  = 0u;
static uint8_t  open_retry_ticks = 0u;
static uint8_t  tcp_dial_pending = 0u;
static uint8_t  tcp_close_pending = 0u;
static uint8_t  tcp_ack_pending  = 0u;
static uint8_t  chat_time_pending = 0u;
static char     tcp_target[40];

static uint8_t vblank_uart_safe(void) {
    /* Mode 80 sets SYNC_FLAG_VSYNC at end of active video (sync_phase=1, sync_pulse=9):
     *   sync_phase==1 && sync_pulse<=10 : bottom border (38..29 lines until active video)
     *   sync_phase==0                   : VSync eq pulses (29..20 lines)
     *   sync_phase==1 && sync_pulse>=245: top border (20..12 lines before line 233) */
    if (sync_phase == 0u) return 1u;
    return (uint8_t)(sync_pulse <= 10u || sync_pulse >= 245u);
}

/* =========================================================================
 * Low-Level Hardware UART (Direct Polled inside VBlank)
 * ========================================================================= */
static void spin_wait(uint16_t units) __attribute__((noinline));
static void spin_wait(uint16_t units) {
    while (units--) { for (volatile uint8_t i = 0u; i < 200u; i++) {} }
}

static void uart_set_9600(void) {
    UCSR0B = 0u;
    UCSR0A = 0u;
    UBRR0H = 0u;
    UBRR0L = 185u; /* 28,636,360 / (16 * 186) = 9,622 bps (+0.23%) */
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}

static void uart_set_fast(void) {
    UCSR0B = 0u;
    UCSR0A = 0u;
    UBRR0H = 0u;
    UBRR0L = 2u; /* 28,636,360 / (16 * 3) = 596,591 bps (480 cyc/B, 960-cyc FIFO, 0.07% ESP err) */
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}

static void uart_flush_rx(void) {
    while (UCSR0A & _BV(RXC0)) { volatile uint8_t d = UDR0; (void)d; }
}

static void uart_tx_byte(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = b;
}

static void uart_tx_buf(const void *data, uint16_t len) {
    const uint8_t *p = (const uint8_t *)data;
    while (len--) uart_tx_byte(*p++);
}

/* =========================================================================
 * Coprocessor 0xA5 / 0xA6 Framing (NO_CRC for maximum VBlank throughput)
 * ========================================================================= */
static void coproc_tx_hdr(uint8_t op, uint8_t flags, uint16_t len) {
    if (len <= 255u && !(flags & COPROC_FLAG_NO_ACK)) {
        uart_tx_byte(COPROC_SYNC_SHORT);
        uart_tx_byte(op);
        uart_tx_byte((uint8_t)len);
    } else {
        uart_tx_byte(COPROC_SYNC_MAGIC);
        uart_tx_byte(op);
        uart_tx_byte(0u);
        uart_tx_byte(flags);
        uart_tx_byte((uint8_t)(len & 0xFFu));
        uart_tx_byte((uint8_t)(len >> 8));
    }
}

static void coproc_tx_frame(uint8_t op, uint8_t flags, const void *payload, uint16_t len) {
    coproc_tx_hdr(op, flags, len);
    if (len && payload) uart_tx_buf(payload, len);
}

static uint8_t coproc_recv(uint8_t expect_op, uint16_t max_k) {
    uint16_t pos = 0u, need = COPROC_HDR_SIZE;
    while (max_k--) {
        uint8_t j = 0u;
        do {
            if (UCSR0A & _BV(RXC0)) {
                uint8_t b = UDR0;
                if (pos == 0u && b != COPROC_SYNC_MAGIC && b != COPROC_SYNC_SHORT) continue;
                if (pos < UCP_RX_CAP) rx_buf[pos] = b;
                pos++;
                if (rx_buf[0] == COPROC_SYNC_SHORT && pos == COPROC_SHORT_HDR_SIZE) {
                    rx_hdr.magic  = COPROC_SYNC_SHORT;
                    rx_hdr.opcode = rx_buf[1];
                    rx_hdr.seq    = 0u;
                    rx_hdr.flags  = COPROC_FLAG_NO_CRC;
                    rx_hdr.length = rx_buf[2];
                    pos  = COPROC_HDR_SIZE;
                    need = (uint16_t)(COPROC_HDR_SIZE + rx_hdr.length);
                } else if (rx_buf[0] == COPROC_SYNC_MAGIC && pos == COPROC_HDR_SIZE) {
                    memcpy(&rx_hdr, rx_buf, COPROC_HDR_SIZE);
                    uint8_t ftr = (rx_hdr.flags & COPROC_FLAG_NO_CRC) ? 0u : 1u;
                    if (COPROC_HDR_SIZE + rx_hdr.length + ftr > UCP_RX_CAP) {
                        pos = 0u; need = COPROC_HDR_SIZE; continue;
                    }
                    need = (uint16_t)(COPROC_HDR_SIZE + rx_hdr.length + ftr);
                }
                if (pos >= need) {
                    return (uint8_t)(rx_hdr.opcode == expect_op);
                }
            }
        } while (++j);
    }
    return 0u;
}

static const uint8_t *coproc_payload(void) {
    return rx_buf + COPROC_HDR_SIZE;
}

/* =========================================================================
 * Pure-Binary PA7 UzeNet Entry (matches UNOS / Barbarian / Megatris)
 * ========================================================================= */
static void flush_spin_10(void) {
    uart_flush_rx();
    spin_wait(10u);
}

static uint8_t pa7_enter_once(void) {
    DDRA &= (uint8_t)~_BV(PA7);
    PORTA &= (uint8_t)~_BV(PA7);
    uint16_t hi = 0u, g = 600u;
    while (hi < 140u) {
        if (!g--) return 0u;
        flush_spin_10();
        if (PINA & _BV(PA7)) hi++; else hi = 0u;
    }
    DDRA |= _BV(PA7);
    spin_wait(560u); /* ~50 ms UM_PULSE */
    DDRA &= (uint8_t)~_BV(PA7);
    for (g = 1700u; (PINA & _BV(PA7)) && g--; ) flush_spin_10();
    if (PINA & _BV(PA7)) return 0u;
    for (g = 600u; !(PINA & _BV(PA7)) && g--; ) flush_spin_10();
    if (!(PINA & _BV(PA7))) return 0u;
    spin_wait(40u);
    uart_flush_rx();
    DDRA |= _BV(PA7); /* READY */

    uint8_t st = 0u;
    for (uint8_t outer = 0u; outer < 6u; outer++) {
        for (uint16_t sp = 60000u; sp--; ) {
            for (uint8_t j = 0u; j < 16u; j++) {
                if (UCSR0A & _BV(RXC0)) {
                    uint8_t b = UDR0;
                    if (b == 0x7Eu) { if (st == 4u) return 1u; st = 1u; }
                    else if (st == 1u && b == 0x80u) st = 2u;
                    else if (st == 2u && b == 'U')   st = 3u;
                    else if (st == 3u && b == 'N')   st = 4u;
                }
            }
        }
    }
    DDRA &= (uint8_t)~_BV(PA7);
    return 0u;
}

/* =========================================================================
 * Coprocessor UMX1 Bridge Helper
 * ========================================================================= */
static uint8_t coproc_umx_io(uint8_t op, uint8_t sid, uint8_t arg0,
                             const void *data, uint16_t len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) {
    if (!g_coproc_ok) return 0u;
    if (len > 250u) len = 250u;
    uart_flush_rx();
    coproc_cmd_umx_io_t h = { op, sid, arg0, 0u };
    coproc_tx_hdr(COPROC_CMD_UMX_IO, COPROC_FLAG_NO_CRC, (uint16_t)(sizeof(h) + len));
    uart_tx_buf(&h, sizeof(h));
    if (len && data) uart_tx_buf(data, len);
    if (!coproc_recv(COPROC_RSP_UMX_IO, 96u) ||
        rx_hdr.length < sizeof(coproc_rsp_umx_io_t)) return 0u;
    const uint8_t *pl = coproc_payload();
    coproc_rsp_umx_io_t rsp;
    memcpy(&rsp, pl, sizeof(rsp));
    if (rsp_out) *rsp_out = rsp;
    if (rx_data) *rx_data = pl + sizeof(rsp);
    if (rx_len)  *rx_len  = (uint16_t)(rx_hdr.length - sizeof(rsp));
    return (uint8_t)(rsp.status == 0u);
}

static uint8_t umx_send_op(uint8_t sid, uint8_t op, const void *data, uint8_t len) {
    uint8_t pkt[36];
    if (len > 34u) len = 34u;
    pkt[0] = op;
    if (len && data) memcpy(pkt + 1u, data, len);
    coproc_rsp_umx_io_t rsp;
    return coproc_umx_io(COPROC_UMX_OP_SEND, sid, UMX_FLAG_UNRELIABLE,
                         pkt, (uint16_t)(1u + len), &rsp, NULL, NULL);
}

/* =========================================================================
 * Coprocessor Boot, TRNG, and 4 MiB Flash Config Persistence
 * ========================================================================= */
uint8_t IrcNetBootInit(void) {
    g_coproc_ok = 0u;
    g_hub_ok    = 0u;
    g_flash_ok  = 0u;
    chat_st = tcp_st = tcp_dial_pending = 0u;

    /* One-shot binary open via un_coproc_boot.h (3ms UART BREAK + SHORT_ACK)
     * straight to 596,591 bps (UBRR=5, U2X=1 -> 480 cyc/B)! */
    if (ucp_boot_open_exact(596591UL, 5u, 1u, 16384u, COPROC_OPEN_FLAG_AUTO_BORROW, NULL) != UCP_BOOT_OK) {
        return 0u;
    }

    g_coproc_ok = 1u;

    /* Probe 4 MiB Flash Store (COPROC_CMD_FLASH_INFO) */
    coproc_tx_frame(COPROC_CMD_FLASH_INFO, COPROC_FLAG_NO_CRC, NULL, 0u);
    if (coproc_recv(COPROC_RSP_FLASH_INFO, 800u) &&
        rx_hdr.length >= sizeof(coproc_rsp_flash_info_t)) {
        coproc_rsp_flash_info_t fi;
        memcpy(&fi, coproc_payload(), sizeof(fi));
        if (fi.total_bytes >= (IRC_FLASH_CFG_OFF + sizeof(irc_cfg_t)) && fi.writable) {
            g_flash_ok = 1u;
        }
    }

    return 1u;
}

uint32_t IrcNetTrng(void) {
    if (!g_coproc_ok) return 0x13572468UL;
    coproc_cmd_state_hash_t cmd = { 0xFFu, 0u, 0u, 0u };
    coproc_tx_frame(COPROC_CMD_STATE_HASH, COPROC_FLAG_NO_CRC, &cmd, sizeof(cmd));
    if (coproc_recv(COPROC_RSP_HASH_TRNG, 800u) &&
        rx_hdr.length >= sizeof(coproc_rsp_hash_trng_t)) {
        coproc_rsp_hash_trng_t r;
        memcpy(&r, coproc_payload(), sizeof(r));
        return r.hw_trng;
    }
    return 0x24681357UL;
}

uint8_t IrcNetFlashLoadCfg(irc_cfg_t *cfg) {
    if (!g_coproc_ok || !g_flash_ok) return 0u;
    coproc_cmd_flash_load_t fl;
    fl.flash_offset = IRC_FLASH_CFG_OFF;
    fl.byte_len     = (uint16_t)sizeof(irc_cfg_t);
    fl.dst_slot     = 0xFFu;
    fl.buf_type     = 0u;
    coproc_tx_frame(COPROC_CMD_FLASH_LOAD, COPROC_FLAG_NO_CRC, &fl, sizeof(fl));
    if (!coproc_recv(COPROC_RSP_DATA_BLOB, 1600u) || rx_hdr.length < sizeof(irc_cfg_t))
        return 0u;
    const irc_cfg_t *src = (const irc_cfg_t *)coproc_payload();
    if (src->magic != IRC_CFG_MAGIC || src->version != 1u) return 0u;
    memcpy(cfg, src, sizeof(irc_cfg_t));
    return 1u;
}

uint8_t IrcNetFlashSaveCfg(const irc_cfg_t *cfg) {
    if (!g_coproc_ok || !g_flash_ok) return 0u;
    coproc_cmd_flash_write_t fw;
    fw.flash_offset = IRC_FLASH_CFG_OFF;
    fw.byte_len     = (uint16_t)sizeof(irc_cfg_t);
    fw.reserved     = 0u;
    coproc_tx_hdr(COPROC_CMD_FLASH_WRITE, COPROC_FLAG_NO_CRC,
                  (uint16_t)(sizeof(fw) + sizeof(irc_cfg_t)));
    uart_tx_buf(&fw, sizeof(fw));
    uart_tx_buf(cfg, sizeof(irc_cfg_t));
    return coproc_recv(COPROC_RSP_ACK, 3200u);
}

/* =========================================================================
 * UMX1 Hub Connection & Outbound IRC TCP Stream (Stream 4) + NTP (Stream 2)
 * ========================================================================= */
uint8_t IrcNetStartHub(const uint8_t ip[4], uint16_t port) {
    if (!g_coproc_ok) return 0u;
    coproc_umx_start_t st;
    memset(&st, 0, sizeof(st));
    st.session_id = 1UL;
    st.port       = port ? port : 19991u;
    memcpy(st.ip, ip, 4u);
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = i;

    g_hub_ok = 0u;
    chat_st = 0u;
    tcp_st  = 0u;
    coproc_rsp_umx_io_t rsp;
    return coproc_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, NULL, NULL);
}

void IrcNetTcpOpen(const char *host, uint16_t port) {
    IrcRingReset();
    uint8_t i = 0u;
    while (host[i] && i < 30u) { tcp_target[i] = host[i]; i++; }
    tcp_target[i++] = ':';
    /* Lightweight decimal port formatting (zero vfprintf stack) */
    char tmp[6];
    uint8_t tn = 0u;
    uint16_t v = port;
    do { tmp[tn++] = (char)('0' + (v % 10u)); v /= 10u; } while (v);
    while (tn--) tcp_target[i++] = tmp[tn];
    tcp_target[i] = 0;
    tcp_close_pending = 0u;
    tcp_dial_pending  = 1u;
}

void IrcNetTcpClose(void) {
    tcp_dial_pending = 0u;
    IrcRingReset();
    if (g_coproc_ok && tcp_st == 2u) {
        tcp_close_pending = 1u;
    }
}

void IrcNetSendRaw(const char *s, uint16_t len) {
    IrcTxPush((const uint8_t *)s, len);
}

void IrcNetSendStr(const char *s) {
    IrcNetSendRaw(s, (uint16_t)strlen(s));
}

void IrcNetSendStr_P(const char *s_pgm) {
    char buf[64];
    uint8_t n = 0u;
    while (1) {
        char c = (char)pgm_read_byte(s_pgm++);
        if (!c) break;
        buf[n++] = c;
        if (n == sizeof(buf)) {
            IrcNetSendRaw(buf, n);
            n = 0u;
        }
    }
    if (n) IrcNetSendRaw(buf, n);
}

void IrcNetRequestTime(void) {
    if (g_coproc_ok && chat_st == 2u) {
        chat_time_pending = 1u;
    }
}

/* Called right after WaitVsync(1) during VBlank (~38 scanlines = 69k cycles!).
 * Performs at most TWO tiny 894,886 bps UMX1 ops per VBlank (~16 scanlines max),
 * guaranteeing 0 UART overruns during Mode 80 active video and crisp 60 Hz UI. */
void IrcNetVBlankPump(void) {
    if (!g_coproc_ok || !vblank_uart_safe()) return;

    /* Op 1: Always poll UMX1 event queue once (<= 8 scanlines @ 894k bps) */
    coproc_rsp_umx_io_t rsp;
    const uint8_t *pdata = NULL;
    uint16_t plen = 0u;
    if (!coproc_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, NULL, 0u, &rsp, &pdata, &plen))
        return;

    if (rsp.connected != g_hub_ok) {
        g_hub_ok = rsp.connected;
        g_ui_dirty |= DIRTY_TABS | DIRTY_STATUS;
        if (!g_hub_ok && (g_conn_state == CONN_ONLINE || g_conn_state == CONN_REGISTER || g_conn_state == CONN_TCP_DIAL)) {
            IrcProtoOnTcpClosed();
        }
    }

    if (rsp.ev_type == UMX_TYPE_OPEN_OK) {
        if (rsp.stream_id == IRC_CHAT_STREAM_ID) {
            chat_st = 2u;
            chat_time_pending = 1u;
            open_retry_ticks = 0u;
        } else if (rsp.stream_id == IRC_TCP_STREAM_ID) {
            tcp_st = 2u;
            open_retry_ticks = 0u;
        }
    } else if (rsp.ev_type == UMX_TYPE_CLOSE || rsp.ev_type == UMX_TYPE_RST) {
        if (rsp.stream_id == IRC_CHAT_STREAM_ID) chat_st = 0u;
        else if (rsp.stream_id == IRC_TCP_STREAM_ID) {
            tcp_st = 0u;
            IrcProtoOnTcpClosed();
        }
    } else if (rsp.ev_type == UMX_TYPE_DATA && plen > 0u) {
        if (rsp.stream_id == IRC_CHAT_STREAM_ID) {
            chat_st = 2u;
            if (pdata[0] == 'T' && plen >= 4u && pdata[1] < 24u && pdata[2] < 60u && pdata[3] < 60u) {
                g_clk_hour = pdata[1];
                g_clk_min  = pdata[2];
                g_clk_sec  = pdata[3];
                g_clk_synced = 1u;
                g_ui_dirty |= DIRTY_TOP;
            }
        } else if (rsp.stream_id == IRC_TCP_STREAM_ID) {
            tcp_st = 2u;
            if (pdata[0] == 'O') {
                IrcProtoOnTcpConnected();
            } else if (pdata[0] == 'X') {
                IrcProtoOnTcpClosed();
            } else if (pdata[0] == 'D' && plen > 1u) {
                IrcRxPush(pdata + 1u, (uint16_t)(plen - 1u));
                if (tcp_ack_pending < 250u) tcp_ack_pending++;
            }
        }
    }

    /* Op 2: Never chain a second UART op after a heavy DATA chunk in the same VBlank */
    if (!g_hub_ok || rsp.ev_type == UMX_TYPE_DATA || !vblank_uart_safe()) return;

    /* Retry stream open if an OPEN_OK was lost on UDP */
    if (tcp_st == 1u || chat_st == 1u) {
        if (++open_retry_ticks >= 90u) {
            open_retry_ticks = 0u;
            if (tcp_st == 1u)  tcp_st  = 0u;
            if (chat_st == 1u) chat_st = 0u;
        }
    } else {
        open_retry_ticks = 0u;
    }

    if (tcp_ack_pending > 0u && tcp_st == 2u) {
        if (umx_send_op(IRC_TCP_STREAM_ID, 'A', NULL, 0u)) tcp_ack_pending--;
    } else if (tcp_st == 0u) {
        /* Open Stream 4 (UMX_SVC_TELNET outbound TCP) FIRST for clean OPEN_OK */
        char tag[5]; strcpy_P(tag, PSTR("tnet"));
        coproc_rsp_umx_io_t orsp;
        if (coproc_umx_io(COPROC_UMX_OP_OPEN, IRC_TCP_STREAM_ID, UMX_SVC_TELNET,
                          tag, 4u, &orsp, NULL, NULL)) {
            tcp_st = 1u;
            open_retry_ticks = 0u;
        }
    } else if (tcp_st == 2u && chat_st == 0u) {
        /* Open Stream 2 (UMX_SVC_CHAT) for real-time NTP wall-clock sync */
        char tag[5]; strcpy_P(tag, PSTR("chat"));
        coproc_rsp_umx_io_t orsp;
        if (coproc_umx_io(COPROC_UMX_OP_OPEN, IRC_CHAT_STREAM_ID, UMX_SVC_CHAT,
                          tag, 4u, &orsp, NULL, NULL)) {
            chat_st = 1u;
            open_retry_ticks = 0u;
        }
    } else if (chat_time_pending && chat_st == 2u) {
        if (umx_send_op(IRC_CHAT_STREAM_ID, 'T', NULL, 0u)) chat_time_pending = 0u;
    } else if (tcp_close_pending && tcp_st == 2u) {
        if (umx_send_op(IRC_TCP_STREAM_ID, 'C', NULL, 0u)) tcp_close_pending = 0u;
    } else if (tcp_dial_pending && tcp_st == 2u) {
        if (umx_send_op(IRC_TCP_STREAM_ID, 'O', tcp_target, (uint8_t)strlen(tcp_target)))
            tcp_dial_pending = 0u;
    } else if (tcp_st == 2u && IrcTxAvail() > 0u) {
        uint8_t chunk[28];
        uint16_t n = IrcTxPop(chunk, sizeof(chunk));
        if (n) (void)umx_send_op(IRC_TCP_STREAM_ID, 'D', chunk, (uint8_t)n);
    }
}

void IrcNetShutdown(void) {
    if (!g_coproc_ok) return;
    coproc_tx_hdr(COPROC_CMD_EXIT, (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK), 0u);
    g_coproc_ok = 0u;
    g_hub_ok = 0u;
}
