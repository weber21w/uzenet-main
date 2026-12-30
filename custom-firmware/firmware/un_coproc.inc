/* Opt-in Uzenet coprocessor mode (AT+COPROC=<mode>[,<baud>[,<arena_bytes>]]).
 * Zero static arena/framebuffer/RX DRAM while inactive: all large buffers are
 * lazily allocated on entry (or on first 0xA5 frame during PA7 mode) and freed
 * on COPROC_CMD_EXIT.
 * Reuses existing UzeNet PA7 networking via idle-boundary 0x7E/0xA5 UART muxing
 * (no duplicate raw UDP stack). */
#ifdef CONFIG_UN_COPROC
#include "uzenet_coproc.h"
#ifdef CONFIG_UN_VOICE
#include "un_voice_core.h"
#ifdef CONFIG_UN_RELAY
#ifndef UN_NET_HOST_TEST
#include "lwip/netdb.h"
#else
#include <netdb.h>
#endif
#endif
#endif
#include <stdlib.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"
#if defined(CONFIG_IDF_TARGET_ESP8266)
#include "esp_clk.h"
#include "esp_wifi.h"
#if !defined(CONFIG_ESPTOOLPY_FLASHSIZE_1MB)
#include "esp_spi_flash.h"
#include "esp8266/rom_functions.h" /* g_rom_flashchip */
extern uint32_t spi_flash_get_id(void);
#define UN_COPROC_FLASH_CACHE_ESP8266 1
#endif
#endif

#ifndef UN_COPROC_ARENA_BYTES
#define UN_COPROC_ARENA_BYTES 16384u
#endif
#ifndef UN_COPROC_ONLINE_ARENA_BYTES
#define UN_COPROC_ONLINE_ARENA_BYTES 10496u
#endif

/* 4 x 256 B (1 KiB) lazily allocated RAM block cache for upper-flash reads.
 * Eliminates repeated spi_flash_read() critical sections & cache flushes on
 * sequential/tiled FLASH_SLOT and CPU FLASH_RO reads (~35 us aligned miss). */
#define UCP_FCACHE_LINES 4u
#define UCP_FCACHE_BSIZE 256u
typedef struct {
    uint32_t tag[UCP_FCACHE_LINES];   /* block_index = abs_off >> 8, 0xFFFFFFFF = empty */
    uint8_t  data[UCP_FCACHE_LINES][UCP_FCACHE_BSIZE];
    uint8_t  next_rr;
} ucp_fcache_t;

static volatile bool ucp_active;   /* true only in standalone AT+COPROC mode */
static coproc_ctx_t *ucp_ctx;
static coproc_rx_t  *ucp_rx;
static uint32_t      ucp_saved_baud;
static uint32_t      ucp_last_rx_ms;
static uint8_t       ucp_reply_flags;
static int           ucp_pa7_prev = 1;
static bool          ucp_pa7_driving_low;
static bool          ucp_borrowed_client;
static bool          ucp_turbo_active;
static bool          ucp_ps_active;
static bool          ucp_stopped_wifi;
static ucp_fcache_t *ucp_fcache;
static uint16_t      ucp_uart_rx_hwm;
static uint16_t      ucp_uart_rx_ovf;
static uint16_t      ucp_flash_hits;
static uint16_t      ucp_flash_misses;
#ifdef CONFIG_UN_VOICE
static un_voice_ctx_t *ucp_voice_ctx;
#ifdef CONFIG_UN_RELAY
static int                 ucp_voice_fd = -1;
static struct sockaddr_in  ucp_voice_peer;
static bool                ucp_voice_peer_valid;
#endif

#ifdef UN_COPROC_FLASH_CACHE_ESP8266
static int ucp_flash_read(void *user, uint32_t off, uint8_t *dst, uint16_t len);
#endif

static uint32_t ucp_voice_now_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000u);
}

#ifdef CONFIG_UN_RELAY
static uint32_t ucp_voice_fnv1a(const uint8_t *data, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0u; i < n; ++i) { h ^= data[i]; h *= 16777619u; }
    return h ? h : 1u;
}
#endif

static void ucp_voice_reset(void) {
#ifdef CONFIG_UN_RELAY
    if (un_client_ready()) uc_set_voice_rx(&un_client, NULL, NULL);
    if (ucp_voice_fd >= 0) {
        close(ucp_voice_fd);
        ucp_voice_fd = -1;
    }
    ucp_voice_peer_valid = false;
    memset(&ucp_voice_peer, 0, sizeof(ucp_voice_peer));
#endif
    if (ucp_voice_ctx) {
        un_voice_close(ucp_voice_ctx);
        free(ucp_voice_ctx);
        ucp_voice_ctx = NULL;
    }
}

static void ucp_voice_send_udp(void *user, const uint8_t *pkt, uint16_t len) {
    (void)user;
    if (!ucp_voice_ctx || !ucp_voice_ctx->active || !pkt || !len) return;
#ifdef CONFIG_UN_RELAY
    if (ucp_voice_ctx->mode == UN_VOICE_MODE_UZENET_SESSION) {
        if (un_client_ready() && un_client.state >= UC_WAITING && un_client.state <= UC_READY) {
            uint8_t rec[UV3_VOICE_MAX_REC];
            uint8_t rlen = uv3_pack_voice_from_uv(pkt, len, rec);
            if (rlen) (void)uc_voice_queue(&un_client, rec, rlen, un_now());
        }
        return;
    }
    if (ucp_voice_fd >= 0 && ucp_voice_peer_valid) {
        (void)sendto(ucp_voice_fd, pkt, len, 0,
                     (struct sockaddr *)&ucp_voice_peer, sizeof(ucp_voice_peer));
    }
#endif
}

#ifdef CONFIG_UN_RELAY
static bool ucp_voice_resolve_peer(const char *host, uint16_t port) {
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (!host || !host[0] || !port) return false;
    uint32_t ip = (uint32_t)inet_addr(host);
    if (ip != INADDR_NONE) {
        sa.sin_addr.s_addr = ip;
        ucp_voice_peer = sa;
        return true;
    }
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hints, &res) == 0 && res) {
        memcpy(&sa.sin_addr, &((struct sockaddr_in *)res->ai_addr)->sin_addr, sizeof(sa.sin_addr));
        freeaddrinfo(res);
        ucp_voice_peer = sa;
        return true;
    }
    if (res) freeaddrinfo(res);
    return false;
}

static void ucp_voice_poll_udp(uint32_t now_ms) {
    if (!ucp_voice_ctx || !ucp_voice_ctx->active || ucp_voice_fd < 0) return;
    uint8_t pkt[UN_VOICE_UDP_MAX_PKT];
    for (unsigned budget = 0u; budget < 8u; ++budget) {
        struct sockaddr_in from;
        socklen_t flen = (socklen_t)sizeof(from);
        int n = recvfrom(ucp_voice_fd, pkt, sizeof(pkt), 0,
                         (struct sockaddr *)&from, &flen);
        if (n <= 0) break;
        if (!ucp_voice_peer_valid && ucp_voice_ctx->mode == UN_VOICE_MODE_P2P_UDP) {
            ucp_voice_peer = from;
            ucp_voice_peer_valid = true;
            ucp_voice_ctx->remote_port = ntohs(from.sin_port);
        }
        un_voice_rx_udp(ucp_voice_ctx, pkt, (uint16_t)n, now_ms);
    }
}

static void ucp_voice_on_rx(void *user, const uint8_t *rec, uint8_t len, uint32_t now) {
    (void)user;
    if (!ucp_voice_ctx || !ucp_voice_ctx->active) return;
    uint8_t uv_pkt[UN_VOICE_UDP_MAX_PKT];
    uint16_t uv_len = uv3_unpack_voice_to_uv(rec, len, ucp_voice_ctx->room_id,
                                             uv_pkt, (uint16_t)sizeof(uv_pkt));
    if (uv_len) un_voice_rx_udp(ucp_voice_ctx, uv_pkt, uv_len, now);
}

uint8_t ue_voice_open_auto(UrClient *c, uint32_t now) {
    (void)now;
    if (!c) return 0u;
    ucp_voice_reset();
    ucp_voice_ctx = (un_voice_ctx_t *)calloc(1, sizeof(*ucp_voice_ctx));
    if (!ucp_voice_ctx) return 0u;
    {
#ifdef UN_COPROC_FLASH_CACHE_ESP8266
        un_voice_plat_t pl = { NULL, ucp_voice_send_udp, ucp_flash_read };
#else
        un_voice_plat_t pl = { NULL, ucp_voice_send_udp, NULL };
#endif
        un_voice_init(ucp_voice_ctx, &pl);
    }
    uint32_t room_id = ucp_voice_fnv1a(c->match, sizeof(c->match));
    uc_set_voice_rx(c, ucp_voice_on_rx, NULL);
    un_voice_open(ucp_voice_ctx, UN_VOICE_MODE_UZENET_SESSION,
                  UN_VOICE_CODEC_ADPCM4, UN_VOICE_CODEC_ADPCM4,
                  4u, (uint8_t)(UN_VOICE_CFG_FULL_DUPLEX | UN_VOICE_CFG_MIX_MULTI | UN_VOICE_CFG_TX_VAD),
                  room_id, c->peer, 0u, 0u);
    return 1u;
}

void ue_voice_write_cb(UrClient *c, const uint8_t *p, uint8_t n, uint32_t now) {
    (void)c;
    if (!ucp_voice_ctx || !ucp_voice_ctx->active || !p || !n) return;
    (void)un_voice_tick(ucp_voice_ctx, p[0], 0u, p + 1u, (uint8_t)(n - 1u), NULL, NULL, NULL, 0u, now);
}

uint8_t ue_voice_poll_push(UrClient *c, uint8_t out[24], uint32_t now) {
    (void)c;
    if (!ucp_voice_ctx || !ucp_voice_ctx->active) return 0u;
    uint8_t st = 0u, talkers = 0u;
    uint8_t rx_n = un_voice_tick(ucp_voice_ctx, 0u, 22u, NULL, 0u, &st, &talkers, out + 2u, 22u, now);
    out[0] = st;
    out[1] = talkers;
    return (uint8_t)(2u + rx_n);
}
#endif

static void ucp_voice_fill_status(coproc_rsp_voice_status_t *st, uint8_t err) {
    memset(st, 0, sizeof(*st));
    st->err_code = err;
    if (ucp_voice_ctx && ucp_voice_ctx->active) {
        st->call_state = ucp_voice_ctx->call_state;
        st->peer_count = un_voice_active_peer_count(ucp_voice_ctx, ucp_voice_now_ms());
        st->uart_codec = ucp_voice_ctx->uart_codec;
        st->local_port = ucp_voice_ctx->local_port;
        st->sample_div = ucp_voice_ctx->sample_div;
    }
}

static int ucp_voice_io(void *user, uint8_t opcode,
                        const uint8_t *payload, uint16_t len,
                        uint8_t *out_opcode,
                        uint8_t *out_buf, uint16_t out_cap,
                        uint16_t *out_len) {
    (void)user;
    if (!out_opcode || !out_buf || !out_len) return -1;
    *out_len = 0u;
    uint32_t now_ms = ucp_voice_now_ms();
    switch (opcode) {
        case COPROC_CMD_VOICE_OPEN: {
            coproc_cmd_voice_open_t cmd;
            coproc_rsp_voice_status_t st;
            uint16_t bound_port = 0u;
            if (len < sizeof(cmd) || out_cap < sizeof(st)) return -1;
            memcpy(&cmd, payload, sizeof(cmd));
            if ((uint16_t)(sizeof(cmd) + cmd.host_len) > len) return -1;
            ucp_voice_reset();
            ucp_voice_ctx = (un_voice_ctx_t *)calloc(1, sizeof(*ucp_voice_ctx));
            if (!ucp_voice_ctx) {
                ucp_voice_fill_status(&st, 1u);
                memcpy(out_buf, &st, sizeof(st));
                *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
                return 0;
            }
            {
#ifdef UN_COPROC_FLASH_CACHE_ESP8266
                un_voice_plat_t pl = { NULL, ucp_voice_send_udp, ucp_flash_read };
#else
                un_voice_plat_t pl = { NULL, ucp_voice_send_udp, NULL };
#endif
                un_voice_init(ucp_voice_ctx, &pl);
            }
            if (cmd.mode == UN_VOICE_MODE_UZENET_SESSION) {
#ifdef CONFIG_UN_RELAY
                if (un_client_ready()) {
                    if (cmd.room_id == 0u) {
                        cmd.room_id = (un_client.state >= UC_BINDING)
                                          ? ucp_voice_fnv1a(un_client.match, sizeof(un_client.match))
                                          : 0x554E5631u;
                    }
                    if (cmd.peer_id == 0u && un_client.state >= UC_BINDING) {
                        cmd.peer_id = un_client.peer;
                    }
                    uc_set_voice_rx(&un_client, ucp_voice_on_rx, NULL);
                }
#endif
            } else if (cmd.mode != UN_VOICE_MODE_LOOPBACK) {
#ifdef CONFIG_UN_RELAY
                if (ucp_stopped_wifi) {
                    ucp_voice_reset();
                    ucp_voice_fill_status(&st, 2u);
                    memcpy(out_buf, &st, sizeof(st));
                    *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
                    return 0;
                }
                int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
                if (fd < 0) {
                    ucp_voice_reset();
                    ucp_voice_fill_status(&st, 2u);
                    memcpy(out_buf, &st, sizeof(st));
                    *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
                    return 0;
                }
                {
                    int reuse = 1;
                    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
                }
                {
                    int fl = fcntl(fd, F_GETFL, 0);
                    if (fl >= 0) (void)fcntl(fd, F_SETFL, fl | O_NONBLOCK);
                }
                struct sockaddr_in sa;
                socklen_t salen = (socklen_t)sizeof(sa);
                memset(&sa, 0, sizeof(sa));
                sa.sin_family = AF_INET;
                sa.sin_addr.s_addr = htonl(INADDR_ANY);
                sa.sin_port = htons(cmd.local_port);
                if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
                    close(fd);
                    ucp_voice_reset();
                    ucp_voice_fill_status(&st, 3u);
                    memcpy(out_buf, &st, sizeof(st));
                    *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
                    return 0;
                }
                ucp_voice_fd = fd;
                if (getsockname(fd, (struct sockaddr *)&sa, &salen) == 0) {
                    bound_port = ntohs(sa.sin_port);
                } else {
                    bound_port = cmd.local_port;
                }
                if (cmd.host_len > 0u) {
                    char host[128];
                    uint8_t copy_n = cmd.host_len < (sizeof(host) - 1u)
                                         ? cmd.host_len
                                         : (uint8_t)(sizeof(host) - 1u);
                    memcpy(host, payload + sizeof(cmd), copy_n);
                    host[copy_n] = '\0';
                    ucp_voice_peer_valid = ucp_voice_resolve_peer(host, cmd.remote_port);
                }
#else
                ucp_voice_reset();
                ucp_voice_fill_status(&st, 2u);
                memcpy(out_buf, &st, sizeof(st));
                *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
                return 0;
#endif
            } else {
                bound_port = cmd.local_port;
            }
            un_voice_open(ucp_voice_ctx, cmd.mode, cmd.uart_codec, cmd.net_codec,
                          cmd.sample_div, cmd.cfg_flags, cmd.room_id, cmd.peer_id,
                          bound_port, cmd.remote_port);
            ucp_voice_fill_status(&st, 0u);
            memcpy(out_buf, &st, sizeof(st));
            *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
            return 0;
        }
        case COPROC_CMD_VOICE_CLOSE: {
            coproc_rsp_voice_status_t st;
            if (out_cap < sizeof(st)) return -1;
            ucp_voice_reset();
            ucp_voice_fill_status(&st, 0u);
            memcpy(out_buf, &st, sizeof(st));
            *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
            return 0;
        }
        case COPROC_CMD_VOICE_CTRL: {
            coproc_cmd_voice_ctrl_t cmd;
            coproc_rsp_voice_status_t st;
            if (len < sizeof(cmd) || out_cap < sizeof(st)) return -1;
            memcpy(&cmd, payload, sizeof(cmd));
            if (ucp_voice_ctx && ucp_voice_ctx->active) {
                un_voice_ctrl(ucp_voice_ctx, cmd.tx_gain, cmd.rx_gain, cmd.ctrl_flags, cmd.mute_peer_mask);
                if (len >= sizeof(cmd) + 1u) un_voice_set_fx(ucp_voice_ctx, payload[sizeof(cmd)]);
                if (len >= sizeof(cmd) + 1u + UN_VOICE_MAX_PEERS)
                    un_voice_set_peer_gains(ucp_voice_ctx, payload + sizeof(cmd) + 1u);
                ucp_voice_fill_status(&st, 0u);
            } else ucp_voice_fill_status(&st, 4u);
            memcpy(out_buf, &st, sizeof(st));
            *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
            return 0;
        }
        case COPROC_CMD_VOICE_CLIP: {
            coproc_cmd_voice_clip_t cmd;
            coproc_rsp_voice_status_t st;
            if (len < sizeof(cmd) || out_cap < sizeof(st)) return -1;
            memcpy(&cmd, payload, sizeof(cmd));
            if (ucp_voice_ctx && ucp_voice_ctx->active) {
                un_voice_clip(ucp_voice_ctx, cmd.flash_off, cmd.byte_len, cmd.codec, cmd.gain, cmd.flags);
                ucp_voice_fill_status(&st, 0u);
            } else ucp_voice_fill_status(&st, 4u);
            memcpy(out_buf, &st, sizeof(st));
            *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
            return 0;
        }
#if !defined(__XTENSA__) || defined(CONFIG_UN_VOICE_PHONE)
        case COPROC_CMD_VOICE_DTMF: {
            coproc_cmd_voice_dtmf_t cmd;
            coproc_rsp_voice_status_t st;
            if (len < sizeof(cmd) || out_cap < sizeof(st)) return -1;
            memcpy(&cmd, payload, sizeof(cmd));
            if (ucp_voice_ctx && ucp_voice_ctx->active) {
                un_voice_dtmf(ucp_voice_ctx, cmd.tone_id, cmd.duration_ms, cmd.flags);
                ucp_voice_fill_status(&st, 0u);
            } else ucp_voice_fill_status(&st, 4u);
            memcpy(out_buf, &st, sizeof(st));
            *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
            return 0;
        }
#endif
        case COPROC_CMD_VOICE_STATUS: {
            coproc_rsp_voice_status_t st;
            if (out_cap < sizeof(st)) return -1;
#ifdef CONFIG_UN_RELAY
            ucp_voice_poll_udp(now_ms);
#endif
            ucp_voice_fill_status(&st, (ucp_voice_ctx && ucp_voice_ctx->active) ? 0u : 4u);
            memcpy(out_buf, &st, sizeof(st));
            *out_opcode = COPROC_RSP_VOICE_STATUS; *out_len = (uint16_t)sizeof(st);
            return 0;
        }
#if !defined(__XTENSA__) || defined(CONFIG_UN_VOICE_PHONE)
        case COPROC_CMD_VOICE_DIAL: {
            coproc_rsp_voice_dial_t rsp;
            if (out_cap < sizeof(rsp)) return -1;
            memset(&rsp, 0, sizeof(rsp));
            rsp.err_code = 1u;
            rsp.call_state = 5u;
            memcpy(out_buf, &rsp, sizeof(rsp));
            *out_opcode = COPROC_RSP_VOICE_DIAL; *out_len = (uint16_t)sizeof(rsp);
            return 0;
        }
#endif
        case COPROC_CMD_VOICE_TICK: {
            coproc_cmd_voice_tick_t cmd;
            coproc_rsp_voice_tick_t rsp;
            uint8_t rx_n = 0u;
            uint16_t tx_len;
            uint8_t max_rx;
            if (len < sizeof(cmd) || out_cap < sizeof(rsp)) return -1;
            memcpy(&cmd, payload, sizeof(cmd));
#ifdef CONFIG_UN_RELAY
            ucp_voice_poll_udp(now_ms);
#endif
            tx_len = (uint16_t)(len - sizeof(cmd));
            if (tx_len > UN_VOICE_MAX_UART_DATA) tx_len = UN_VOICE_MAX_UART_DATA;
            memset(&rsp, 0, sizeof(rsp));
            max_rx = (out_cap - sizeof(rsp) > UN_VOICE_MAX_UART_DATA)
                         ? (uint8_t)UN_VOICE_MAX_UART_DATA
                         : (uint8_t)(out_cap - sizeof(rsp));
            if (ucp_voice_ctx && ucp_voice_ctx->active) {
                rx_n = un_voice_tick(ucp_voice_ctx, cmd.flags, cmd.rx_want,
                                     payload + sizeof(cmd), (uint8_t)tx_len,
                                     &rsp.status, &rsp.talkers,
                                     out_buf + sizeof(rsp), max_rx, now_ms);
            }
            memcpy(out_buf, &rsp, sizeof(rsp));
            *out_opcode = COPROC_RSP_VOICE_TICK;
            *out_len = (uint16_t)(sizeof(rsp) + rx_n);
            return 0;
        }
        default:
            return -1;
    }
}
#endif /* CONFIG_UN_VOICE */

#ifdef CONFIG_UN_MUX
static void un_mux_stop(void);
#endif

static uint32_t ucp_us(void *user) {
    (void)user;
    return (uint32_t)esp_timer_get_time();
}

static void ucp_sample_uart_hw(void) {
#ifdef CONFIG_IDF_TARGET_ESP8266
    uint32_t st = READ_PERI_REG(UART_STATUS(esp_at_uart_port));
    uint16_t cnt = (uint16_t)((st >> UART_RXFIFO_CNT_S) & UART_RXFIFO_CNT);
    if (cnt > ucp_uart_rx_hwm) ucp_uart_rx_hwm = cnt;
    uint32_t raw = READ_PERI_REG(UART_INT_RAW(esp_at_uart_port));
    if (raw & UART_RXFIFO_OVF_INT_RAW) {
        WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_RXFIFO_OVF_INT_CLR);
        if (ucp_uart_rx_ovf < 0xFFFFu) ucp_uart_rx_ovf++;
    }
#endif
}

static void ucp_perf(void *user, void *out_perf, uint8_t reset) {
    (void)user;
    coproc_rsp_perf_t *p = (coproc_rsp_perf_t *)out_perf;
    ucp_sample_uart_hw();
    p->heap_free_8bit  = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT);
    p->heap_free_32bit = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_32BIT);
#ifdef CONFIG_IDF_TARGET_ESP8266
    p->cpu_mhz         = (uint16_t)(esp_clk_cpu_freq() / 1000000);
#endif
    p->uart_rx_hwm     = ucp_uart_rx_hwm;
    p->uart_rx_ovf     = ucp_uart_rx_ovf;
    p->flash_hits      = ucp_flash_hits;
    p->flash_misses    = ucp_flash_misses;
    p->wifi_stopped    = ucp_stopped_wifi ? 1u : 0u;
    p->turbo_160       = ucp_turbo_active ? 1u : 0u;
    if (reset) {
        ucp_uart_rx_hwm = 0u;
        ucp_uart_rx_ovf = 0u;
        ucp_flash_hits = 0u;
        ucp_flash_misses = 0u;
    }
}

/* Tiny zero-heap non-blocking 48-byte UDP SNTP clock + NVS timezone & boot-UTC cache.
 * Polls Cloudflare/Google anycast NTP as soon as Wi-Fi gets an IP (before SSL),
 * sets system wall clock via settimeofday() for mbedTLS, and caches UTC in NVS at
 * most once every 6 hours so mbedTLS has a valid clock at t=0 ms after reset/reboot. */
#include <sys/time.h>
static int           ucp_ntp_fd = -1;
static uint32_t      ucp_ntp_utc;
static uint32_t      ucp_ntp_mono_s;
static uint32_t      ucp_ntp_last_try_ms;
static uint32_t      ucp_ntp_saved_utc;
static int16_t       ucp_ntp_tz_min;
static uint8_t       ucp_ntp_tz_loaded;
static uint8_t       ucp_ntp_alt;
static uint8_t       ucp_ntp_live;

static uint32_t ucp_tick_ms(void) {
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static void ucp_ntp_apply_sys_clock(uint32_t utc) {
    struct timeval tv;
    tv.tv_sec = (time_t)utc;
    tv.tv_usec = 0;
    (void)settimeofday(&tv, NULL);
}

static void ucp_ntp_load_tz(void) {
    if (ucp_ntp_tz_loaded) return;
    ucp_ntp_tz_loaded = 1u;
#ifdef CONFIG_UN_RELAY
    UnNvsHandle h;
    if (nvs_open("uzenet", NVS_READONLY, &h) == ESP_OK) {
        int16_t v = 0;
        if (nvs_get_i16(h, "tz_min", &v) == ESP_OK && v >= -720 && v <= 840) ucp_ntp_tz_min = v;
        uint32_t cached = 0u;
        if (nvs_get_u32(h, "ntp_utc", &cached) == ESP_OK && cached >= 1700000000u) {
            ucp_ntp_saved_utc = cached;
            if (!ucp_ntp_utc) {
                ucp_ntp_utc = cached;
                ucp_ntp_mono_s = ucp_tick_ms() / 1000u;
                ucp_ntp_apply_sys_clock(cached);
            }
        }
        nvs_close(h);
    }
#endif
}

static void ucp_ntp_tick(void) {
#ifdef CONFIG_UN_RELAY
    uint32_t now_ms = ucp_tick_ms();
    uint32_t now_s  = now_ms / 1000u;
    if (ucp_ntp_fd >= 0) {
        uint8_t pkt[48];
        int n = recv(ucp_ntp_fd, pkt, sizeof(pkt), 0);
        if (n >= 48) {
            uint32_t sec = ((uint32_t)pkt[40] << 24) | ((uint32_t)pkt[41] << 16) |
                           ((uint32_t)pkt[42] << 8)  |  (uint32_t)pkt[43];
            if (sec > 2208988800u) {
                uint32_t utc = sec - 2208988800u;
                ucp_ntp_utc = utc;
                ucp_ntp_mono_s = now_s;
                ucp_ntp_live = 1u;
                ucp_ntp_apply_sys_clock(utc);
                /* Persist coarse UTC to NVS at most once per 6 hours (zero wear) so
                 * mbedTLS has a valid clock at t=0 ms after soft reset or power cycle. */
                if (!ucp_ntp_saved_utc || utc > ucp_ntp_saved_utc + 21600u ||
                    utc + 21600u < ucp_ntp_saved_utc) {
                    UnNvsHandle h;
                    if (nvs_open("uzenet", NVS_READWRITE, &h) == ESP_OK) {
                        if (nvs_set_u32(h, "ntp_utc", utc) == ESP_OK && nvs_commit(h) == ESP_OK) {
                            ucp_ntp_saved_utc = utc;
                        }
                        nvs_close(h);
                    }
                }
            }
            close(ucp_ntp_fd); ucp_ntp_fd = -1;
            return;
        }
        if ((uint32_t)(now_ms - ucp_ntp_last_try_ms) >= 2500u) {
            close(ucp_ntp_fd); ucp_ntp_fd = -1;
        }
        return;
    }
    uint32_t interval_ms = ucp_ntp_live ? 21600000u : 15000u; /* 6h once live-synced, 15s until synced */
    if (ucp_ntp_last_try_ms && (uint32_t)(now_ms - ucp_ntp_last_try_ms) < interval_ms) return;
    tcpip_adapter_ip_info_t ip;
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) != ESP_OK || ip.ip.addr == 0u) return;
    ucp_ntp_last_try_ms = now_ms ? now_ms : 1u;
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return;
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) (void)fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(123);
    /* Cloudflare anycast NTP (162.159.200.1) / Google NTP (216.239.35.0): zero DNS delay */
    dst.sin_addr.s_addr = htonl((ucp_ntp_alt++ & 1u) ? 0xD8EF2300u : 0xA29FC801u);
    uint8_t req[48];
    memset(req, 0, sizeof(req));
    req[0] = 0x1Bu; /* LI=0, VN=3, Mode=3 (client) */
    if (sendto(fd, req, sizeof(req), 0, (struct sockaddr *)&dst, sizeof(dst)) == (int)sizeof(req)) {
        ucp_ntp_fd = fd;
    } else {
        close(fd);
    }
#endif
}

static int ucp_clock_io(void *user, const coproc_cmd_clock_t *cmd, coproc_rsp_clock_t *out) {
    (void)user;
    ucp_ntp_load_tz();
    if (cmd && (cmd->flags & COPROC_CLK_FLAG_SET_TZ)) {
        int16_t tz = cmd->tz_min;
        if (tz < -720) tz = -720;
        if (tz > 840)  tz = 840;
        ucp_ntp_tz_min = tz;
#ifdef CONFIG_UN_RELAY
        UnNvsHandle h;
        if (nvs_open("uzenet", NVS_READWRITE, &h) == ESP_OK) {
            (void)nvs_set_i16(h, "tz_min", tz);
            (void)nvs_commit(h);
            nvs_close(h);
        }
#endif
    }
    if (cmd && (cmd->flags & COPROC_CLK_FLAG_RESYNC)) ucp_ntp_last_try_ms = 0u;
    ucp_ntp_tick();
    uint32_t mono_s = ucp_tick_ms() / 1000u;
    memset(out, 0, sizeof(*out));
    out->tz_min = ucp_ntp_tz_min;
    out->uptime_min = (uint16_t)(mono_s / 60u);
    if (ucp_ntp_utc) {
        uint32_t utc = ucp_ntp_utc + (uint32_t)(mono_s - ucp_ntp_mono_s);
        int32_t loc = (int32_t)(utc % 86400u) + (int32_t)ucp_ntp_tz_min * 60;
        while (loc < 0) loc += 86400;
        loc %= 86400;
        out->unix_utc = utc;
        out->hour   = (uint8_t)(loc / 3600);
        out->minute = (uint8_t)((loc % 3600) / 60);
        out->second = (uint8_t)(loc % 60);
        out->flags  = COPROC_CLK_FLAG_SYNCED;
    }
    return 0;
}

#if defined(CONFIG_AT_OTA_SUPPORT) && defined(CONFIG_UN_COPROC) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
static esp_ota_handle_t ucp_ota_hdl;
static const esp_partition_t *ucp_ota_part;
static uint32_t ucp_ota_total;
static uint32_t ucp_ota_written;
static uint32_t ucp_ota_crc;
static bool ucp_ota_active;
static bool ucp_ota_reboot_pending;

static void ucp_ota_abort_state(void) {
    if (ucp_ota_active) {
        (void)esp_ota_end(ucp_ota_hdl);
        ucp_ota_active = false;
    }
    ucp_ota_hdl = 0;
    ucp_ota_part = NULL;
    ucp_ota_total = 0u;
    ucp_ota_written = 0u;
    ucp_ota_crc = 0xFFFFFFFFu;
}

static int ucp_fw_ota(void *user, const coproc_cmd_fw_ota_t *oc,
                      const uint8_t *data, uint16_t len,
                      coproc_rsp_fw_ota_t *rsp) {
    (void)user;
    memset(rsp, 0, sizeof(*rsp));
    rsp->written = ucp_ota_written;
    rsp->crc32 = ~ucp_ota_crc;
    switch (oc->op) {
    case COPROC_OTA_OP_BEGIN: {
        ucp_ota_abort_state();
        const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
        if (!part) { rsp->status = COPROC_OTA_ST_UNSUPPORTED; return -1; }
        if (oc->arg1 < 4096u || oc->arg1 > part->size) {
            rsp->status = COPROC_OTA_ST_BAD_SIZE;
            return -1;
        }
        esp_ota_handle_t hdl = 0;
        if (esp_ota_begin(part, oc->arg1, &hdl) != ESP_OK) {
            rsp->status = COPROC_OTA_ST_WRITE_ERR;
            return -1;
        }
        ucp_ota_hdl = hdl;
        ucp_ota_part = part;
        ucp_ota_total = oc->arg1;
        ucp_ota_written = 0u;
        ucp_ota_crc = 0xFFFFFFFFu;
        ucp_ota_active = true;
        rsp->status = COPROC_OTA_ST_OK;
        rsp->written = 0u;
        rsp->crc32 = 0u;
        return 0;
    }
    case COPROC_OTA_OP_WRITE: {
        if (!ucp_ota_active) { rsp->status = COPROC_OTA_ST_BAD_STATE; return -1; }
        if (oc->arg0 != ucp_ota_written) { rsp->status = COPROC_OTA_ST_BAD_OFFSET; return -1; }
        if (len == 0u || ucp_ota_written + (uint32_t)len > ucp_ota_total) {
            rsp->status = COPROC_OTA_ST_BAD_SIZE;
            return -1;
        }
        if (ucp_ota_written == 0u && data[0] != 0xE9u) {
            rsp->status = COPROC_OTA_ST_BAD_MAGIC;
            return -1;
        }
        if (esp_ota_write(ucp_ota_hdl, data, len) != ESP_OK) {
            rsp->status = COPROC_OTA_ST_WRITE_ERR;
            return -1;
        }
        ucp_ota_written += (uint32_t)len;
        ucp_ota_crc = un_ota_crc32_update(ucp_ota_crc, data, len);
        rsp->status = COPROC_OTA_ST_OK;
        rsp->written = ucp_ota_written;
        rsp->crc32 = ~ucp_ota_crc;
        return 0;
    }
    case COPROC_OTA_OP_FINISH: {
        if (!ucp_ota_active) { rsp->status = COPROC_OTA_ST_BAD_STATE; return -1; }
        if (ucp_ota_written != ucp_ota_total) {
            rsp->status = COPROC_OTA_ST_BAD_SIZE;
            return -1;
        }
        uint32_t got_crc = ~ucp_ota_crc;
        rsp->written = ucp_ota_written;
        rsp->crc32 = got_crc;
        if (oc->arg0 != 0u && oc->arg0 != got_crc) {
            ucp_ota_abort_state();
            rsp->status = COPROC_OTA_ST_CRC_MISMATCH;
            return -1;
        }
        esp_ota_handle_t hdl = ucp_ota_hdl;
        const esp_partition_t *part = ucp_ota_part;
        ucp_ota_active = false;
        ucp_ota_hdl = 0;
        ucp_ota_part = NULL;
        if (esp_ota_end(hdl) != ESP_OK || esp_ota_set_boot_partition(part) != ESP_OK) {
            rsp->status = COPROC_OTA_ST_WRITE_ERR;
            return -1;
        }
        rsp->status = COPROC_OTA_ST_OK;
        if ((oc->flags & COPROC_OTA_FLAG_NO_REBOOT) == 0u) {
            ucp_ota_reboot_pending = true;
        }
        return 0;
    }
    case COPROC_OTA_OP_ABORT:
        ucp_ota_abort_state();
        rsp->status = COPROC_OTA_ST_OK;
        rsp->written = 0u;
        rsp->crc32 = 0u;
        return 0;
    case COPROC_OTA_OP_FETCH_URL: {
        ucp_ota_abort_state();
        if (!data || len < 10u || len >= 240u) {
            rsp->status = COPROC_OTA_ST_BAD_SIZE;
            return -1;
        }
        char url[244];
        memcpy(url, data, len);
        url[len] = '\0';
        un_user_ota_net_guard(1);
        esp_err_t res = un_user_ota_exec(url);
        un_user_ota_net_guard(0);
        if (res != ESP_OK) {
            rsp->status = COPROC_OTA_ST_NET_ERR;
            return -1;
        }
        rsp->status = COPROC_OTA_ST_OK;
        if ((oc->flags & COPROC_OTA_FLAG_NO_REBOOT) == 0u) {
            ucp_ota_reboot_pending = true;
        }
        return 0;
    }
    default:
        rsp->status = COPROC_OTA_ST_UNSUPPORTED;
        return -1;
    }
}

static void ucp_ota_maybe_reboot(void) {
    if (!ucp_ota_reboot_pending) return;
    ucp_ota_reboot_pending = false;
    (void)at_port_wait_write_complete(250);
    vTaskDelay(pdMS_TO_TICKS(150) ? pdMS_TO_TICKS(150) : 15);
    esp_restart();
}
#else
static inline void ucp_ota_maybe_reboot(void) {}
#endif

static int ucp_fw_info(void *user, coproc_rsp_fw_info_t *out) {
    (void)user;
    memset(out, 0, sizeof(*out));
    out->build_id = UN_BUILD_ID;
#ifdef CONFIG_IDF_TARGET_ESP8266
    out->flash_bytes = (uint32_t)spi_flash_get_chip_size();
    out->ota_capable = (out->flash_bytes >= 2u * 1024u * 1024u) ? 1u : 0u;
#if defined(CONFIG_AT_OTA_SUPPORT) && defined(CONFIG_UN_COPROC) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    out->ota_active = ucp_ota_active ? 1u : 0u;
    {
        const esp_partition_t *run = esp_ota_get_running_partition();
        if (run && run->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1) out->ota_slot = 1u;
    }
#endif
#else
    out->flash_bytes = 4u * 1024u * 1024u;
    out->ota_capable = 1u;
#endif
    return 0;
}

static int ucp_diag_page(void *user, uint8_t page, uint8_t out[24], uint8_t *total_pages) {
    (void)user;
    if (total_pages) *total_pages = UN_DIAG_TOTAL_PAGES;
    return un_diag_page(page, out) ? 0 : -1;
}

/* Defined in un_sys_ctl.inc after all subsystem .inc files are included. */
static int ucp_sys_ctl(void *user, const coproc_cmd_sys_ctl_t *cmd,
                       const uint8_t *data, uint16_t data_len,
                       uint8_t *out_status, uint8_t *out_buf,
                       uint16_t out_cap, uint16_t *out_len);
static void ucp_run_post_exit_action(void);

static uint32_t ucp_trng(void *user) {
    (void)user;
#ifdef CONFIG_IDF_TARGET_ESP8266
    return *(volatile uint32_t *)0x3FF20E44u;
#else
    return esp_random();
#endif
}

static void ucp_send_raw(const uint8_t *bytes, uint16_t len) {
    if (un_session.active && !ucp_active && un_tx_used > 0 &&
        len <= (uint16_t)(sizeof(un_tx) - un_tx_used)) {
        memcpy(un_tx + un_tx_used, bytes, len);
        un_tx_used = (uint8_t)(un_tx_used + len);
        return;
    }
    bool pa7_gate = (un_ready && ucp_ctx && ucp_ctx->pa7_mode == COPROC_PA7_FLOW &&
                     (un_session.active || (ucp_ctx->pa7_flags & COPROC_PA7_FLAG_TX_GATE)));
    un_uart_tx_bytes(bytes, (size_t)len, pa7_gate);
}

static void ucp_send_frame(void *user, uint8_t opcode, uint8_t seq,
                           const void *data, uint16_t len) {
    (void)user;
    /* Coalesce header + small payload + optional CRC into a single UART write
     * to avoid 2-3 separate FreeRTOS ringbuffer lock acquisitions per packet. */
    uint8_t coal[COPROC_HDR_SIZE + 256u + 1u];
    if (ucp_rx && ucp_rx->hdr.magic == COPROC_SYNC_SHORT && len <= 255u) {
        coal[0] = COPROC_SYNC_SHORT;
        coal[1] = opcode;
        coal[2] = (uint8_t)len;
        if (len && data) memcpy(coal + COPROC_SHORT_HDR_SIZE, data, len);
        ucp_send_raw(coal, (uint16_t)(COPROC_SHORT_HDR_SIZE + len));
        return;
    }
    uint8_t flags = (uint8_t)(ucp_reply_flags & COPROC_FLAG_NO_CRC);
    coal[0] = COPROC_SYNC_MAGIC;
    coal[1] = opcode;
    coal[2] = seq;
    coal[3] = flags;
    coal[4] = (uint8_t)(len & 0xFFu);
    coal[5] = (uint8_t)(len >> 8);
    if (len <= 256u) {
        if (len && data) memcpy(coal + COPROC_HDR_SIZE, data, len);
        uint16_t tot = (uint16_t)(COPROC_HDR_SIZE + len);
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            coal[tot] = coproc_crc8(coal, tot);
            tot++;
        }
        ucp_send_raw(coal, tot);
        return;
    }
    if (flags & COPROC_FLAG_NO_CRC) {
        ucp_send_raw(coal, COPROC_HDR_SIZE);
        if (len && data) ucp_send_raw((const uint8_t *)data, len);
        return;
    }
    uint8_t crc = coproc_crc8(coal, COPROC_HDR_SIZE);
    if (len && data) {
        const uint8_t *p = (const uint8_t *)data;
        for (uint16_t i = 0; i < len; i++) crc = coproc_crc8_update(crc, p[i]);
    }
    ucp_send_raw(coal, COPROC_HDR_SIZE);
    if (len && data) ucp_send_raw((const uint8_t *)data, len);
    ucp_send_raw(&crc, 1);
}

static esp_err_t un_uart_switch_baud(uint32_t target);
static int ucp_set_baud(void *user, uint32_t baud) {
    (void)user;
    uint32_t target = baud;
    if (target == 0) {
        if (!ucp_saved_baud) return 0;
        target = ucp_saved_baud;
        ucp_saved_baud = 0;
    } else if (!ucp_saved_baud) {
        uint32_t cur = 0;
        if (uart_get_baudrate(esp_at_uart_port, &cur) == ESP_OK) ucp_saved_baud = cur;
    }
    if (un_uart_switch_baud(target) != ESP_OK) return -1;
    if (un_session.active) {
        un_session.tx_batch = UN_PA7_TX_BATCH_FOR_BAUD(target);
    }
    return 0;
}

/* The no-Wi-Fi mode: started by COPROC_OPEN_FLAG_OFFLINE_RESTART, without Wi-Fi,
 * TCP/IP and the AT core. */
#if defined(CONFIG_IDF_TARGET_ESP8266) && defined(CONFIG_UN_DEFERRED_LINK) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
#define UN_BARE 1
static bool un_bare;
static void un_restart_bare(void);
#else
#define un_bare false
#endif

/* malloc() may return the instruction RAM left over (it is searched first), where
 * the CPU traps on every 8- and 16-bit access, about 170 cycles each: that made the
 * sound mixer, the VM and the CPU cores 6 to 25 times slower. So what they work on
 * comes from byte-addressable RAM while there is enough, 8 KB being left to Wi-Fi. */
static void *ucp_alloc(void *user, size_t n) {
#ifdef CONFIG_IDF_TARGET_ESP8266
    if (heap_caps_get_free_size(MALLOC_CAP_8BIT) >= n + (ucp_stopped_wifi || un_bare ? 1024u : 8192u)) {
        void *p = heap_caps_malloc(n, MALLOC_CAP_8BIT);
        if (p) return p;
    }
#endif
    (void)user;
    return malloc(n);
}

static void *ucp_alloc32(void *user, size_t n) { (void)user; return malloc(n); }

#ifdef UN_COPROC_FLASH_CACHE_ESP8266
/* Reusable upper-flash asset cache on 4 MiB+ ESP8266 modules.
 * Strictly isolated to [0x200000, eff_chip_size - 0x10000):
 *  - Below 0x200000: bootloader, partition table, NVS, ota_0, ota_1, at_customize.
 *  - Top 64 KiB:     SDK RF-cal / phy_init / sys_param safety margin.
 *  - 4 MiB chip =>   1,984 KiB (496 x 4 KiB sectors; top 2 hold ping-pong UZFC dir). */
#define UCP_FLASH_BASE_ADDR   0x200000u
#define UCP_FLASH_TOP_MARGIN  0x10000u
#define UCP_FLASH_SECTOR_SZ   4096u

extern uint32_t spi_flash_get_id(void);

/* The SDK starts chip_size at CONFIG_SPI_FLASH_SIZE (2 MiB here, whatever is
 * fitted) and refuses erases and writes above it, so raise it to the size the
 * chip's JEDEC ID reports. Never lowered; an unknown ID keeps the build value. */

static uint32_t ucp_flash_region_bytes(void) {
    uint8_t cap = (uint8_t)(spi_flash_get_id() >> 16);
    uint32_t eff_sz = g_rom_flashchip.chip_size;
    if (cap >= 0x14u && cap <= 0x18u) {
        eff_sz = 1u << cap;
        if (eff_sz > g_rom_flashchip.chip_size) g_rom_flashchip.chip_size = eff_sz;
    }
    if (eff_sz < UCP_FLASH_BASE_ADDR + UCP_FLASH_TOP_MARGIN + UCP_FLASH_SECTOR_SZ * 3u)
        return 0u;
    return (eff_sz - UCP_FLASH_BASE_ADDR - UCP_FLASH_TOP_MARGIN) & ~(UCP_FLASH_SECTOR_SZ - 1u);
}

static int ucp_flash_info(void *user, coproc_rsp_flash_info_t *out) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    out->total_bytes = sz;
    out->page_size = UCP_FLASH_SECTOR_SZ;
    out->writable = (sz >= UCP_FLASH_SECTOR_SZ * 3u) ? 1u : 0u;
    out->reserved[0] = out->reserved[1] = out->reserved[2] = 0u;
    return 0;
}

static void ucp_fcache_invalidate(void) {
    if (!ucp_fcache) return;
    for (uint8_t i = 0; i < UCP_FCACHE_LINES; i++) ucp_fcache->tag[i] = 0xFFFFFFFFu;
}

static int ucp_flash_read(void *user, uint32_t off, uint8_t *dst, uint16_t len) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    if (sz == 0u || off > sz || len > sz - off) return -1;
    if (len == 0u) return 0;
    uint32_t abs_off = UCP_FLASH_BASE_ADDR + off;

    /* Lazily allocate 1 KiB (4 x 256 B) RAM block cache so repeated/sequential
     * tile/ROM reads hit pure DRAM with 0 us interrupt lockout, and misses do
     * one bounded 256 B aligned spi_flash_read() (~35 us @ 40 MHz QIO). */
    if (!ucp_fcache) {
        ucp_fcache = (ucp_fcache_t *)malloc(sizeof(*ucp_fcache));
        if (ucp_fcache) {
            ucp_fcache->next_rr = 0u;
            ucp_fcache_invalidate();
        }
    }
    if (ucp_fcache) {
        while (len > 0u) {
            uint32_t blk = abs_off >> 8;
            uint32_t boff = abs_off & (UCP_FCACHE_BSIZE - 1u);
            uint32_t take = UCP_FCACHE_BSIZE - boff;
            if (take > len) take = len;
            int hit = -1;
            for (uint8_t i = 0; i < UCP_FCACHE_LINES; i++) {
                if (ucp_fcache->tag[i] == blk) { hit = (int)i; break; }
            }
            if (hit < 0) {
                uint8_t slot = ucp_fcache->next_rr;
                ucp_fcache->next_rr = (uint8_t)((slot + 1u) & (UCP_FCACHE_LINES - 1u));
                if (spi_flash_read(blk << 8, ucp_fcache->data[slot], UCP_FCACHE_BSIZE) != ESP_OK) {
                    ucp_fcache->tag[slot] = 0xFFFFFFFFu;
                    return -1;
                }
                ucp_fcache->tag[slot] = blk;
                hit = (int)slot;
                ucp_flash_misses++;
            } else {
                ucp_flash_hits++;
            }
            memcpy(dst, ucp_fcache->data[hit] + boff, take);
            dst += take;
            abs_off += take;
            len = (uint16_t)(len - take);
        }
        return 0;
    }

    /* Fallback without cache: 256 B aligned chunks (4x fewer lockouts than 64 B) */
    uint32_t buf[64];
    uint8_t *b8 = (uint8_t *)buf;
    while (len > 0u) {
        uint32_t aoff = abs_off & ~3u;
        uint32_t lead = abs_off & 3u;
        uint32_t take = sizeof(buf) - lead;
        if (take > len) take = len;
        uint32_t rlen = (lead + take + 3u) & ~3u;
        if (spi_flash_read(aoff, buf, rlen) != ESP_OK) return -1;
        memcpy(dst, b8 + lead, take);
        dst += take;
        abs_off += take;
        len = (uint16_t)(len - take);
        ucp_flash_misses++;
    }
    return 0;
}

static int ucp_flash_sector_is_erased(uint32_t sec_addr) {
    uint32_t buf[16];
    for (uint32_t off = 0; off < UCP_FLASH_SECTOR_SZ; off += sizeof(buf)) {
        if (spi_flash_read(sec_addr + off, buf, sizeof(buf)) != ESP_OK) return 0;
        for (uint8_t i = 0; i < 16u; i++) {
            if (buf[i] != 0xFFFFFFFFu) return 0;
        }
    }
    return 1;
}

static int ucp_flash_write(void *user, uint32_t off, const uint8_t *src, uint16_t len) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    if (sz == 0u || off > sz || len > sz - off) return -1;
    if (len == 0u) return 0;
    uint32_t abs_off = UCP_FLASH_BASE_ADDR + off;
    uint32_t abs_end = abs_off + len;
    /* Erase any 4 KiB sector whose boundary starts inside [abs_off, abs_end) */
    uint32_t first_sec = (abs_off + UCP_FLASH_SECTOR_SZ - 1u) & ~(UCP_FLASH_SECTOR_SZ - 1u);
    for (uint32_t sa = first_sec; sa < abs_end; sa += UCP_FLASH_SECTOR_SZ) {
        if (!ucp_flash_sector_is_erased(sa)) {
            if (spi_flash_erase_sector(sa / UCP_FLASH_SECTOR_SZ) != ESP_OK) return -1;
        }
    }
    /* Program in 4-byte aligned 64 B chunks (pad unaligned lead/tail with 0xFF) */
    uint32_t buf[16];
    uint8_t *b8 = (uint8_t *)buf;
    while (len > 0u) {
        uint32_t aoff = abs_off & ~3u;
        uint32_t lead = abs_off & 3u;
        uint32_t take = 64u - lead;
        if (take > len) take = len;
        uint32_t wlen = (lead + take + 3u) & ~3u;
        memset(b8, 0xFF, wlen);
        memcpy(b8 + lead, src, take);
        if (spi_flash_write(aoff, buf, wlen) != ESP_OK) return -1;
        src += take;
        abs_off += take;
        len = (uint16_t)(len - take);
    }
    ucp_fcache_invalidate();
    return 0;
}

/* Stream an HTTP/HTTPS URL directly into upper flash [flash_off, flash_off+max_bytes)
 * without crossing the ATmega644 UART. Uses shared lightweight lwIP/esp_tls helper
 * instead of esp_http_client (saves ~31 KiB flash on 2 MiB!). */
static int ucp_net_fetch(void *user, const void *cmd_fetch, const char *url,
                         uint32_t flash_off, uint32_t max_bytes, void *out_fetch) {
    (void)user;
    const coproc_cmd_net_fetch_t *cmd = (const coproc_cmd_net_fetch_t *)cmd_fetch;
    coproc_rsp_net_fetch_t *rsp = (coproc_rsp_net_fetch_t *)out_fetch;
    if (cmd->op == COPROC_NFETCH_OP_STATUS || cmd->op == COPROC_NFETCH_OP_ABORT) {
        rsp->state = COPROC_NFETCH_ST_IDLE;
        return 0;
    }
    if (ucp_stopped_wifi || !url || !url[0] || max_bytes == 0u) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 2u;
        return -1;
    }
    bool is_https = false;
    char host[64], port[8];
    const char *path = NULL;
    if (!un_http_parse_url(url, &is_https, host, port, &path)) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 1u;
        return -1;
    }
    int fd = -1;
    esp_tls_t *tls = NULL;
    if (is_https) {
        esp_tls_cfg_t tcfg;
        memset(&tcfg, 0, sizeof(tcfg));
        tcfg.timeout_ms = 6000;
        tls = esp_tls_conn_new(host, (int)strlen(host), atoi(port), &tcfg);
        if (!tls) {
            rsp->state = COPROC_NFETCH_ST_ERR;
            rsp->err_code = 2u;
            return -1;
        }
    } else {
        fd = un_http_tcp_connect(host, port, 6);
        if (fd < 0) {
            rsp->state = COPROC_NFETCH_ST_ERR;
            rsp->err_code = 2u;
            return -1;
        }
    }
    char req[256];
    int rlen = snprintf(req, sizeof(req),
                        "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
                        path, host);
    int st = 0;
    uint32_t clen = 0u;
    bool have_clen = false;
    mbedtls_ssl_context *ssl = tls ? &tls->ssl : NULL;
    if (rlen <= 0 || (size_t)rlen >= sizeof(req) ||
        !un_http_io_write_all(fd, ssl, req, (size_t)rlen) ||
        !un_http_read_resp_hdrs(fd, ssl, &st, &clen, &have_clen)) {
        if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 2u;
        return -1;
    }
    rsp->http_status = (uint16_t)(st > 0 ? st : 0);
    if (st != 200) {
        if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 3u;
        return -1;
    }
    if (have_clen && clen > max_bytes) {
        if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 4u;
        rsp->bytes_total = clen;
        return -1;
    }
    rsp->bytes_total = have_clen ? clen : cmd->expected_len;
    uint8_t buf[512];
    uint32_t done = 0u;
    int err = 0;
    while (!have_clen || done < clen) {
        size_t want = sizeof(buf);
        if (have_clen && clen - done < want) want = (size_t)(clen - done);
        int r = un_http_io_read(fd, ssl, buf, want);
        if (r < 0) { err = 2; break; }
        if (r == 0) break;
        if (done + (uint32_t)r > max_bytes) { err = 4; break; }
        if (ucp_flash_write(NULL, flash_off + done, buf, (uint16_t)r) != 0) {
            err = 6; break;
        }
        done += (uint32_t)r;
    }
    if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);
    rsp->bytes_done = done;
    if (err != 0 || done == 0u) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = (uint8_t)(err ? err : 2);
        return -1;
    }
    if (rsp->bytes_total == 0u) rsp->bytes_total = done;
    rsp->state = COPROC_NFETCH_ST_DONE;
    return 0;
}
#endif /* UN_COPROC_FLASH_CACHE_ESP8266 */

#ifdef CONFIG_UN_MUX
static int un_mux_bridge_io(const coproc_cmd_umx_io_t *cmd,
                            const uint8_t *data, uint16_t data_len,
                            coproc_rsp_umx_io_t *out, uint8_t *out_data,
                            uint16_t out_cap, uint16_t *out_len);

static int ucp_umx_io(void *user, const coproc_cmd_umx_io_t *cmd,
                      const uint8_t *data, uint16_t data_len,
                      coproc_rsp_umx_io_t *out, uint8_t *out_data,
                      uint16_t out_cap, uint16_t *out_len) {
    (void)user;
    return un_mux_bridge_io(cmd, data, data_len, out, out_data, out_cap, out_len);
}
#endif

/* Universal single-socket raw LAN TCP/UDP syscall backend for VM apps
 * (COPROC_VM_SYS_NET = 0x0A): 4 B static DRAM, zero per-driver firmware flash. */
static int ucp_vm_sock = -1;

static void ucp_vm_net_close(void) {
    if (ucp_vm_sock >= 0) {
        lwip_close(ucp_vm_sock);
        ucp_vm_sock = -1;
    }
}

static int32_t ucp_vm_net(void *user, uint8_t op, uint32_t a, uint32_t b, uint32_t c,
                          uint8_t *buf, uint32_t buf_len) {
    (void)user;
#ifdef CONFIG_UN_RELAY
    if (op == COPROC_VM_NET_CLOSE) { ucp_vm_net_close(); return 0; }
    if (ucp_stopped_wifi) return -1;
    if (op == COPROC_VM_NET_MY_IP) {
        tcpip_adapter_ip_info_t ipi;
        if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ipi) != ESP_OK) return 0;
        return (int32_t)ipi.ip.addr;
    }
    if (op == COPROC_VM_NET_OPEN_TCP || op == COPROC_VM_NET_OPEN_UDP) {
        ucp_vm_net_close();
        if (!a || !b || b > 65535u) return -22;
        int fd = lwip_socket(AF_INET, op == COPROC_VM_NET_OPEN_UDP ? SOCK_DGRAM : SOCK_STREAM, 0);
        if (fd < 0) return -1;
        uint32_t ms = (c >= 200u && c <= 5000u) ? c : 2000u;
        struct timeval tv;
        tv.tv_sec = (time_t)(ms / 1000u);
        tv.tv_usec = (suseconds_t)((ms % 1000u) * 1000u);
        struct sockaddr_in dst;
        memset(&dst, 0, sizeof(dst));
        dst.sin_family = AF_INET;
        dst.sin_port = htons((uint16_t)b);
        dst.sin_addr.s_addr = a;
        int ok = 0;
        if (op == COPROC_VM_NET_OPEN_TCP) {
            int fl = lwip_fcntl(fd, F_GETFL, 0);
            if (fl >= 0) (void)lwip_fcntl(fd, F_SETFL, fl | O_NONBLOCK);
            int cr = lwip_connect(fd, (struct sockaddr *)&dst, sizeof(dst));
            if (cr == 0) {
                ok = 1;
            } else if (errno == EINPROGRESS) {
                fd_set wf;
                FD_ZERO(&wf);
                FD_SET(fd, &wf);
                int so_err = 0;
                socklen_t sl = sizeof(so_err);
                if (lwip_select(fd + 1, NULL, &wf, NULL, &tv) > 0 &&
                    lwip_getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &sl) == 0 &&
                    so_err == 0) {
                    ok = 1;
                }
            }
            if (ok && fl >= 0) (void)lwip_fcntl(fd, F_SETFL, fl);
        } else {
            ok = (lwip_connect(fd, (struct sockaddr *)&dst, sizeof(dst)) == 0);
        }
        if (!ok) { lwip_close(fd); return -110; }
        (void)lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        (void)lwip_setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        ucp_vm_sock = fd;
        return 0;
    }
    if (ucp_vm_sock < 0) return -9;
    if (op == COPROC_VM_NET_SEND) {
        int r = lwip_send(ucp_vm_sock, buf, buf_len, 0);
        return (r >= 0) ? (int32_t)r : -5;
    }
    if (op == COPROC_VM_NET_RECV) {
        int r = lwip_recv(ucp_vm_sock, buf, buf_len, (c & 1u) ? MSG_DONTWAIT : 0);
        return (r >= 0) ? (int32_t)r : ((errno == EAGAIN || errno == EWOULDBLOCK) ? -11 : -5);
    }
#else
    (void)op; (void)a; (void)b; (void)c; (void)buf; (void)buf_len;
#endif
    return -38;
}

static bool ucp_ensure_ctx(uint32_t arena_bytes, uint8_t mode, uint8_t mem_mode) {
    if (ucp_ctx && ucp_rx) return true;
#ifdef CONFIG_UN_BOOT6_HOST
    /* Reclaim BL6 LAN delta cache (510 B) while coprocessor is active so full 288x216 FB fits */
    un_boot6_free_delta_cache();
#endif
#ifdef CONFIG_IDF_TARGET_ESP8266
    /* mem_mode == 2: offline max-DRAM mode — stop Wi-Fi radio to halt libpp/libphy
     * interrupt lockouts and free STA/AP/supplicant dynamic buffers for larger arena. */
    if (mem_mode == 2u && !ucp_stopped_wifi && !un_bare && !un_session.active) {
        if (esp_wifi_stop() == ESP_OK) ucp_stopped_wifi = true;
    }
#endif
    coproc_ctx_t *ctx = (coproc_ctx_t *)ucp_alloc(NULL, sizeof(*ctx)); /* coproc_ctx_init clears it */
    coproc_rx_t  *rx  = (coproc_rx_t *)calloc(1, sizeof(*rx));
    uint8_t *arena = NULL;
    uint8_t owns_arena = 1;
#if defined(CONFIG_UN_RELAY) && !defined(UN_LAZY_CLIENT_ENABLED)
    if (mem_mode == 1u && !un_session.active) {
        memset(&un_client, 0, sizeof(un_client));
        arena = (uint8_t *)&un_client;
        arena_bytes = (uint32_t)sizeof(un_client);
        owns_arena = 0;
        ucp_borrowed_client = true;
    } else
#endif
    {
        uint32_t max_arena = (ucp_stopped_wifi || un_bare) ? 49152u : 32768u;
        if (arena_bytes < 1024u) arena_bytes = 1024u;
        if (arena_bytes > max_arena) arena_bytes = max_arena;
        arena = (uint8_t *)ucp_alloc(NULL, arena_bytes);
        if (!arena && (ucp_stopped_wifi || un_bare)) {
            static const uint32_t ladder[] = { 32768u, 24576u, 16384u, 8192u };
            for (size_t i = 0; i < sizeof(ladder) / sizeof(ladder[0]); i++) {
                if (ladder[i] < arena_bytes) {
                    arena = (uint8_t *)ucp_alloc(NULL, ladder[i]);
                    if (arena) { arena_bytes = ladder[i]; break; }
                }
            }
        }
    }
    if (!ctx || !rx || !arena) {
        if (ucp_borrowed_client) {
#if defined(CONFIG_UN_RELAY) && !defined(UN_LAZY_CLIENT_ENABLED)
            uc_reset(&un_client);
#endif
            ucp_borrowed_client = false;
        } else {
            free(arena);
        }
        free(ctx); free(rx);
#ifdef CONFIG_IDF_TARGET_ESP8266
        if (ucp_stopped_wifi) {
            (void)esp_wifi_start();
            (void)esp_wifi_connect();
            ucp_stopped_wifi = false;
        }
#endif
        return false;
    }
#ifdef CONFIG_IDF_TARGET_ESP8266
    /* Refcounted 80 -> 160 MHz CPU turbo (UART0 uses fixed 80 MHz APB clock). */
    if (!ucp_turbo_active) {
        un_turbo_acquire();
        ucp_turbo_active = true;
    }
#ifdef CONFIG_UN_RELAY
    if (!ucp_ps_active && !un_bare && un_power_begin()) {
        ucp_ps_active = true;
    }
#endif
#endif
    coproc_platform_t plat;
    memset(&plat, 0, sizeof(plat));
    plat.trng_fn = ucp_trng;
    plat.alloc_fn = ucp_alloc;
    plat.alloc32_fn = ucp_alloc32;
    plat.set_baud_fn = ucp_set_baud;
    plat.us_fn = ucp_us;
    plat.perf_fn = ucp_perf;
#ifdef UN_COPROC_FLASH_CACHE_ESP8266
    if (ucp_flash_region_bytes() >= UCP_FLASH_SECTOR_SZ * 3u) {
        plat.flash_info_fn = ucp_flash_info;
        plat.flash_read_fn = ucp_flash_read;
        plat.flash_write_fn = ucp_flash_write;
        if (!un_bare) plat.net_fetch_fn = ucp_net_fetch;
    }
#endif
#ifdef CONFIG_UN_MUX
    if (!un_bare) plat.umx_io_fn = ucp_umx_io;
#endif
#ifdef CONFIG_UN_VOICE
    if (!un_bare) plat.voice_io_fn = ucp_voice_io;
#endif
    plat.clock_io_fn = ucp_clock_io;
    plat.fw_info_fn = ucp_fw_info;
#if defined(CONFIG_AT_OTA_SUPPORT) && defined(CONFIG_UN_COPROC) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    plat.fw_ota_fn = ucp_fw_ota;
#endif
    plat.diag_page_fn = ucp_diag_page;
    plat.sys_ctl_fn = ucp_sys_ctl;
    if (!un_bare) plat.vm_net_fn = ucp_vm_net;
#ifdef CONFIG_IDF_TARGET_ESP8266
    plat.cpu_mhz = (uint16_t)(esp_clk_cpu_freq() / 1000000);
#elif defined(CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ)
    plat.cpu_mhz = (uint16_t)CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ;
#elif defined(CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ)
    plat.cpu_mhz = (uint16_t)CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
#endif
    coproc_ctx_init(ctx, &plat, arena, arena_bytes);
    ctx->owns_arena = owns_arena;
    ctx->xport_mode = mode;
    coproc_rx_reset(rx);
    ucp_ctx = ctx;
    ucp_rx = rx;
    return true;
}

static void ucp_send_raw_cb(void *user, const uint8_t *bytes, uint16_t len) {
    (void)user;
    ucp_send_raw(bytes, len);
}

static void ucp_pa7_release(void) {
    if (ucp_pa7_driving_low) {
        gpio_set_direction(UN_ENTRY_GPIO, GPIO_MODE_INPUT);
        ucp_pa7_driving_low = false;
    }
}

static void ucp_pa7_poll_locked(void) {
    if (!ucp_ctx || ucp_ctx->pa7_mode == COPROC_PA7_FLOW) {
        ucp_pa7_release();
        return;
    }
    if (ucp_ctx->pa7_mode == COPROC_PA7_IRQ_OUT) {
        if (ucp_ctx->pa7_irq_low && !ucp_pa7_driving_low) {
            gpio_set_level(UN_ENTRY_GPIO, 0);
            gpio_set_direction(UN_ENTRY_GPIO, GPIO_MODE_OUTPUT_OD);
            ucp_pa7_driving_low = true;
        } else if (!ucp_ctx->pa7_irq_low) {
            ucp_pa7_release();
        }
        return;
    }
    ucp_pa7_release();
    int cur = gpio_get_level(UN_ENTRY_GPIO);
    if (cur != ucp_pa7_prev) {
        int rising = (cur != 0);
        ucp_pa7_prev = cur;
        (void)coproc_pa7_edge_exec(ucp_ctx, rising, ucp_send_raw_cb, ucp_send_frame);
    }
}

static void ucp_exit_locked(void) {
#ifdef CONFIG_UN_VOICE
    ucp_voice_reset();
#endif
    ucp_pa7_release();
    ucp_vm_net_close();
#ifdef CONFIG_UN_MUX
    un_mux_stop();
#endif
    if (ucp_ctx) {
        coproc_ctx_free(ucp_ctx);
        free(ucp_ctx);
        ucp_ctx = NULL;
    }
    if (ucp_borrowed_client) {
#if defined(CONFIG_UN_RELAY) && !defined(UN_LAZY_CLIENT_ENABLED)
        uc_reset(&un_client);
#endif
        ucp_borrowed_client = false;
    }
    if (ucp_rx) {
        free(ucp_rx);
        ucp_rx = NULL;
    }
    if (ucp_fcache) {
        free(ucp_fcache);
        ucp_fcache = NULL;
    }
    ucp_active = false;
    un_fast_sync_owned();
    ucp_pa7_prev = 1;
    if (ucp_saved_baud) {
        (void)un_uart_switch_baud(ucp_saved_baud);
        ucp_saved_baud = 0;
    }
#ifdef CONFIG_IDF_TARGET_ESP8266
#ifdef CONFIG_UN_RELAY
    if (ucp_ps_active) {
        (void)un_power_end();
        ucp_ps_active = false;
    }
#endif
    if (ucp_turbo_active) {
        un_turbo_release();
        ucp_turbo_active = false;
    }
    if (ucp_stopped_wifi) {
        (void)esp_wifi_start();
        (void)esp_wifi_connect();
        ucp_stopped_wifi = false;
    }
#endif
}

/* Idle-boundary 0x7E/0xA5 mux hook called from un_receive_byte in PA7 mode. */
static bool ucp_mux_byte(uint8_t byte) {
    if (ucp_rx && ucp_rx->pos > 0) {
        if (coproc_rx_feed(ucp_rx, byte)) {
            ucp_reply_flags = ucp_rx->hdr.flags;
            coproc_handle_packet(ucp_ctx, &ucp_rx->hdr,
                                 ucp_rx->buf + COPROC_HDR_SIZE, ucp_send_frame);
            ucp_ota_maybe_reboot();
            if (ucp_ctx && ucp_ctx->exit_requested) ucp_exit_locked();
        }
        return true;
    }
    if ((byte == COPROC_SYNC_MAGIC || byte == COPROC_SYNC_SHORT) &&
        un_session.rx.count == 0 && !(un_session.rx.flags & 2u)) {
        if (un_session_no_link) {
            if (!ucp_ensure_ctx(1024u, COPROC_XPORT_UART, 0u)) return false;
        } else if (!ucp_ensure_ctx(UN_COPROC_ONLINE_ARENA_BYTES, COPROC_XPORT_UART, 0u) &&
            !(UN_COPROC_ONLINE_ARENA_BYTES > 8192u &&
              ucp_ensure_ctx(8192u, COPROC_XPORT_UART, 0u)) &&
            !ucp_ensure_ctx(1024u, COPROC_XPORT_UART, 0u)) return false;
        (void)coproc_rx_feed(ucp_rx, byte);
        return true;
    }
    return false;
}

static bool ucp_tick(void) {
    if (!ucp_active || !un_rx_lock || !un_tx_lock) return false;
    xSemaphoreTake(un_rx_lock, portMAX_DELAY);
    xSemaphoreTake(un_tx_lock, portMAX_DELAY);
    if (!ucp_active || !ucp_ctx || !ucp_rx) {
        xSemaphoreGive(un_tx_lock);
        xSemaphoreGive(un_rx_lock);
        return false;
    }
    uint8_t chunk[256];
    uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (ucp_rx->pos > 0 && (uint32_t)(now_ms - ucp_last_rx_ms) > 60u) {
        coproc_rx_reset(ucp_rx);
    }
    if (ucp_ctx && ucp_rx && ucp_ctx->pa7_mode != COPROC_PA7_FLOW) ucp_pa7_poll_locked();
    ucp_sample_uart_hw();
    for (unsigned burst = 0; ucp_active && burst < 4u; burst++) {
        int32_t avail = at_port_get_data_length();
        if (avail <= 0) break;
        int32_t take = avail > (int32_t)sizeof(chunk) ? (int32_t)sizeof(chunk) : avail;
        int32_t got = at_port_read_data(chunk, take);
        if (got <= 0) break;
        ucp_last_rx_ms = now_ms;
        for (int32_t i = 0; i < got && ucp_active; i++) {
            if (coproc_rx_feed(ucp_rx, chunk[i])) {
                ucp_reply_flags = ucp_rx->hdr.flags;
                coproc_handle_packet(ucp_ctx, &ucp_rx->hdr,
                                     ucp_rx->buf + COPROC_HDR_SIZE, ucp_send_frame);
                ucp_ota_maybe_reboot();
                if (ucp_ctx->exit_requested) {
                    ucp_exit_locked();
                    break;
                }
            }
        }
    }
    bool still_active = ucp_active;
    xSemaphoreGive(un_tx_lock);
    xSemaphoreGive(un_rx_lock);
    if (!still_active) {
        ucp_run_post_exit_action();
        int32_t pending = at_port_get_data_length();
        if (pending > 0 && !un_bare) esp_at_port_recv_data_notify(pending, portMAX_DELAY);
    }
    return still_active;
}

/* Binary Coprocessor entry sniffer (replaces legacy AT+COPROC).
 * Detects a CRC-8-verified COPROC_CMD_PING (0xA5 0x01) frame (len 0 or 8) in
 * idle UART mode, allocates the arena, replies COPROC_RSP_PONG at the current
 * baud, and then switches baud if requested. Non-matching bytes pass cleanly to AT. */
static uint8_t  ucp_probe_buf[16];
static uint8_t  ucp_probe_pos;
static uint32_t ucp_probe_last_ms;
static uint8_t  ucp_pass_buf[64];
static uint8_t  ucp_pass_pos;
static uint8_t  ucp_pass_len;

static bool ucp_probe_eligible(void) {
    return un_ready && !un_session.active && !ucp_active && !un_transparent
#ifdef CONFIG_UN_RELAY
           && !un_capture
#endif
#ifdef CONFIG_UN_BOOT_STREAM
           && !un_boot_owned()
#endif
#ifdef CONFIG_UN_BOOT6_HOST
           && !un_boot6_owned()
#endif
           ;
}

static void ucp_pass_push(uint8_t b) {
    if (ucp_pass_pos >= ucp_pass_len) ucp_pass_pos = ucp_pass_len = 0u;
    if (ucp_pass_len < sizeof(ucp_pass_buf)) ucp_pass_buf[ucp_pass_len++] = b;
}

static void ucp_probe_flush_pass(void) {
    for (uint8_t i = 0u; i < ucp_probe_pos; ++i) ucp_pass_push(ucp_probe_buf[i]);
    ucp_probe_pos = 0u;
}

static int32_t ucp_at_available(void) {
    if (ucp_active) return 0;
    return (int32_t)(ucp_pass_len - ucp_pass_pos);
}

static int32_t ucp_at_read(uint8_t *buf, int32_t n) {
    if (ucp_active || n <= 0) return 0;
    int32_t avail = (int32_t)(ucp_pass_len - ucp_pass_pos);
    if (avail <= 0) return 0;
    int32_t take = n < avail ? n : avail;
    if (buf) memcpy(buf, ucp_pass_buf + ucp_pass_pos, (size_t)take);
    ucp_pass_pos = (uint8_t)(ucp_pass_pos + (uint8_t)take);
    if (ucp_pass_pos >= ucp_pass_len) ucp_pass_pos = ucp_pass_len = 0u;
    return take;
}

static void ucp_send_open_oom(uint8_t seq, bool short_ack) {
    if (short_ack) {
        uint8_t sh[4] = { COPROC_SYNC_SHORT, COPROC_RSP_ERROR, 1u, COPROC_ERR_ARENA_OOM };
        ucp_send_raw(sh, sizeof(sh));
        return;
    }
    coproc_rsp_error_t err = { COPROC_ERR_ARENA_OOM, COPROC_CMD_PING, 0u };
    ucp_reply_flags = 0u;
    ucp_send_frame(NULL, COPROC_RSP_ERROR, seq, &err, (uint16_t)sizeof(err));
}

static void ucp_try_binary_open_locked(const uint8_t *frame) {
    coproc_hdr_t hdr;
    memcpy(&hdr, frame, COPROC_HDR_SIZE);
    uint32_t baud = 0u;
    uint8_t  oflags = 0u;
    uint16_t raw_arena = 0u;
    if (hdr.length == sizeof(coproc_cmd_ping_open_t)) {
        coproc_cmd_ping_open_t op;
        memcpy(&op, frame + COPROC_HDR_SIZE, sizeof(op));
        baud = op.baud;
        raw_arena = op.arena_bytes;
        oflags = op.flags;
    }
    bool offline_max = (oflags & COPROC_OPEN_FLAG_OFFLINE_MAX_DRAM) != 0u;
    bool borrow_net  = (oflags & COPROC_OPEN_FLAG_BORROW_NET) != 0u;
    bool auto_borrow = (oflags & COPROC_OPEN_FLAG_AUTO_BORROW) != 0u;
    bool short_ack   = (oflags & COPROC_OPEN_FLAG_SHORT_ACK) != 0u;
    uint8_t mem_req  = offline_max ? 2u : (borrow_net ? 1u : 0u);
#ifdef UN_BARE
    bool bare = offline_max && (oflags & COPROC_OPEN_FLAG_OFFLINE_RESTART) != 0u;
    if (bare && !un_bare) un_restart_bare();
    if (!bare && un_bare) esp_restart();
#endif
    bool ok = false;

    if (oflags & COPROC_OPEN_FLAG_ARENA_RANGE) {
        uint32_t min_b = (uint32_t)(raw_arena & 0xFFu) * 1024u;
        uint32_t max_b = (uint32_t)((raw_arena >> 8) & 0xFFu) * 1024u;
        if (min_b < 1024u) min_b = 1024u;
        if (max_b < min_b) max_b = min_b;
        if (mem_req) {
            uint32_t cap = (mem_req == 2u) ? 49152u : 32768u;
            uint32_t try_b = (mem_req == 2u) ? (max_b > cap ? cap : max_b) : min_b;
            for (;;) {
                if (ucp_ensure_ctx(try_b, COPROC_XPORT_UART, mem_req)) { ok = true; break; }
                if (try_b <= min_b) break;
                try_b = (try_b > min_b + 2048u) ? (try_b - 2048u) : min_b;
            }
        } else {
            uint32_t try_b = max_b > 30720u ? 30720u : max_b;
            for (;;) {
                if (ucp_ensure_ctx(try_b, COPROC_XPORT_UART, 0u)) { ok = true; break; }
                if (try_b <= min_b) break;
                try_b = (try_b > min_b + 2048u) ? (try_b - 2048u) : min_b;
            }
            if (!ok && auto_borrow) {
                ok = ucp_ensure_ctx(min_b, COPROC_XPORT_UART, 1u);
            }
        }
    } else {
        uint32_t arena_req = UN_COPROC_ARENA_BYTES;
        if (raw_arena == 0xFFFFu) arena_req = 65536u;
        else if (raw_arena > 0u) arena_req = raw_arena;
        if (arena_req < 1024u) arena_req = 1024u;
        if (mem_req) {
            uint32_t cap = (mem_req == 2u) ? 49152u : 65536u;
            if (arena_req > cap) arena_req = cap;
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, mem_req);
        } else if (arena_req <= 32768u) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, 0u);
            if (!ok && auto_borrow) ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, 1u);
        } else if (auto_borrow) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, 1u);
        }
    }

    if (!ok) {
        ucp_send_open_oom(hdr.seq, short_ack);
        return;
    }
    ucp_active = true;
    un_fast_sync_owned();
    ucp_reply_flags = hdr.flags;
    ucp_last_rx_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (short_ack) {
        uint8_t sh[3] = { COPROC_SYNC_SHORT, COPROC_RSP_PONG, 0u };
        ucp_send_raw(sh, sizeof(sh));
    } else {
        coproc_handle_packet(ucp_ctx, &hdr, frame + COPROC_HDR_SIZE, ucp_send_frame);
    }
    if (baud > 0u) {
        uint32_t cur = 0u;
        if (uart_get_baudrate(esp_at_uart_port, &cur) == ESP_OK) ucp_saved_baud = cur;
        (void)un_uart_switch_baud(baud);
    }
    if (un_task_handle) xTaskNotifyGive(un_task_handle);
}

/* Feed one idle UART byte into the binary PING open sniffer (under rx+tx locks).
 * Returns true if the byte was consumed by the sniffer (or opened coprocessor mode). */
static bool ucp_probe_byte(uint8_t b) {
    if (!ucp_probe_eligible()) {
        if (ucp_probe_pos) ucp_probe_flush_pass();
        return false;
    }
    uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (ucp_probe_pos == 0u) {
        if (b != COPROC_SYNC_MAGIC) return false;
        ucp_probe_buf[0] = b;
        ucp_probe_pos = 1u;
        ucp_probe_last_ms = now_ms;
        return true;
    }
    ucp_probe_last_ms = now_ms;
    bool ok = true;
    if (ucp_probe_pos == 1u && b != COPROC_CMD_PING) ok = false;
    else if (ucp_probe_pos == 3u && (b & COPROC_FLAG_NO_CRC) != 0u) ok = false;
    else if (ucp_probe_pos == 4u && b != 0u && b != sizeof(coproc_cmd_ping_open_t)) ok = false;
    else if (ucp_probe_pos == 5u && b != 0u) ok = false;

    if (!ok) {
        ucp_probe_flush_pass();
        if (b == COPROC_SYNC_MAGIC) {
            ucp_probe_buf[0] = b;
            ucp_probe_pos = 1u;
            return true;
        }
        ucp_pass_push(b);
        return true;
    }

    ucp_probe_buf[ucp_probe_pos++] = b;
    if (ucp_probe_pos >= 6u) {
        uint8_t need = (uint8_t)(7u + ucp_probe_buf[4]); /* 7 or 15 */
        if (ucp_probe_pos == need) {
            uint8_t want_crc = coproc_crc8(ucp_probe_buf, (size_t)(need - 1u));
            if (b == want_crc) {
                ucp_probe_pos = 0u;
                ucp_try_binary_open_locked(ucp_probe_buf);
            } else {
                ucp_probe_flush_pass();
            }
        }
    }
    return true;
}

static void ucp_probe_service(void) {
    if (ucp_probe_pos > 0u) {
        uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        if (!ucp_probe_eligible() || (uint32_t)(now_ms - ucp_probe_last_ms) > 40u) {
            ucp_probe_flush_pass();
        }
    }
    if (!ucp_probe_eligible() || ucp_pass_len > ucp_pass_pos) return;
#ifdef CONFIG_UN_BOOT6_HOST
    /* At 9600 baud, un_boot6_service() runs first and feeds every non-BL6 byte
     * through ucp_probe_byte(). Reading raw UART here too would race it, steal
     * 0x1B BL6 probes, or bypass un_boot_up / un_boot6_pass. */
    if (un_boot6_eligible()) return;
#endif
    ucp_pass_pos = ucp_pass_len = 0u;
    while (at_port_get_data_length() > 0 &&
           ucp_pass_len <= (uint8_t)(sizeof(ucp_pass_buf) - sizeof(ucp_probe_buf)) &&
           ucp_probe_eligible()) {
        uint8_t b = 0u;
        if (at_port_read_data(&b, 1) != 1) break;
        if (!ucp_probe_byte(b)) ucp_pass_push(b);
    }
}
#endif
