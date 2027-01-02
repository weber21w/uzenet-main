/* Opt-in local LAN room host/join/auto engine (COPROC_SYS_ROOM_CTL / BL6).
 * Uses the portable single-room core (un_room_core.c) so ATmega644 games run
 * the exact same UnEndpoint / UrClient code as online play with 0 bytes of
 * extra 644 code (no Wi-Fi UI, no SSID/PSK formatting, no CWLAP parsing).
 *
 * Improvements over the initial prototype:
 *  - Same-router STA LAN discovery (UDP broadcast UNLP/UNLB on port 43810):
 *    when consoles are already on the same Wi-Fi router, HOST and JOIN stay on
 *    STA without switching to SoftAP (preserving UM_SCORES and home Wi-Fi).
 *  - Offline SoftAP fallback when no router is connected (conventions/travel).
 *  - True non-blocking state machine: STA probe, targeted ch-6 SoftAP scan
 *    (real AUTO join-or-host), async DHCP wait, non-blocking client TCP ticket
 *    fetch, and 2-slot non-blocking host TCP accept so nothing stalls 60 Hz.
 *  - Zero-copy local host TX/RX path (no 127.0.0.1 lwIP loopback bounce).
 *  - Rematch preservation: re-entering UM_START on host resets UrRoomCore
 *    without bouncing SoftAP or kicking joined peers.
 *  - LAN-aware UM_STATUS_TEXT v2 via ue_lan_status_text().
 *
 * All Wi-Fi changes use WIFI_STORAGE_RAM so saved home router credentials in
 * flash are never modified. Zero host/ring RAM is allocated when idle. */
#ifdef CONFIG_UN_LAN_ROOM
#include "un_room_core.h"
#include "un_endpoint.h"
#ifndef UN_LAN_ROOM_HOST_TEST
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "tcpip_adapter.h"
#include <fcntl.h>
#include <errno.h>
#endif
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define ULR_LOCAL_RX_SLOTS  16u
#define ULR_PENDING_TCP_MAX 2u
#define ULR_TCP_ACCEPT_MS   1500u
#define ULR_TCP_CLIENT_MS   2500u
#define ULR_STA_PROBE_AUTO  600u
#define ULR_STA_PROBE_JOIN  900u
#define ULR_PROBE_INTERVAL  150u
#define ULR_AP_SCAN_POLL_MS 180u
#define ULR_AP_SCAN_MAX_MS  450u
#define ULR_WIFI_JOIN_MS    6000u

enum {
    ULR_ST_IDLE = 0,
    ULR_ST_STA_PROBE,
    ULR_ST_AP_SCAN,
    ULR_ST_WIFI_JOIN,
    ULR_ST_TCP_OPEN,
    ULR_ST_HOST_READY,
    ULR_ST_JOIN_READY,
    ULR_ST_FAILED
};

typedef struct {
    UrRoomCore room;
    uint8_t    rx_buf[ULR_LOCAL_RX_SLOTS][UV3_PACKET_MAX];
    uint8_t    rx_len[ULR_LOCAL_RX_SLOTS];
    uint8_t    rx_head;
    uint8_t    rx_tail;
} UlrHost;

typedef struct {
    int      fd;
    uint8_t  req[UR_REQUEST];
    uint8_t  got;
    uint32_t born;
} UlrPendingTcp;

static uint8_t     ulr_mode;          /* UNROOM_MODE_* */
static uint8_t     ulr_slot;          /* 0..9 */
static uint8_t     ulr_state;         /* ULR_ST_* */
static uint8_t     ulr_started;       /* Host listener sockets active */
static uint8_t     ulr_softap_active; /* True when hosting on WIFI_MODE_AP */
static uint8_t     ulr_wifi_saved;
static wifi_mode_t ulr_saved_wifi_mode;
static UlrHost    *ulr_host;          /* Lazily allocated in HOST mode only */
static UrRoomCore *ulr_room;          /* Alias to &ulr_host->room for un_sys_ctl */
static int         ulr_tcp_fd   = -1;
static int         ulr_udp_fd   = -1;
static int         ulr_probe_fd = -1;
static int         ulr_cli_fd   = -1;
static UlrPendingTcp ulr_pending[ULR_PENDING_TCP_MAX] = { { -1, {0}, 0, 0 }, { -1, {0}, 0, 0 } };
static uint8_t     ulr_cfg[UR_CONFIG];
static uint8_t     ulr_cfg_valid;
static uint8_t     ulr_cli_req[UR_REQUEST];
static uint8_t     ulr_cli_tkt[UR_TICKET];
static uint8_t     ulr_cli_sent;
static uint8_t     ulr_cli_got;
static uint8_t     ulr_ticket_ready;
static uint8_t     ulr_ticket_failed;
static uint8_t     ulr_host_ip[4];
static uint8_t     ulr_target_ip[4];
static uint16_t    ulr_port        = UNROOM_DEFAULT_PORT;
static uint16_t    ulr_target_port = UNROOM_DEFAULT_PORT;
static uint32_t    ulr_state_at;
static uint32_t    ulr_probe_tx_at;
static char        ulr_ssid[16];
static char        ulr_psk[17];

#ifndef ULR_BCAST_IP_INIT
#define ULR_BCAST_IP_INIT { 255u, 255u, 255u, 255u }
#endif
static uint8_t ulr_bcast_ip[4] = ULR_BCAST_IP_INIT;

/* Synthetic peer address used for zero-copy local host UrClient <-> UrRoomCore. */
static const ur_core_addr_t ulr_local_peer_addr = { { 127u, 0u, 0u, 1u }, 1u };

static uint32_t ulr_now_ms(void) {
    return (uint32_t)xTaskGetTickCount() * (uint32_t)portTICK_PERIOD_MS;
}

static uint64_t ulr_now_us(void *user) {
    (void)user;
    return (uint64_t)ulr_now_ms() * 1000ULL;
}

static int ulr_rand(void *user, uint8_t *out, size_t len) {
    (void)user;
    for (size_t i = 0; i < len; i += 4u) {
        uint32_t v = esp_random();
        size_t n = (len - i < 4u) ? (len - i) : 4u;
        memcpy(out + i, &v, n);
    }
    return 1;
}

static int ulr_set_nonblock(int fd) {
    int fl = fcntl(fd, F_GETFL, 0);
    return (fl >= 0 && fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0) ? 0 : -1;
}

static bool ulr_get_sta_ip(uint8_t out_ip[4]) {
    tcpip_adapter_ip_info_t info;
    memset(&info, 0, sizeof(info));
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &info) != ESP_OK || info.ip.addr == 0u)
        return false;
    if (out_ip) memcpy(out_ip, &info.ip.addr, 4u);
    return true;
}

static bool ulr_is_local_peer(const ur_core_addr_t *a) {
    return a && a->port_le == ulr_local_peer_addr.port_le &&
           memcmp(a->ip, ulr_local_peer_addr.ip, 4u) == 0;
}

static void ulr_send_udp(void *user, const ur_core_addr_t *to,
                         const uint8_t *pkt, size_t len) {
    (void)user;
    if (!to || !pkt || !len || len > UV3_PACKET_MAX) return;
    /* Zero-copy local host path: bypass lwIP loopback completely. */
    if (ulr_host && ulr_is_local_peer(to)) {
        uint8_t next = (uint8_t)((ulr_host->rx_tail + 1u) % ULR_LOCAL_RX_SLOTS);
        if (next != ulr_host->rx_head) {
            memcpy(ulr_host->rx_buf[ulr_host->rx_tail], pkt, len);
            ulr_host->rx_len[ulr_host->rx_tail] = (uint8_t)len;
            ulr_host->rx_tail = next;
        }
        return;
    }
    if (ulr_udp_fd < 0) return;
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    memcpy(&sa.sin_addr.s_addr, to->ip, 4u);
    sa.sin_port = htons(to->port_le);
    (void)sendto(ulr_udp_fd, pkt, len, MSG_DONTWAIT, (struct sockaddr *)&sa, sizeof(sa));
}

static UrRoomCorePlatform ulr_plat(void) {
    UrRoomCorePlatform p = { NULL, ulr_now_us, ulr_rand, ulr_send_udp };
    return p;
}

static void ulr_close_pending_tcp(void) {
    for (unsigned i = 0; i < ULR_PENDING_TCP_MAX; i++) {
        if (ulr_pending[i].fd >= 0) {
            close(ulr_pending[i].fd);
            ulr_pending[i].fd = -1;
        }
        ulr_pending[i].got = 0u;
    }
}

static void ulr_close_client_sockets(void) {
    if (ulr_probe_fd >= 0) { close(ulr_probe_fd); ulr_probe_fd = -1; }
    if (ulr_cli_fd >= 0)   { close(ulr_cli_fd);   ulr_cli_fd   = -1; }
    ulr_cli_sent = 0u;
    ulr_cli_got = 0u;
}

static void ulr_close_host_sockets(void) {
    ulr_close_pending_tcp();
    if (ulr_tcp_fd >= 0) { close(ulr_tcp_fd); ulr_tcp_fd = -1; }
    if (ulr_udp_fd >= 0) { close(ulr_udp_fd); ulr_udp_fd = -1; }
    ulr_started = 0u;
}

/* Stop hosting and free the room; the saved home Wi-Fi mode stays recorded. */
static void ulr_end_host(void) {
    ulr_close_host_sockets();
    if (ulr_host) {
        UrRoomCorePlatform pl = ulr_plat();
        ur_core_end(&ulr_host->room, &pl);
        ur_core_reset(&ulr_host->room);
        free(ulr_host);
        ulr_host = NULL;
        ulr_room = NULL;
    }
    ulr_softap_active = 0u;
}

static void ulr_stop(void) {
    ulr_close_client_sockets();
    ulr_end_host();
    if (ulr_wifi_saved) {
        (void)esp_wifi_set_storage(WIFI_STORAGE_FLASH);
        (void)esp_wifi_set_mode(ulr_saved_wifi_mode);
        if (ulr_saved_wifi_mode == WIFI_MODE_STA || ulr_saved_wifi_mode == WIFI_MODE_APSTA)
            (void)esp_wifi_connect();
        ulr_wifi_saved = 0u;
    }
    ulr_cfg_valid = 0u;
    ulr_ticket_ready = 0u;
    ulr_ticket_failed = 0u;
    ulr_state = ULR_ST_IDLE;
    ulr_mode = UNROOM_MODE_OFF;
    ulr_ssid[0] = '\0';
    ulr_psk[0] = '\0';
}

static bool ulr_open_host_sockets(const uint8_t adv_ip[4]) {
    if (!ulr_host) {
        ulr_host = (UlrHost *)calloc(1, sizeof(*ulr_host));
        if (!ulr_host) return false;
        ulr_room = &ulr_host->room;
    } else {
        ur_core_reset(&ulr_host->room);
        ulr_host->rx_head = ulr_host->rx_tail = 0u;
    }
    ulr_close_host_sockets();
    ulr_tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    ulr_udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (ulr_tcp_fd < 0 || ulr_udp_fd < 0) {
        ulr_close_host_sockets();
        return false;
    }
    int one = 1;
    setsockopt(ulr_tcp_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    setsockopt(ulr_udp_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = htons(ulr_port);
    if (bind(ulr_tcp_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
        listen(ulr_tcp_fd, 4) != 0 ||
        bind(ulr_udp_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
        ulr_set_nonblock(ulr_tcp_fd) != 0 ||
        ulr_set_nonblock(ulr_udp_fd) != 0) {
        ulr_close_host_sockets();
        return false;
    }
    memcpy(ulr_host_ip, adv_ip, 4u);
    ulr_started = 1u;
    ulr_state = ULR_ST_HOST_READY;
    ulr_state_at = ulr_now_ms();
    return true;
}

static bool ulr_start_host_sta(const uint8_t sta_ip[4]) {
    ulr_softap_active = 0u;
    return ulr_open_host_sockets(sta_ip);
}

static bool ulr_start_host_ap(const uint8_t cfg[UR_CONFIG]) {
    static const uint8_t ap_ip[4] = { 192u, 168u, 4u, 1u };
    ur_core_derive_ssid(cfg, ulr_slot, ulr_ssid);
    ur_core_derive_psk(cfg, ulr_slot, ulr_psk);
    if (!ulr_wifi_saved) {
        if (esp_wifi_get_mode(&ulr_saved_wifi_mode) == ESP_OK) ulr_wifi_saved = 1u;
    }
    wifi_config_t ap;
    memset(&ap, 0, sizeof(ap));
    strncpy((char *)ap.ap.ssid, ulr_ssid, sizeof(ap.ap.ssid) - 1u);
    ap.ap.ssid_len = (uint8_t)strlen(ulr_ssid);
    strncpy((char *)ap.ap.password, ulr_psk, sizeof(ap.ap.password) - 1u);
    ap.ap.max_connection = 4;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.channel = 6;
    (void)esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_AP, &ap) != ESP_OK) {
        return false;
    }
    if (!ulr_open_host_sockets(ap_ip)) return false;
    ulr_softap_active = 1u;
    return true;
}

static bool ulr_start_host_best(const uint8_t cfg[UR_CONFIG]) {
    /* Rematch fast-path: keep SoftAP/STA sockets up for the same game+slot. */
    if (ulr_started && ulr_host && ulr_cfg_valid &&
        memcmp(ulr_cfg, cfg, UR_CONFIG) == 0) {
        if (ulr_host->room.used && (ulr_host->room.ended || !ulr_host->room.claimed))
            ur_core_reset(&ulr_host->room);
        ulr_host->rx_head = ulr_host->rx_tail = 0u;
        ulr_state = ULR_ST_HOST_READY;
        return true;
    }
    uint8_t sta_ip[4];
    if (ulr_get_sta_ip(sta_ip) && !ulr_softap_active) {
        if (ulr_start_host_sta(sta_ip)) return true;
    }
    return ulr_start_host_ap(cfg);
}

static bool ulr_begin_tcp_open(const uint8_t ip[4], uint16_t port, uint32_t now) {
    ulr_close_client_sockets();
    ulr_cli_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (ulr_cli_fd < 0 || ulr_set_nonblock(ulr_cli_fd) != 0) {
        ulr_close_client_sockets();
        ulr_state = ULR_ST_FAILED;
        ulr_ticket_failed = 1u;
        return false;
    }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    memcpy(&sa.sin_addr.s_addr, ip, 4u);
    sa.sin_port = htons(port);
    int rc = connect(ulr_cli_fd, (struct sockaddr *)&sa, sizeof(sa));
    if (rc != 0 && errno != EINPROGRESS && errno != EALREADY) {
        ulr_close_client_sockets();
        ulr_state = ULR_ST_FAILED;
        ulr_ticket_failed = 1u;
        return false;
    }
    memcpy(ulr_target_ip, ip, 4u);
    ulr_target_port = port;
    ulr_cli_sent = 0u;
    ulr_cli_got = 0u;
    ulr_state = ULR_ST_TCP_OPEN;
    ulr_state_at = now;
    return true;
}

static bool ulr_sta_associated_to_softap(void) {
    wifi_ap_record_t ap;
    memset(&ap, 0, sizeof(ap));
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return false;
    if (strncmp((const char *)ap.ssid, ulr_ssid, sizeof(ap.ssid)) != 0) return false;
    return ulr_get_sta_ip(NULL);
}

static bool ulr_begin_wifi_join(const uint8_t cfg[UR_CONFIG], uint32_t now) {
    static const uint8_t ap_ip[4] = { 192u, 168u, 4u, 1u };
    ur_core_derive_ssid(cfg, ulr_slot, ulr_ssid);
    ur_core_derive_psk(cfg, ulr_slot, ulr_psk);
    /* Rematch fast-path: if already associated to this SoftAP with DHCP IP,
     * skip Wi-Fi reconnect and open the ticket socket right away. */
    if (ulr_wifi_saved && ulr_sta_associated_to_softap()) {
        return ulr_begin_tcp_open(ap_ip, ulr_port, now);
    }
    if (!ulr_wifi_saved) {
        if (esp_wifi_get_mode(&ulr_saved_wifi_mode) == ESP_OK) ulr_wifi_saved = 1u;
    }
    wifi_config_t sta;
    memset(&sta, 0, sizeof(sta));
    strncpy((char *)sta.sta.ssid, ulr_ssid, sizeof(sta.sta.ssid) - 1u);
    strncpy((char *)sta.sta.password, ulr_psk, sizeof(sta.sta.password) - 1u);
    (void)esp_wifi_set_storage(WIFI_STORAGE_RAM);
    (void)esp_wifi_disconnect();
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_STA, &sta) != ESP_OK ||
        esp_wifi_connect() != ESP_OK) {
        ulr_state = ULR_ST_FAILED;
        ulr_ticket_failed = 1u;
        return false;
    }
    ulr_state = ULR_ST_WIFI_JOIN;
    ulr_state_at = now;
    return true;
}

static bool ulr_begin_sta_probe(uint32_t now) {
    ulr_close_client_sockets();
    ulr_probe_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (ulr_probe_fd < 0 || ulr_set_nonblock(ulr_probe_fd) != 0) {
        ulr_close_client_sockets();
        return false;
    }
#ifdef SO_BROADCAST
    int one = 1;
    setsockopt(ulr_probe_fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
#endif
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = 0;
    if (bind(ulr_probe_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
        ulr_close_client_sockets();
        return false;
    }
    ulr_state = ULR_ST_STA_PROBE;
    ulr_state_at = now;
    ulr_probe_tx_at = now - ULR_PROBE_INTERVAL;
    return true;
}

static bool ulr_begin_ap_scan(const uint8_t cfg[UR_CONFIG], uint32_t now) {
    ur_core_derive_ssid(cfg, ulr_slot, ulr_ssid);
    ur_core_derive_psk(cfg, ulr_slot, ulr_psk);
    if (!ulr_wifi_saved) {
        if (esp_wifi_get_mode(&ulr_saved_wifi_mode) == ESP_OK) ulr_wifi_saved = 1u;
    }
    (void)esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) return false;
    wifi_scan_config_t sc;
    memset(&sc, 0, sizeof(sc));
    sc.ssid = (uint8_t *)ulr_ssid;
    sc.channel = 6u;
    sc.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    sc.scan_time.active.min = 60u;
    sc.scan_time.active.max = 120u;
    if (esp_wifi_scan_start(&sc, false) != ESP_OK) return false;
    ulr_state = ULR_ST_AP_SCAN;
    ulr_state_at = now;
    return true;
}

static int ulr_local_open_now(const uint8_t req[UR_REQUEST], uint8_t reply[UR_TICKET]) {
    if (!ulr_host) return -1;
    static const uint8_t lo_ip[4] = { 127u, 0u, 0u, 1u };
    UrRoomCorePlatform pl = ulr_plat();
    return ur_core_open(&ulr_host->room, &pl, req, lo_ip, ulr_port, reply);
}

/* Public hooks used by un_net.inc and un_esp.inc */
static uint8_t un_lan_room_mode(void) {
    return ulr_mode;
}

static bool un_lan_room_active(void) {
    return ulr_mode != UNROOM_MODE_OFF;
}

static bool un_lan_room_busy(void) {
    return ulr_started ||
           (ulr_state != ULR_ST_IDLE && ulr_state != ULR_ST_FAILED);
}

static bool un_lan_room_is_host_endpoint(const uint8_t address[6]) {
    if (!ulr_host || !address) return false;
    uint16_t port = (uint16_t)address[4] | ((uint16_t)address[5] << 8);
    return port == ulr_port &&
           address[0] == 127u && address[1] == 0u &&
           address[2] == 0u   && address[3] == 1u;
}

static void un_lan_room_local_tx(const uint8_t *pkt, size_t len) {
    if (!ulr_host || !pkt || !len) return;
    UrRoomCorePlatform pl = ulr_plat();
    (void)ur_core_receive(&ulr_host->room, &pl, pkt, len, &ulr_local_peer_addr);
}

static int un_lan_room_local_rx(uint8_t *out, size_t cap) {
    if (!ulr_host || ulr_host->rx_head == ulr_host->rx_tail) return 0;
    uint8_t len = ulr_host->rx_len[ulr_host->rx_head];
    if (len > cap) len = (uint8_t)cap;
    memcpy(out, ulr_host->rx_buf[ulr_host->rx_head], len);
    ulr_host->rx_head = (uint8_t)((ulr_host->rx_head + 1u) % ULR_LOCAL_RX_SLOTS);
    return (int)len;
}

/* Begin LAN matchmaking for cfg[19] + req[25] (non-blocking!).
 * Returns:
 *   0  -> immediate host ticket ready in `tkt_out`
 *   1  -> async discovery/join in progress (poll un_lan_room_take_ticket)
 *  -1  -> hard startup failure */
static int un_lan_room_begin(const uint8_t cfg[UR_CONFIG],
                             const uint8_t req[UR_REQUEST],
                             uint8_t tkt_out[UR_TICKET],
                             uint32_t now) {
    if (ulr_mode == UNROOM_MODE_OFF) return -1;
    ulr_close_client_sockets();
    ulr_ticket_ready = 0u;
    ulr_ticket_failed = 0u;
    memcpy(ulr_cli_req, req, UR_REQUEST);

    if (ulr_mode == UNROOM_MODE_HOST) {
        if (!ulr_start_host_best(cfg)) {
            ulr_state = ULR_ST_FAILED;
            return -1;
        }
        memcpy(ulr_cfg, cfg, UR_CONFIG);
        ulr_cfg_valid = 1u;
        return ulr_local_open_now(req, tkt_out) == 0 ? 0 : -1;
    }

    bool same_game = ulr_cfg_valid && memcmp(ulr_cfg, cfg, UR_CONFIG) == 0;
    memcpy(ulr_cfg, cfg, UR_CONFIG);
    ulr_cfg_valid = 1u;

    /* If already hosting from a prior AUTO promotion for the same game, reuse host!
     * Another game has another SoftAP name and may already have a host: search again. */
    if (ulr_mode == UNROOM_MODE_AUTO && ulr_host && !same_game) ulr_end_host();
    if (ulr_mode == UNROOM_MODE_AUTO && ulr_started && ulr_host) {
        if (ulr_host->room.used && (ulr_host->room.ended || !ulr_host->room.claimed))
            ur_core_reset(&ulr_host->room);
        ulr_host->rx_head = ulr_host->rx_tail = 0u;
        ulr_state = ULR_ST_HOST_READY;
        return ulr_local_open_now(req, tkt_out) == 0 ? 0 : -1;
    }

    uint8_t sta_ip[4];
    bool has_sta = ulr_get_sta_ip(sta_ip);
    if (ulr_mode == UNROOM_MODE_JOIN) {
        if (has_sta && !ulr_wifi_saved && ulr_begin_sta_probe(now))
            return 1;
        return ulr_begin_wifi_join(cfg, now) ? 1 : -1;
    }

    /* UNROOM_MODE_AUTO: probe same-router STA first; if offline, scan SoftAP ch 6. */
    if (has_sta && !ulr_wifi_saved) {
        if (ulr_begin_sta_probe(now)) return 1;
        if (ulr_start_host_sta(sta_ip) && ulr_local_open_now(req, tkt_out) == 0)
            return 0;
        ulr_state = ULR_ST_FAILED;
        return -1;
    }
    if (ulr_begin_ap_scan(cfg, now)) return 1;
    if (ulr_start_host_ap(cfg) && ulr_local_open_now(req, tkt_out) == 0)
        return 0;
    ulr_state = ULR_ST_FAILED;
    return -1;
}

/* Poll async LAN ticket result from un_net_poll():
 *   1 -> ticket copied into tkt_out
 *   0 -> still in progress
 *  -1 -> failed */
static int un_lan_room_take_ticket(uint8_t tkt_out[UR_TICKET]) {
    if (ulr_ticket_ready) {
        memcpy(tkt_out, ulr_cli_tkt, UR_TICKET);
        ulr_ticket_ready = 0u;
        return 1;
    }
    if (ulr_ticket_failed) {
        ulr_ticket_failed = 0u;
        return -1;
    }
    return 0;
}

/* Called on match close / UM_CANCEL: clean up match state without dropping SoftAP
 * or clearing ulr_mode so rematches reconnect immediately. */
static void un_lan_room_on_close(void) {
    if (ulr_mode == UNROOM_MODE_OFF) return;
    ulr_close_client_sockets();
    ulr_ticket_ready = 0u;
    ulr_ticket_failed = 0u;
    if (ulr_host) {
        UrRoomCorePlatform pl = ulr_plat();
        if (ulr_host->room.used) {
            ur_core_end(&ulr_host->room, &pl);
            ur_core_reset(&ulr_host->room);
        }
        ulr_host->rx_head = ulr_host->rx_tail = 0u;
        ulr_state = ulr_started ? ULR_ST_HOST_READY : ULR_ST_IDLE;
    } else {
        ulr_state = ULR_ST_IDLE;
    }
}

static void ulr_promote_to_host(void) {
    uint8_t sta_ip[4];
    bool ok = false;
    if (ulr_get_sta_ip(sta_ip) && !ulr_wifi_saved)
        ok = ulr_start_host_sta(sta_ip);
    else
        ok = ulr_start_host_ap(ulr_cfg);
    if (ok && ulr_local_open_now(ulr_cli_req, ulr_cli_tkt) == 0) {
        ulr_ticket_ready = 1u;
    } else {
        ulr_state = ULR_ST_FAILED;
        ulr_ticket_failed = 1u;
    }
}

static void ulr_tick_async_join(uint32_t now) {
    if (ulr_state == ULR_ST_STA_PROBE && ulr_probe_fd >= 0) {
        if ((uint32_t)(now - ulr_probe_tx_at) >= ULR_PROBE_INTERVAL) {
            uint8_t probe[UR_LAN_PROBE_BYTES];
            ur_core_lan_probe(ulr_cfg, ulr_slot, probe);
            struct sockaddr_in dst;
            memset(&dst, 0, sizeof(dst));
            dst.sin_family = AF_INET;
            memcpy(&dst.sin_addr.s_addr, ulr_bcast_ip, 4u);
            dst.sin_port = htons(ulr_port);
            (void)sendto(ulr_probe_fd, probe, sizeof(probe), MSG_DONTWAIT,
                         (struct sockaddr *)&dst, sizeof(dst));
            ulr_probe_tx_at = now;
        }
        uint8_t buf[UR_LAN_BEACON_BYTES + 8u];
        struct sockaddr_in src;
        socklen_t slen = sizeof(src);
        ssize_t got = recvfrom(ulr_probe_fd, buf, sizeof(buf), MSG_DONTWAIT,
                               (struct sockaddr *)&src, &slen);
        if (got > 0) {
            uint8_t hip[4];
            uint16_t hport = 0u;
            if (ur_core_lan_parse_beacon(buf, (size_t)got, ulr_cfg, ulr_slot, hip, &hport)) {
                (void)ulr_begin_tcp_open(hip, hport, now);
                return;
            }
        }
        uint32_t limit = (ulr_mode == UNROOM_MODE_AUTO) ? ULR_STA_PROBE_AUTO : ULR_STA_PROBE_JOIN;
        if ((uint32_t)(now - ulr_state_at) >= limit) {
            ulr_close_client_sockets();
            if (ulr_mode == UNROOM_MODE_AUTO) {
                ulr_promote_to_host();
            } else {
                (void)ulr_begin_wifi_join(ulr_cfg, now);
            }
        }
        return;
    }

    if (ulr_state == ULR_ST_AP_SCAN) {
        uint32_t elapsed = (uint32_t)(now - ulr_state_at);
        if (elapsed < ULR_AP_SCAN_POLL_MS) return;
        uint16_t num = 0u;
        if (esp_wifi_scan_get_ap_num(&num) == ESP_OK && num > 0u) {
            wifi_ap_record_t rec;
            uint16_t one = 1u;
            if (esp_wifi_scan_get_ap_records(&one, &rec) == ESP_OK && one > 0u &&
                strncmp((const char *)rec.ssid, ulr_ssid, sizeof(rec.ssid)) == 0) {
                (void)ulr_begin_wifi_join(ulr_cfg, now);
                return;
            }
        }
        if (elapsed >= ULR_AP_SCAN_MAX_MS) {
            ulr_promote_to_host();
        }
        return;
    }

    if (ulr_state == ULR_ST_WIFI_JOIN) {
        if (ulr_sta_associated_to_softap()) {
            static const uint8_t ap_ip[4] = { 192u, 168u, 4u, 1u };
            (void)ulr_begin_tcp_open(ap_ip, ulr_port, now);
            return;
        }
        if ((uint32_t)(now - ulr_state_at) >= ULR_WIFI_JOIN_MS) {
            ulr_state = ULR_ST_FAILED;
            ulr_ticket_failed = 1u;
        }
        return;
    }

    if (ulr_state == ULR_ST_TCP_OPEN && ulr_cli_fd >= 0) {
        if ((uint32_t)(now - ulr_state_at) >= ULR_TCP_CLIENT_MS) {
            ulr_close_client_sockets();
            ulr_state = ULR_ST_FAILED;
            ulr_ticket_failed = 1u;
            return;
        }
        if (ulr_cli_sent < UR_REQUEST) {
            ssize_t n = send(ulr_cli_fd, ulr_cli_req + ulr_cli_sent,
                             (size_t)(UR_REQUEST - ulr_cli_sent), MSG_DONTWAIT);
            if (n > 0) {
                ulr_cli_sent = (uint8_t)(ulr_cli_sent + (uint8_t)n);
            } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK &&
                       errno != EINPROGRESS && errno != ENOTCONN) {
                ulr_close_client_sockets();
                ulr_state = ULR_ST_FAILED;
                ulr_ticket_failed = 1u;
                return;
            }
        }
        if (ulr_cli_sent == UR_REQUEST) {
            ssize_t n = recv(ulr_cli_fd, ulr_cli_tkt + ulr_cli_got,
                             (size_t)(UR_TICKET - ulr_cli_got), MSG_DONTWAIT);
            if (n > 0) {
                ulr_cli_got = (uint8_t)(ulr_cli_got + (uint8_t)n);
                if (ulr_cli_got == UR_TICKET) {
                    ulr_close_client_sockets();
                    if (ulr_cli_tkt[5] == 0u) {
                        ulr_state = ULR_ST_JOIN_READY;
                        ulr_ticket_ready = 1u;
                    } else {
                        ulr_state = ULR_ST_FAILED;
                        ulr_ticket_failed = 1u;
                    }
                }
            } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
                ulr_close_client_sockets();
                ulr_state = ULR_ST_FAILED;
                ulr_ticket_failed = 1u;
            }
        }
    }
}

static void ulr_tick_host(uint32_t now) {
    if (!ulr_host || !ulr_started) return;
    UrRoomCorePlatform pl = ulr_plat();

    /* 1. Accept incoming TCP ticket connections without blocking. */
    if (ulr_tcp_fd >= 0) {
        struct sockaddr_in cli;
        socklen_t clen = sizeof(cli);
        int cfd = accept(ulr_tcp_fd, (struct sockaddr *)&cli, &clen);
        if (cfd >= 0) {
            int placed = 0;
            if (ulr_set_nonblock(cfd) == 0) {
                for (unsigned i = 0; i < ULR_PENDING_TCP_MAX; i++) {
                    if (ulr_pending[i].fd < 0) {
                        ulr_pending[i].fd = cfd;
                        ulr_pending[i].got = 0u;
                        ulr_pending[i].born = now;
                        placed = 1;
                        break;
                    }
                }
            }
            if (!placed) close(cfd);
        }
    }

    /* 2. Incrementally read 25-byte UR_OPEN on accepted sockets (1.5 s cap). */
    for (unsigned i = 0; i < ULR_PENDING_TCP_MAX; i++) {
        UlrPendingTcp *slot = &ulr_pending[i];
        if (slot->fd < 0) continue;
        if ((uint32_t)(now - slot->born) >= ULR_TCP_ACCEPT_MS) {
            close(slot->fd);
            slot->fd = -1;
            slot->got = 0u;
            continue;
        }
        ssize_t n = recv(slot->fd, slot->req + slot->got,
                         (size_t)(UR_REQUEST - slot->got), MSG_DONTWAIT);
        if (n > 0) {
            slot->got = (uint8_t)(slot->got + (uint8_t)n);
            if (slot->got == UR_REQUEST) {
                uint8_t tkt[UR_TICKET];
                (void)ur_core_open(&ulr_host->room, &pl, slot->req,
                                   ulr_host_ip, ulr_port, tkt);
                (void)send(slot->fd, tkt, sizeof(tkt), MSG_DONTWAIT);
                close(slot->fd);
                slot->fd = -1;
                slot->got = 0u;
            }
        } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
            close(slot->fd);
            slot->fd = -1;
            slot->got = 0u;
        }
    }

    /* 3. Pump incoming UDP: answer UNLP discovery probes, else feed UrRoomCore. */
    if (ulr_udp_fd >= 0) {
        uint8_t pkt[UV3_PACKET_MAX];
        for (unsigned n = 0; n < 16u; n++) {
            struct sockaddr_in src;
            socklen_t slen = sizeof(src);
            ssize_t got = recvfrom(ulr_udp_fd, pkt, sizeof(pkt), MSG_DONTWAIT,
                                   (struct sockaddr *)&src, &slen);
            if (got <= 0) break;
            if (ulr_cfg_valid &&
                ur_core_lan_match_probe(pkt, (size_t)got, ulr_cfg, ulr_slot)) {
                uint8_t bcn[UR_LAN_BEACON_BYTES];
                ur_core_lan_beacon(ulr_cfg, ulr_slot, ulr_host_ip, ulr_port, bcn);
                (void)sendto(ulr_udp_fd, bcn, sizeof(bcn), MSG_DONTWAIT,
                             (struct sockaddr *)&src, slen);
                continue;
            }
            ur_core_addr_t addr;
            memcpy(addr.ip, &src.sin_addr.s_addr, 4u);
            addr.port_le = ntohs(src.sin_port);
            (void)ur_core_receive(&ulr_host->room, &pl, pkt, (size_t)got, &addr);
        }
    }

    ur_core_tick(&ulr_host->room, &pl);
}

static void un_lan_room_tick(void) {
    if (ulr_mode == UNROOM_MODE_OFF) return;
    uint32_t now = ulr_now_ms();
    ulr_tick_async_join(now);
    ulr_tick_host(now);
}

/* LAN-aware status override for UM_STATUS_TEXT v2 (zero AVR bytes). */
const char *ue_lan_status_text(uint8_t *icon, uint8_t *meta) {
    if (ulr_mode == UNROOM_MODE_OFF) return NULL;
    switch (ulr_state) {
        case ULR_ST_STA_PROBE:
            *icon = UE_ICON_CONNECT; *meta = UE_META(UE_SEV_WAIT, UE_ACT_WAIT);
            return "LAN: FINDING\nHOST...";
        case ULR_ST_AP_SCAN:
            *icon = UE_ICON_CONNECT; *meta = UE_META(UE_SEV_WAIT, UE_ACT_WAIT);
            return "LAN: SCANNING\nSOFTAP...";
        case ULR_ST_WIFI_JOIN:
            *icon = UE_ICON_CONNECT; *meta = UE_META(UE_SEV_WAIT, UE_ACT_WAIT);
            return "LAN: JOINING\nWIFI...";
        case ULR_ST_TCP_OPEN:
            *icon = UE_ICON_CONNECT; *meta = UE_META(UE_SEV_WAIT, UE_ACT_WAIT);
            return "LAN: OPENING\nROOM...";
        case ULR_ST_HOST_READY:
            *icon = UE_ICON_ONLINE; *meta = UE_META(UE_SEV_INFO, UE_ACT_NONE);
            return ulr_softap_active ? "LAN SOFTAP\nHOST READY" : "LAN HOST\nREADY";
        case ULR_ST_FAILED:
            *icon = UE_ICON_ERROR; *meta = UE_META(UE_SEV_FATAL, UE_ACT_RETRY);
            return "LAN: NO HOST\nFOUND";
        default:
            return NULL;
    }
}

/* SoftAP/STA LAN room query/setup is served via binary COPROC_CMD_SYS_CTL (un_sys_ctl.inc). */
#endif
