#ifndef ESP_COPROC_CTL_H
#define ESP_COPROC_CTL_H

#include "uzebox.h"
#include <avr/pgmspace.h>

/* Compact binary Coprocessor System/Admin Control client (0xA5 protocol).
 * Replaces all legacy AT+UN* custom AT commands while keeping stock ESP-AT untouched. */
#define ESP_COPROC_SYS_LINK_STATUS      0u
#define ESP_COPROC_SYS_LINK_START       1u
#define ESP_COPROC_SYS_LINK_SAVE        2u
#define ESP_COPROC_SYS_LINK_DEL         3u
#define ESP_COPROC_SYS_CRASH_GET        4u
#define ESP_COPROC_SYS_CRASH_CLEAR      5u
#define ESP_COPROC_SYS_SSL_INFO         6u
#define ESP_COPROC_SYS_BL6_GET          7u
#define ESP_COPROC_SYS_BL6_SET_RETURN   8u
#define ESP_COPROC_SYS_BL6_SET_BOOT     9u
#define ESP_COPROC_SYS_BL6_SET_PRESENCE 10u
#define ESP_COPROC_SYS_BL6_SET_THEME    11u
#define ESP_COPROC_SYS_BL6_SET_PUSH     12u
#define ESP_COPROC_SYS_PKI_INFO         16u
#define ESP_COPROC_SYS_PKI_WRITE        17u
#define ESP_COPROC_SYS_LINK_TEST        18u
#define ESP_COPROC_SYS_ENROLL           19u
#define ESP_COPROC_SYS_WIFI_INFO        20u
#define ESP_COPROC_SYS_WIFI_JOIN        21u
#define ESP_COPROC_SYS_NET_BUF_CTL      22u
#define ESP_COPROC_SYS_APP_DBG          23u

#define ESP_COPROC_APP_DBG_ENABLE       0u
#define ESP_COPROC_APP_DBG_POLL         1u
#define ESP_COPROC_APP_DBG_DISABLE      2u
#define ESP_COPROC_APP_DBG_SCR          3u
#define ESP_COPROC_APP_DBG_MSG          4u

#define ESP_COPROC_OTA_OP_FETCH_URL     4u
#define ESP_COPROC_OTA_ST_OK            0u
#define ESP_COPROC_OTA_ST_UNSUPPORTED   1u
#define ESP_COPROC_OTA_ST_NET_ERR       8u
#define ESP_COPROC_OTA_ST_NO_COPROC     0xFEu
#define ESP_COPROC_OTA_ST_TIMEOUT       0xFFu

typedef struct {
    u8  enabled;
    u8  ip[4];
    u8  scr_req;
    u16 btn;
    u8  key;
} EspCoprocAppDbg;

typedef struct {
    u8  reset_reason;
    u8  kind;       /* 0=none, 1=exception, 2=wdt, 3=esp_restart */
    u8  exccause;
    u8  valid;
    u32 pc;
    u32 excvaddr;
} EspCoprocCrash;

typedef struct {
    u32 ip_ms;
    u32 start_ms;
    u32 dns_ms;
    u32 tcp_ms;
    u32 done_ms;
    u16 attempts;
    u16 failures;
    u8  stage;
    s8  result;
    u8  err_count;
    u8  last_conn_state;
    u8  last_hs_state;
    u8  reserved;
    s16 last_esp_err;
    s16 last_tls_err;
    s16 last_cert_flags;
    s16 last_sys_err;
    u32 last_min_heap8;
} EspCoprocSslInfo;

typedef struct {
    u8  slot;
    u8  present;
    u8  valid_hdr;
    u8  valid_pem;
    u16 image_bytes;
    u16 item_count;
    u32 crc32;
} EspCoprocPkiInfo;

typedef struct {
    u8  stage;      /* 0=ok, 1=no_wifi, 2=bad_pki, 3=tls_fail, 4=ping_fail, 5=rsvp_fail */
    u8  reserved;
    s16 tls_err;
    s16 cert_flags;
    u16 elapsed_ms;
    u32 min_heap;
} EspCoprocLinkTestRes;

typedef struct {
    u8  connected;
    s8  rssi;
    u8  channel;
    u8  ntp_synced;
    u32 ip4;
    u32 gw4;
    u8  mac[6];
    u8  ssid_len;
    u8  reserved;
    char ssid[32];
} EspCoprocWifiInfo;

#define ESP_COPROC_CLK_SET_TZ           2u
#define ESP_COPROC_CLK_RESYNC           4u

extern s16 esp_coproc_tz_min;
extern char esp_coproc_local_hhmm[6];

u32 EspCoprocFwBuild(void);
/* UTC as "HH:MM", or empty while the ESP clock is not set. 0 = no reply. */
u8  EspCoprocClock(char utc_hhmm[6]);
/* Extended clock query / timezone persist (COPROC_CMD_CLOCK = 0x58). */
u8  EspCoprocClockEx(u8 flags, s16 set_tz_min, char utc_hhmm[6], s16 *tz_min_out);
u8  EspCoprocClockSetTz(s16 tz_min, char utc_hhmm[6], s16 *applied_out);
u8  EspCoprocSysCtl(u8 op, u8 flags, const void *req, u8 req_len,
                    void *rsp, u8 rsp_cap, u8 *rsp_len);

u8  EspCoprocLinkStatus(u8 *saved, u8 *state);
u8  EspCoprocLinkSave(const char *host, u16 port, u8 is_v6);
u8  EspCoprocLinkStart(void);
u8  EspCoprocLinkTest(const char *host, EspCoprocLinkTestRes *out);
u8  EspCoprocPkiInfoGet(u8 slot, EspCoprocPkiInfo *out);
u8  EspCoprocSslInfoGet(EspCoprocSslInfo *out);
u8  EspCoprocWifiInfoGet(EspCoprocWifiInfo *out);
u8  EspCoprocEnroll(const char *host, const char *req_line,
                    u8 *srv_status, u8 *pki_ok,
                    char *name_out, u8 name_cap,
                    char *rec_out, u8 rec_cap);
u8  EspCoprocBl6Get(u8 *presence, u8 *unos_shell);
u8  EspCoprocBl6SetPresence(u8 show);
u8  EspCoprocBl6SetBootShell(u8 unos);
u8  EspCoprocFwOtaUrl(PGM_P url, u8 url_len, u8 flags, u16 max_frames, void (*poll)(void));
u8  EspCoprocAppDbgSet(u8 enable, u8 cols, u8 rows, EspCoprocAppDbg *out);
u8  EspCoprocAppDbgPoll(EspCoprocAppDbg *out);
u8  EspCoprocAppDbgPushScreen(const u8 *vram_buf, u16 total_bytes);
u8  EspCoprocAppDbgMsg(const char *msg);

#endif
