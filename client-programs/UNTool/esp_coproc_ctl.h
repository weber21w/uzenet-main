#ifndef ESP_COPROC_CTL_H
#define ESP_COPROC_CTL_H

#include "uzebox.h"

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
#define ESP_COPROC_SYS_LAN_START        13u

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

u32 EspCoprocFwBuild(void);
u8  EspCoprocSysCtl(u8 op, u8 flags, const void *req, u8 req_len,
                    void *rsp, u8 rsp_cap, u8 *rsp_len);

u8  EspCoprocLinkStatus(u8 *saved, u8 *state);
u8  EspCoprocLinkSave(const char *host, u16 port, u8 is_v6);
u8  EspCoprocLinkStart(void);
u8  EspCoprocCrashGet(EspCoprocCrash *out);
u8  EspCoprocSslInfoGet(EspCoprocSslInfo *out);
u8  EspCoprocBl6Get(u8 *presence, u8 *unos_shell);
u8  EspCoprocBl6SetPresence(u8 show);
u8  EspCoprocBl6SetBootShell(u8 unos);
u8  EspCoprocLanStart(u16 port);

#endif
