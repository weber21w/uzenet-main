/* Host regression test for custom-firmware/firmware/un_lan_room.inc:
 * Exercises the ACTUAL firmware LAN state machine, same-router STA UDP
 * discovery (UNLP/UNLB), non-blocking host TCP accept (fragmented + stalled),
 * zero-copy host local TX/RX, rematch preservation, offline AUTO SoftAP scan
 * fallback vs join, Wi-Fi restore on ulr_stop(), and LAN UM_STATUS_TEXT v2. */
#define CONFIG_UN_LAN_ROOM 1
#define UN_LAN_ROOM_HOST_TEST 1

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "un_client.h"
#include "un_endpoint.h"
#include "un_game.h"
#include "un_room_core.h"

/* ---- Minimal ESP-IDF / FreeRTOS mocks for un_lan_room.inc ---- */
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
typedef int wifi_mode_t;
#define WIFI_MODE_NULL  0
#define WIFI_MODE_STA   1
#define WIFI_MODE_AP    2
#define WIFI_MODE_APSTA 3
typedef int wifi_storage_t;
#define WIFI_STORAGE_FLASH 0
#define WIFI_STORAGE_RAM   1
#define WIFI_IF_STA 0
#define WIFI_IF_AP  1
#define WIFI_AUTH_WPA2_PSK 3
#define WIFI_SCAN_TYPE_ACTIVE 0
#define TCPIP_ADAPTER_IF_STA 0
#define portTICK_PERIOD_MS 1u

typedef struct {
    struct {
        uint8_t ssid[32];
        uint8_t password[64];
        uint8_t ssid_len;
        uint8_t channel;
        uint8_t authmode;
        uint8_t max_connection;
    } ap;
    struct {
        uint8_t ssid[32];
        uint8_t password[64];
    } sta;
} wifi_config_t;

typedef struct {
    uint8_t *ssid;
    uint8_t channel;
    uint8_t scan_type;
    struct { struct { uint32_t min, max; } active; } scan_time;
} wifi_scan_config_t;

typedef struct {
    uint8_t ssid[33];
    int8_t rssi;
    uint8_t primary;
} wifi_ap_record_t;

typedef struct {
    struct { uint32_t addr; } ip;
} tcpip_adapter_ip_info_t;

static uint32_t mock_ms = 1000u;
static uint32_t mock_rng = 0xCAFEBABEu;
static wifi_mode_t mock_wifi_mode = WIFI_MODE_STA;
static wifi_storage_t mock_wifi_storage = WIFI_STORAGE_FLASH;
static uint8_t mock_sta_ip[4] = { 0, 0, 0, 0 };
static char mock_assoc_ssid[33];
static char mock_scan_ssid[33];
static int mock_scan_found;
static int mock_scan_fail;
static int mock_set_mode_calls;
static int mock_connect_calls;
static int mock_disconnect_calls;
static int mock_scan_calls;

static uint32_t xTaskGetTickCount(void) { return mock_ms; }
static uint32_t esp_random(void) {
    mock_rng ^= mock_rng << 13;
    mock_rng ^= mock_rng >> 17;
    mock_rng ^= mock_rng << 5;
    return mock_rng ? mock_rng : 0x12345678u;
}
static esp_err_t esp_wifi_get_mode(wifi_mode_t *m) { *m = mock_wifi_mode; return ESP_OK; }
static esp_err_t esp_wifi_set_mode(wifi_mode_t m) {
    mock_wifi_mode = m;
    mock_set_mode_calls++;
    return ESP_OK;
}
static esp_err_t esp_wifi_set_storage(wifi_storage_t s) { mock_wifi_storage = s; return ESP_OK; }
static esp_err_t esp_wifi_set_config(int iface, wifi_config_t *cfg) {
    (void)iface; (void)cfg;
    return ESP_OK;
}
static esp_err_t esp_wifi_connect(void) { mock_connect_calls++; return ESP_OK; }
static esp_err_t esp_wifi_disconnect(void) {
    mock_disconnect_calls++;
    mock_assoc_ssid[0] = '\0';
    memset(mock_sta_ip, 0, 4u);
    return ESP_OK;
}
static esp_err_t esp_wifi_scan_start(const wifi_scan_config_t *sc, bool block) {
    (void)sc; (void)block;
    mock_scan_calls++;
    return mock_scan_fail ? ESP_FAIL : ESP_OK;
}
static esp_err_t esp_wifi_scan_get_ap_num(uint16_t *n) {
    *n = mock_scan_found ? 1u : 0u;
    return ESP_OK;
}
static esp_err_t esp_wifi_scan_get_ap_records(uint16_t *n, wifi_ap_record_t *rec) {
    if (!mock_scan_found || !*n) { *n = 0u; return ESP_OK; }
    memset(rec, 0, sizeof(*rec));
    strncpy((char *)rec->ssid, mock_scan_ssid, sizeof(rec->ssid) - 1u);
    rec->rssi = -45;
    rec->primary = 6u;
    *n = 1u;
    return ESP_OK;
}
static esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t *ap) {
    if (!mock_assoc_ssid[0]) return ESP_FAIL;
    memset(ap, 0, sizeof(*ap));
    strncpy((char *)ap->ssid, mock_assoc_ssid, sizeof(ap->ssid) - 1u);
    return ESP_OK;
}
static esp_err_t tcpip_adapter_get_ip_info(int iface, tcpip_adapter_ip_info_t *info) {
    (void)iface;
    memcpy(&info->ip.addr, mock_sta_ip, 4u);
    return ESP_OK;
}

void un_put(uint8_t byte) { (void)byte; }

/* Redirect broadcast probes to loopback for deterministic host testing. */
#define ULR_BCAST_IP_INIT { 127u, 0u, 0u, 1u }
#include "../firmware/un_lan_room.inc"

static void reset_mocks(void) {
    ulr_stop();
    mock_ms = 1000u;
    mock_wifi_mode = WIFI_MODE_STA;
    mock_wifi_storage = WIFI_STORAGE_FLASH;
    memset(mock_sta_ip, 0, 4u);
    mock_assoc_ssid[0] = '\0';
    mock_scan_ssid[0] = '\0';
    mock_scan_found = 0;
    mock_scan_fail = 0;
    mock_set_mode_calls = 0;
    mock_connect_calls = 0;
    mock_disconnect_calls = 0;
    mock_scan_calls = 0;
    ulr_bcast_ip[0] = 127u; ulr_bcast_ip[1] = 0u; ulr_bcast_ip[2] = 0u; ulr_bcast_ip[3] = 1u;
}

static uint16_t pick_free_port(void) {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    assert(fd >= 0);
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sa.sin_port = 0;
    assert(bind(fd, (struct sockaddr *)&sa, sizeof(sa)) == 0);
    socklen_t len = sizeof(sa);
    assert(getsockname(fd, (struct sockaddr *)&sa, &len) == 0);
    uint16_t p = ntohs(sa.sin_port);
    close(fd);
    return p;
}

static void make_cfg(uint8_t cfg[UR_CONFIG]) {
    memset(cfg, 0, UR_CONFIG);
    memcpy(cfg, "TOWRUB01", 8u);
    cfg[8] = 0x12u; cfg[9] = 0x34u;
    cfg[16] = 1u;   /* local_count = 1 */
    cfg[17] = 4u;   /* max_players = 4 */
    cfg[18] = (uint8_t)(UR_READYSTART | 1u);
}

static void test_discovery_wire_codec(void) {
    uint8_t cfg[UR_CONFIG], cfg2[UR_CONFIG];
    make_cfg(cfg);
    memcpy(cfg2, cfg, UR_CONFIG);
    cfg2[8] ^= 1u;

    uint8_t probe[UR_LAN_PROBE_BYTES];
    assert(ur_core_lan_probe(cfg, 3u, probe) == UR_LAN_PROBE_BYTES);
    /* Must never collide with UV3 version bits (0xC0). */
    assert((probe[0] & 0xC0u) != 0xC0u);
    assert(ur_core_lan_match_probe(probe, sizeof(probe), cfg, 3u) == 1);
    assert(ur_core_lan_match_probe(probe, sizeof(probe), cfg, 2u) == 0);
    assert(ur_core_lan_match_probe(probe, sizeof(probe), cfg2, 3u) == 0);
    assert(ur_core_lan_match_probe(probe, sizeof(probe) - 1u, cfg, 3u) == 0);

    uint8_t ip[4] = { 192u, 168u, 1u, 42u }, out_ip[4] = {0};
    uint16_t out_port = 0u;
    uint8_t bcn[UR_LAN_BEACON_BYTES];
    assert(ur_core_lan_beacon(cfg, 3u, ip, 43810u, bcn) == UR_LAN_BEACON_BYTES);
    assert(ur_core_lan_parse_beacon(bcn, sizeof(bcn), cfg, 3u, out_ip, &out_port) == 1);
    assert(memcmp(out_ip, ip, 4u) == 0 && out_port == 43810u);
    assert(ur_core_lan_parse_beacon(bcn, sizeof(bcn), cfg, 0u, out_ip, &out_port) == 0);
    assert(ur_core_lan_parse_beacon(bcn, sizeof(bcn), cfg2, 3u, out_ip, &out_port) == 0);
    /* Reject zero IP / zero port. */
    uint8_t zero_ip[4] = { 0, 0, 0, 0 };
    ur_core_lan_beacon(cfg, 3u, zero_ip, 43810u, bcn);
    assert(ur_core_lan_parse_beacon(bcn, sizeof(bcn), cfg, 3u, out_ip, &out_port) == 0);
    ur_core_lan_beacon(cfg, 3u, ip, 0u, bcn);
    assert(ur_core_lan_parse_beacon(bcn, sizeof(bcn), cfg, 3u, out_ip, &out_port) == 0);
}

static void test_same_router_sta_host_probe_nonblocking_tcp_and_zerocopy(void) {
    reset_mocks();
    ulr_port = pick_free_port();
    /* Host is already on a home router (STA IP = 127.0.0.1 for local socket test). */
    mock_sta_ip[0] = 127u; mock_sta_ip[1] = 0u; mock_sta_ip[2] = 0u; mock_sta_ip[3] = 1u;
    ulr_mode = UNROOM_MODE_HOST;
    ulr_slot = 0u;

    uint8_t cfg[UR_CONFIG], req0[UR_REQUEST], tkt0[UR_TICKET];
    make_cfg(cfg);
    UrClient c0, c1;
    uc_reset(&c0); uc_reset(&c1);
    uint8_t n0[4] = { 1, 2, 3, 4 }, n1[4] = { 5, 6, 7, 8 };
    assert(uc_begin(&c0, cfg, n0, mock_ms, req0) == 1);

    /* Host starts on existing STA IP with ZERO Wi-Fi mode changes! */
    assert(un_lan_room_mode() == UNROOM_MODE_HOST && un_lan_room_active());
    assert(un_lan_room_begin(cfg, req0, tkt0, mock_ms) == 0);
    assert(un_lan_room_busy());
    assert(mock_set_mode_calls == 0);
    assert(ulr_softap_active == 0u);
    assert(uc_ticket(&c0, tkt0, mock_ms) == 1);
    assert(un_lan_room_is_host_endpoint(c0.endpoint));

    /* Verify status text reports LAN HOST READY. */
    uint8_t icon = 0, meta = 0;
    const char *st = ue_lan_status_text(&icon, &meta);
    assert(st && strcmp(st, "LAN HOST\nREADY") == 0);

    /* Remote peer sends UNLP discovery probe over UDP and receives UNLB beacon! */
    int pfd = socket(AF_INET, SOCK_DGRAM, 0);
    assert(pfd >= 0 && ulr_set_nonblock(pfd) == 0);
    uint8_t probe[UR_LAN_PROBE_BYTES];
    ur_core_lan_probe(cfg, 0u, probe);
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    dst.sin_port = htons(ulr_port);
    assert(sendto(pfd, probe, sizeof(probe), 0, (struct sockaddr *)&dst, sizeof(dst)) == (ssize_t)sizeof(probe));
    un_lan_room_tick();
    uint8_t bcn[UR_LAN_BEACON_BYTES];
    ssize_t bgot = recv(pfd, bcn, sizeof(bcn), 0);
    assert(bgot == (ssize_t)UR_LAN_BEACON_BYTES);
    uint8_t hip[4]; uint16_t hport = 0;
    assert(ur_core_lan_parse_beacon(bcn, (size_t)bgot, cfg, 0u, hip, &hport) == 1);
    assert(hip[0] == 127u && hip[3] == 1u && hport == ulr_port);
    close(pfd);

    /* Open a stalled TCP connection (0 bytes sent) alongside a fragmented real peer! */
    int stalled_fd = socket(AF_INET, SOCK_STREAM, 0);
    assert(stalled_fd >= 0);
    assert(connect(stalled_fd, (struct sockaddr *)&dst, sizeof(dst)) == 0);
    un_lan_room_tick(); /* Host accepts stalled_fd into slot 0 without blocking! */

    /* Real peer opens TCP and sends 25-byte UR_OPEN in 5-byte chunks across ticks. */
    uint8_t req1[UR_REQUEST], tkt1[UR_TICKET];
    assert(uc_begin(&c1, cfg, n1, mock_ms, req1) == 1);
    int peer_tcp = socket(AF_INET, SOCK_STREAM, 0);
    assert(peer_tcp >= 0);
    assert(connect(peer_tcp, (struct sockaddr *)&dst, sizeof(dst)) == 0);
    for (unsigned off = 0; off < UR_REQUEST; off += 5u) {
        assert(send(peer_tcp, req1 + off, 5u, 0) == 5);
        un_lan_room_tick(); /* Never blocks even with stalled_fd open! */
    }
    size_t got = 0;
    while (got < UR_TICKET) {
        ssize_t n = recv(peer_tcp, tkt1 + got, UR_TICKET - got, 0);
        assert(n > 0);
        got += (size_t)n;
    }
    close(peer_tcp);
    assert(uc_ticket(&c1, tkt1, mock_ms) == 1);

    /* Advance past 1.5s: host cleanly evicts stalled_fd without hanging. */
    mock_ms += ULR_TCP_ACCEPT_MS + 10u;
    un_lan_room_tick();
    assert(ulr_pending[0].fd < 0 && ulr_pending[1].fd < 0);
    close(stalled_fd);

    /* Full 2-player bind: Player 0 uses ZERO-COPY local TX/RX, Player 1 uses real UDP! */
    int udp1 = socket(AF_INET, SOCK_DGRAM, 0);
    assert(udp1 >= 0 && ulr_set_nonblock(udp1) == 0);
    struct sockaddr_in l1;
    memset(&l1, 0, sizeof(l1));
    l1.sin_family = AF_INET;
    l1.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    l1.sin_port = 0;
    assert(bind(udp1, (struct sockaddr *)&l1, sizeof(l1)) == 0);

    for (unsigned step = 0; step < 30u && (c0.state != UC_READY || c1.state != UC_READY); step++) {
        mock_ms += 17u;
        uint8_t pkt[UV3_PACKET_MAX];
        int n;
        if ((n = uc_next(&c0, mock_ms, pkt)) > 0) {
            un_lan_room_local_tx(pkt, (size_t)n); /* Zero-copy TX! */
        }
        if ((n = uc_next(&c1, mock_ms, pkt)) > 0) {
            assert(sendto(udp1, pkt, (size_t)n, 0, (struct sockaddr *)&dst, sizeof(dst)) == n);
        }
        un_lan_room_tick();
        while ((n = un_lan_room_local_rx(pkt, sizeof(pkt))) > 0) {
            assert(uc_receive(&c0, pkt, (size_t)n, mock_ms) == 1); /* Zero-copy RX! */
        }
        ssize_t rn;
        while ((rn = recv(udp1, pkt, sizeof(pkt), 0)) > 0) {
            assert(uc_receive(&c1, pkt, (size_t)rn, mock_ms) == 1);
        }
    }
    assert(c0.state == UC_READY && c1.state == UC_READY);
    close(udp1);

    /* Rematch fast-path: close match, re-open same cfg -> zero Wi-Fi bounce! */
    un_lan_room_on_close();
    assert(ulr_started == 1u && ulr_state == ULR_ST_HOST_READY);
    uc_reset(&c0);
    uint8_t n2[4] = { 9, 10, 11, 12 };
    assert(uc_begin(&c0, cfg, n2, mock_ms, req0) == 1);
    assert(un_lan_room_begin(cfg, req0, tkt0, mock_ms) == 0);
    assert(mock_set_mode_calls == 0);
    assert(uc_ticket(&c0, tkt0, mock_ms) == 1);
    ulr_stop();
}

static void test_offline_auto_scan_and_wifi_join_and_restore(void) {
    uint8_t cfg[UR_CONFIG], req[UR_REQUEST], tkt[UR_TICKET];
    make_cfg(cfg);
    UrClient c;
    uint8_t nonce[4] = { 0x11, 0x22, 0x33, 0x44 };
    uint8_t icon = 0, meta = 0;

    /* 1. Offline AUTO with NO host SoftAP on air -> scans, then promotes to SoftAP HOST! */
    reset_mocks();
    ulr_port = pick_free_port();
    ulr_mode = UNROOM_MODE_AUTO;
    mock_scan_found = 0;
    uc_reset(&c);
    assert(uc_begin(&c, cfg, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(cfg, req, tkt, mock_ms) == 1); /* async AP_SCAN */
    assert(ulr_state == ULR_ST_AP_SCAN);
    assert(mock_scan_calls == 1);
    assert(strcmp(ue_lan_status_text(&icon, &meta), "LAN: SCANNING\nSOFTAP...") == 0);
    assert(un_lan_room_take_ticket(tkt) == 0);

    mock_ms += ULR_AP_SCAN_MAX_MS + 10u;
    un_lan_room_tick();
    assert(ulr_state == ULR_ST_HOST_READY && ulr_softap_active == 1u);
    assert(mock_wifi_mode == WIFI_MODE_AP);
    assert(strcmp(ue_lan_status_text(&icon, &meta), "LAN SOFTAP\nHOST READY") == 0);
    assert(un_lan_room_take_ticket(tkt) == 1);
    assert(uc_ticket(&c, tkt, mock_ms) == 1);

    /* ulr_stop() restores saved WIFI_MODE_STA and reconnects to home router! */
    int prev_conn = mock_connect_calls;
    ulr_stop();
    assert(mock_wifi_mode == WIFI_MODE_STA);
    assert(mock_wifi_storage == WIFI_STORAGE_FLASH);
    assert(mock_connect_calls == prev_conn + 1);
    assert(ulr_host == NULL && ulr_room == NULL);

    /* 2. Offline AUTO with matching SoftAP on air -> scans, enters WIFI_JOIN, times out cleanly if no DHCP! */
    reset_mocks();
    ulr_port = pick_free_port();
    ulr_mode = UNROOM_MODE_AUTO;
    ur_core_derive_ssid(cfg, 0u, mock_scan_ssid);
    mock_scan_found = 1;
    uc_reset(&c);
    assert(uc_begin(&c, cfg, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(cfg, req, tkt, mock_ms) == 1);
    assert(ulr_state == ULR_ST_AP_SCAN);

    mock_ms += ULR_AP_SCAN_POLL_MS + 10u;
    un_lan_room_tick();
    assert(ulr_state == ULR_ST_WIFI_JOIN);
    assert(strcmp(ue_lan_status_text(&icon, &meta), "LAN: JOINING\nWIFI...") == 0);
    assert(un_lan_room_take_ticket(tkt) == 0);

    /* Simulate DHCP timeout -> clean non-blocking failure with friendly status text. */
    mock_ms += ULR_WIFI_JOIN_MS + 10u;
    un_lan_room_tick();
    assert(ulr_state == ULR_ST_FAILED);
    assert(strcmp(ue_lan_status_text(&icon, &meta), "LAN: NO HOST\nFOUND") == 0);
    assert(un_lan_room_take_ticket(tkt) == -1);
    ulr_stop();
}

static void test_auto_sta_probe_promotes_to_sta_host(void) {
    reset_mocks();
    ulr_port = pick_free_port();
    mock_sta_ip[0] = 127u; mock_sta_ip[1] = 0u; mock_sta_ip[2] = 0u; mock_sta_ip[3] = 1u;
    ulr_mode = UNROOM_MODE_AUTO;

    uint8_t cfg[UR_CONFIG], req[UR_REQUEST], tkt[UR_TICKET];
    make_cfg(cfg);
    UrClient c;
    uc_reset(&c);
    uint8_t nonce[4] = { 0x55, 0x66, 0x77, 0x88 };
    assert(uc_begin(&c, cfg, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(cfg, req, tkt, mock_ms) == 1);
    assert(ulr_state == ULR_ST_STA_PROBE);
    uint8_t icon = 0, meta = 0;
    assert(strcmp(ue_lan_status_text(&icon, &meta), "LAN: FINDING\nHOST...") == 0);

    /* No peer responds to UNLP -> promotes to same-router STA HOST without touching Wi-Fi! */
    for (unsigned i = 0; i < 6u; i++) {
        mock_ms += 120u;
        un_lan_room_tick();
    }
    assert(ulr_state == ULR_ST_HOST_READY && ulr_softap_active == 0u);
    assert(mock_set_mode_calls == 0);
    assert(un_lan_room_take_ticket(tkt) == 1);
    assert(uc_ticket(&c, tkt, mock_ms) == 1);
    ulr_stop();
}

/* AUTO keeps its room for a rematch, but another game searches again and hosts under its own name. */
static void test_auto_switches_game(void) {
    uint8_t a[UR_CONFIG], b[UR_CONFIG], req[UR_REQUEST], tkt[UR_TICKET];
    uint8_t nonce[4] = { 0x21, 0x22, 0x23, 0x24 };
    char name_a[16], name_b[16];
    UrClient c;
    make_cfg(a);
    memcpy(b, a, UR_CONFIG);
    b[0] ^= 1u;
    ur_core_derive_ssid(a, 0u, name_a);
    ur_core_derive_ssid(b, 0u, name_b);
    assert(strcmp(name_a, name_b) != 0);

    /* SoftAP host */
    reset_mocks();
    ulr_port = pick_free_port();
    ulr_slot = 0u;
    ulr_mode = UNROOM_MODE_AUTO;
    uc_reset(&c);
    assert(uc_begin(&c, a, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(a, req, tkt, mock_ms) == 1);
    mock_ms += ULR_AP_SCAN_MAX_MS + 10u;
    un_lan_room_tick();
    assert(ulr_softap_active == 1u && strcmp(ulr_ssid, name_a) == 0);
    un_lan_room_on_close();
    uc_reset(&c);
    assert(uc_begin(&c, a, nonce, mock_ms, req) == 1);
    int modes = mock_set_mode_calls, scans = mock_scan_calls;
    assert(un_lan_room_begin(a, req, tkt, mock_ms) == 0); /* rematch: same room, no Wi-Fi change */
    assert(mock_set_mode_calls == modes && mock_scan_calls == scans);
    un_lan_room_on_close();
    uc_reset(&c);
    assert(uc_begin(&c, b, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(b, req, tkt, mock_ms) == 1);
    assert(ulr_state == ULR_ST_AP_SCAN && mock_scan_calls == scans + 1);
    assert(!ulr_started && !ulr_host && !ulr_softap_active);
    mock_ms += ULR_AP_SCAN_MAX_MS + 10u;
    un_lan_room_tick();
    assert(ulr_softap_active == 1u && strcmp(ulr_ssid, name_b) == 0);
    assert(un_lan_room_take_ticket(tkt) == 1 && uc_ticket(&c, tkt, mock_ms) == 1);
    ulr_stop();
    assert(mock_wifi_mode == WIFI_MODE_STA && mock_wifi_storage == WIFI_STORAGE_FLASH);

    /* Host on the home router: look for the other game's host before hosting it */
    reset_mocks();
    ulr_port = pick_free_port();
    mock_sta_ip[0] = 127u; mock_sta_ip[3] = 1u;
    ulr_mode = UNROOM_MODE_AUTO;
    uc_reset(&c);
    assert(uc_begin(&c, a, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(a, req, tkt, mock_ms) == 1);
    for (unsigned i = 0; i < 6u; i++) { mock_ms += 120u; un_lan_room_tick(); }
    assert(ulr_state == ULR_ST_HOST_READY && !ulr_softap_active);
    un_lan_room_on_close();
    uc_reset(&c);
    assert(uc_begin(&c, b, nonce, mock_ms, req) == 1);
    assert(un_lan_room_begin(b, req, tkt, mock_ms) == 1 && ulr_state == ULR_ST_STA_PROBE);
    for (unsigned i = 0; i < 6u; i++) { mock_ms += 120u; un_lan_room_tick(); }
    assert(ulr_state == ULR_ST_HOST_READY && !ulr_softap_active && mock_set_mode_calls == 0);
    assert(un_lan_room_take_ticket(tkt) == 1 && uc_ticket(&c, tkt, mock_ms) == 1);
    ulr_stop();
}

static void test_endpoint_status_text_hook(void) {
    reset_mocks();
    UnEndpoint ep;
    UrGame g;
    UrClient c;
    ue_reset(&ep); ug_reset(&g); uc_reset(&c);

    /* Online mode (LAN OFF): must still return "OFFLINE". */
    uint8_t req[6] = { 1u, UE_STATUS_TEXT, 24u, 2u, 0u, 0u };
    ue_command(&ep, &g, &c, req, sizeof(req), mock_ms);
    assert(ep.reply_n > 6u && (ep.reply[1] & UE_OK));
    assert(ep.reply_n - 6u == 7u && memcmp(ep.reply + 6, "OFFLINE", 7u) == 0);

    /* LAN STA probe active: must return "LAN: FINDING\nHOST...". */
    ulr_mode = UNROOM_MODE_AUTO;
    ulr_state = ULR_ST_STA_PROBE;
    req[0] = 2u;
    ue_command(&ep, &g, &c, req, sizeof(req), mock_ms);
    assert(ep.reply_n > 6u && (ep.reply[1] & UE_OK));
    assert(ep.reply[2] == UE_ICON_CONNECT);
    assert(memcmp(ep.reply + 6, "LAN: FINDING", 12u) == 0);
    ulr_stop();
}

int main(void) {
    test_discovery_wire_codec();
    test_same_router_sta_host_probe_nonblocking_tcp_and_zerocopy();
    test_offline_auto_scan_and_wifi_join_and_restore();
    test_auto_sta_probe_promotes_to_sta_host();
    test_auto_switches_game();
    test_endpoint_status_text_hook();
    puts("PASS: un_lan_room (STA discovery UNLP/UNLB, non-blocking TCP accept+client, zero-copy host TX/RX, rematch, offline AUTO scan/join/restore, LAN UM_STATUS_TEXT)");
    return 0;
}
