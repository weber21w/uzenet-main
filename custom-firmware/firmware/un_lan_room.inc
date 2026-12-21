/* Opt-in SoftAP local LAN room host/join shortcut (AT+UNROOM=<mode>[,<slot>]).
 * Uses the portable single-room core (un_room_core.c) so ATmega644 games run
 * the exact same UnEndpoint / UrClient code as online play with ~20-60 B of
 * extra 644 code (no Wi-Fi UI, no SSID/PSK formatting, no CWLAP parsing).
 *
 * All Wi-Fi changes use WIFI_STORAGE_RAM so saved home router credentials in
 * flash are never modified. Zero room RAM is allocated when idle. */
#ifdef CONFIG_UN_LAN_ROOM
#include "un_room_core.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static uint8_t     ulr_mode;          /* UNROOM_MODE_* */
static uint8_t     ulr_slot;          /* 0..9 */
static uint8_t     ulr_started;       /* SoftAP / sockets active */
static uint8_t     ulr_wifi_saved;
static wifi_mode_t ulr_saved_wifi_mode;
static UrRoomCore *ulr_room;          /* lazily allocated (~2.5 KiB) in HOST mode */
static int         ulr_tcp_fd = -1;
static int         ulr_udp_fd = -1;
static char        ulr_ssid[16];
static char        ulr_psk[17];

static uint64_t ulr_now_us(void *user) {
    (void)user;
    return (uint64_t)xTaskGetTickCount() * (uint64_t)portTICK_PERIOD_MS * 1000ULL;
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

static void ulr_send_udp(void *user, const ur_core_addr_t *to,
                         const uint8_t *pkt, size_t len) {
    (void)user;
    if (ulr_udp_fd < 0 || !to) return;
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    memcpy(&sa.sin_addr.s_addr, to->ip, 4);
    sa.sin_port = htons(to->port_le);
    (void)sendto(ulr_udp_fd, pkt, len, MSG_DONTWAIT, (struct sockaddr *)&sa, sizeof(sa));
}

static UrRoomCorePlatform ulr_plat(void) {
    UrRoomCorePlatform p = { NULL, ulr_now_us, ulr_rand, ulr_send_udp };
    return p;
}

static void ulr_close_sockets(void) {
    if (ulr_tcp_fd >= 0) { close(ulr_tcp_fd); ulr_tcp_fd = -1; }
    if (ulr_udp_fd >= 0) { close(ulr_udp_fd); ulr_udp_fd = -1; }
}

static void ulr_stop(void) {
    ulr_close_sockets();
    if (ulr_room) {
        UrRoomCorePlatform pl = ulr_plat();
        ur_core_end(ulr_room, &pl);
        ur_core_reset(ulr_room);
        free(ulr_room);
        ulr_room = NULL;
    }
    if (ulr_wifi_saved) {
        (void)esp_wifi_set_storage(WIFI_STORAGE_RAM);
        (void)esp_wifi_set_mode(ulr_saved_wifi_mode);
        ulr_wifi_saved = 0;
    }
    ulr_started = 0;
    ulr_mode = UNROOM_MODE_OFF;
    ulr_ssid[0] = '\0';
    ulr_psk[0] = '\0';
}

static int ulr_set_nonblock(int fd) {
    int fl = fcntl(fd, F_GETFL, 0);
    return (fl >= 0 && fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0) ? 0 : -1;
}

static bool ulr_start_host_ap(const uint8_t cfg[UR_CONFIG]) {
    ur_core_derive_ssid(cfg, ulr_slot, ulr_ssid);
    ur_core_derive_psk(cfg, ulr_slot, ulr_psk);
    if (!ulr_room) {
        ulr_room = (UrRoomCore *)calloc(1, sizeof(*ulr_room));
        if (!ulr_room) return false;
    }
    if (!ulr_wifi_saved) {
        if (esp_wifi_get_mode(&ulr_saved_wifi_mode) == ESP_OK) ulr_wifi_saved = 1;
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
        ulr_stop();
        return false;
    }
    ulr_close_sockets();
    ulr_tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    ulr_udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (ulr_tcp_fd < 0 || ulr_udp_fd < 0) { ulr_stop(); return false; }
    int one = 1;
    setsockopt(ulr_tcp_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    setsockopt(ulr_udp_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = htons(UNROOM_DEFAULT_PORT);
    if (bind(ulr_tcp_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
        listen(ulr_tcp_fd, 4) != 0 ||
        bind(ulr_udp_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
        ulr_set_nonblock(ulr_tcp_fd) != 0 ||
        ulr_set_nonblock(ulr_udp_fd) != 0) {
        ulr_stop();
        return false;
    }
    ulr_started = 1;
    return true;
}

static bool ulr_try_join_sta(const uint8_t cfg[UR_CONFIG]) {
    ur_core_derive_ssid(cfg, ulr_slot, ulr_ssid);
    ur_core_derive_psk(cfg, ulr_slot, ulr_psk);
    if (!ulr_wifi_saved) {
        if (esp_wifi_get_mode(&ulr_saved_wifi_mode) == ESP_OK) ulr_wifi_saved = 1;
    }
    wifi_config_t sta;
    memset(&sta, 0, sizeof(sta));
    strncpy((char *)sta.sta.ssid, ulr_ssid, sizeof(sta.sta.ssid) - 1u);
    strncpy((char *)sta.sta.password, ulr_psk, sizeof(sta.sta.password) - 1u);
    (void)esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_STA, &sta) != ESP_OK ||
        esp_wifi_connect() != ESP_OK) {
        return false;
    }
    ulr_started = 1;
    return true;
}

/* Called when UE_START supplies config[19]; defers SoftAP/scan until known. */
static bool un_lan_room_bind_config(const uint8_t cfg[UR_CONFIG]) {
    if (ulr_mode == UNROOM_MODE_OFF) return false;
    if (ulr_mode == UNROOM_MODE_HOST) return ulr_start_host_ap(cfg);
    if (ulr_mode == UNROOM_MODE_JOIN) return ulr_try_join_sta(cfg);
    if (ulr_mode == UNROOM_MODE_AUTO) {
        if (ulr_try_join_sta(cfg)) return true;
        return ulr_start_host_ap(cfg);
    }
    return false;
}

static uint8_t un_lan_room_mode(void) {
    return ulr_mode;
}

/* In-process host ticket (avoids loopback TCP hop on host ESP8266). */
static int un_lan_room_local_open(const uint8_t req[UR_REQUEST], uint8_t reply[UR_TICKET]) {
    if (!ulr_room) return -1;
    static const uint8_t lo_ip[4] = { 127, 0, 0, 1 };
    UrRoomCorePlatform pl = ulr_plat();
    return ur_core_open(ulr_room, &pl, req, lo_ip, UNROOM_DEFAULT_PORT, reply);
}

/* Fetch 68-byte UNCT ticket from SoftAP host at 192.168.4.1:43810. */
static int un_lan_room_remote_open(const uint8_t req[UR_REQUEST], uint8_t reply[UR_TICKET]) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct timeval tv = { 2, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = inet_addr("192.168.4.1");
    sa.sin_port = htons(UNROOM_DEFAULT_PORT);
    int ok = -1;
    if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) == 0 &&
        send(fd, req, UR_REQUEST, 0) == (ssize_t)UR_REQUEST) {
        size_t got = 0;
        while (got < UR_TICKET) {
            ssize_t n = recv(fd, reply + got, UR_TICKET - got, 0);
            if (n <= 0) break;
            got += (size_t)n;
        }
        if (got == UR_TICKET && reply[5] == 0u) ok = 0;
    }
    close(fd);
    return ok;
}

static int un_lan_room_open(const uint8_t req[UR_REQUEST], uint8_t reply[UR_TICKET]) {
    return ulr_room ? un_lan_room_local_open(req, reply) : un_lan_room_remote_open(req, reply);
}

static void un_lan_room_tick(void) {
    if (!ulr_room || !ulr_started) return;
    UrRoomCorePlatform pl = ulr_plat();
    /* 1. Accept any pending 25-byte UR_OPEN ticket request on TCP 43810 */
    if (ulr_tcp_fd >= 0) {
        struct sockaddr_in cli;
        socklen_t clen = sizeof(cli);
        int cfd = accept(ulr_tcp_fd, (struct sockaddr *)&cli, &clen);
        if (cfd >= 0) {
            uint8_t req[UR_REQUEST], tkt[UR_TICKET];
            ssize_t got = recv(cfd, req, sizeof(req), 0);
            if (got == (ssize_t)sizeof(req)) {
                static const uint8_t ap_ip[4] = { 192, 168, 4, 1 };
                (void)ur_core_open(ulr_room, &pl, req, ap_ip, UNROOM_DEFAULT_PORT, tkt);
                (void)send(cfd, tkt, sizeof(tkt), 0);
            }
            close(cfd);
        }
    }
    /* 2. Pump incoming UNR2 UDP datagrams (bounded budget per worker pass) */
    if (ulr_udp_fd >= 0) {
        uint8_t pkt[UR_PACKET_MAX];
        for (unsigned n = 0; n < 16u; n++) {
            struct sockaddr_in src;
            socklen_t slen = sizeof(src);
            ssize_t got = recvfrom(ulr_udp_fd, pkt, sizeof(pkt), 0,
                                   (struct sockaddr *)&src, &slen);
            if (got <= 0) break;
            ur_core_addr_t addr;
            memcpy(addr.ip, &src.sin_addr.s_addr, 4);
            addr.port_le = ntohs(src.sin_port);
            (void)ur_core_receive(ulr_room, &pl, pkt, (size_t)got, &addr);
        }
    }
    ur_core_tick(ulr_room, &pl);
}

static uint8_t un_query_unroom(uint8_t *cmd_name) {
    (void)cmd_name;
    char buf[48];
    unsigned seats = 0;
    if (ulr_room && ulr_room->used) {
        uint8_t c = ulr_room->claimed;
        seats = (unsigned)((c & 1u) + ((c >> 1) & 1u) + ((c >> 2) & 1u) + ((c >> 3) & 1u));
    }
    int n = snprintf(buf, sizeof(buf), "+UNROOM:%u,%u,%u,%u\r\n",
                     (unsigned)ulr_mode, (unsigned)ulr_slot, seats,
                     (unsigned)UNROOM_DEFAULT_PORT);
    if (n > 0) esp_at_port_write_data((uint8_t *)buf, (size_t)n);
    return ESP_AT_RESULT_CODE_OK;
}

static uint8_t un_setup_unroom(uint8_t para_num) {
    int32_t mode = 0, slot = 0;
    if (!un_ready || para_num < 1 || para_num > 2) return ESP_AT_RESULT_CODE_ERROR;
    if (esp_at_get_para_as_digit(0, &mode) != ESP_AT_PARA_PARSE_RESULT_OK)
        return ESP_AT_RESULT_CODE_ERROR;
    if (para_num >= 2 && esp_at_get_para_as_digit(1, &slot) != ESP_AT_PARA_PARSE_RESULT_OK)
        return ESP_AT_RESULT_CODE_ERROR;
    if (mode < UNROOM_MODE_OFF || mode > UNROOM_MODE_AUTO ||
        slot < 0 || slot > (int32_t)UNROOM_MAX_SLOT)
        return ESP_AT_RESULT_CODE_ERROR;
    if (mode == UNROOM_MODE_OFF) {
        ulr_stop();
        return ESP_AT_RESULT_CODE_OK;
    }
    ulr_stop();
    ulr_mode = (uint8_t)mode;
    ulr_slot = (uint8_t)slot;
    /* Actual SoftAP bring-up / scan is deferred until UE_START supplies config[19]
     * so the 644 sends zero game-ID strings, SSIDs, or passwords. */
    return ESP_AT_RESULT_CODE_OK;
}
#endif
