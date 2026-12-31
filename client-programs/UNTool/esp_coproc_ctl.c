#include "esp_coproc_ctl.h"
#include "platform_uart.h"
#include "esp_mode.h"
#include <avr/pgmspace.h>
#include <string.h>

/* COPROC_CMD_PING len=8 { baud=0, arena=1024, flags=BORROW_NET|AUTO_BORROW, 0 } + CRC8 0x5E. */
static const u8 kPingOpen[15] PROGMEM = {
    0xA5u, 0x01u, 0x00u, 0x00u, 0x08u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x04u, 0x05u, 0x00u,
    0x5Eu
};
static const u8 kExitCmd[6] PROGMEM = {
    0xA5u, 0xFFu, 0x02u, 0x04u, 0x00u, 0x00u
};

static u8 wait_frame_cb(u8 want_op, u8 *pay, u8 cap, u8 *out_len, u16 max_frames, void (*poll)(void)) {
    u8 hdr[6], hp = 0, plen = 0, got = 0;
    for (u16 f = 0; f < max_frames; f++) {
        s16 c;
        while ((c = EspUartGet()) >= 0) {
            u8 b = (u8)c;
            if (!hp) { if (b == 0xA5u) hdr[hp++] = b; continue; }
            if (hp < 6u) {
                hdr[hp++] = b;
                if (hp == 6u) {
                    if (hdr[5] || hdr[4] > 128u) { hp = 0; continue; }
                    plen = (u8)(hdr[4] + ((hdr[3] & 4u) ? 0u : 1u));
                    got = 0;
                    if (!plen) { if (out_len) *out_len = 0; return hdr[1] == want_op; }
                }
                continue;
            }
            if (got < hdr[4] && got < cap && pay) pay[got] = b;
            if (++got >= plen) {
                if (hdr[1] == want_op) { if (out_len) *out_len = hdr[4]; return 1u; }
                hp = 0;
            }
        }
        if (poll) poll();
        WaitVsync(1);
    }
    return 0u;
}
static u8 wait_frame(u8 want_op, u8 *pay, u8 cap, u8 *out_len, u16 max_frames) {
    return wait_frame_cb(want_op, pay, cap, out_len, max_frames, 0);
}

static void tx_pgm(const u8 *p, u8 n) {
    while (n--) EspUartPut(pgm_read_byte(p++));
}

static u8 __attribute__((noinline)) coproc_open_hdr(u8 cmd, u8 total, u8 has_sub, u8 op, u8 flags) {
    EspUartFlushRx();
    tx_pgm(kPingOpen, sizeof(kPingOpen));
    if (!wait_frame(0x81u, 0, 0, 0, 32u)) return 0u;
    EspUartPut(0xA5u); EspUartPut(cmd); EspUartPut(1u); EspUartPut(4u);
    EspUartPut(total); EspUartPut(0u);
    if (has_sub) { EspUartPut(op); EspUartPut(flags); }
    return 1u;
}

static void __attribute__((noinline)) coproc_close(void) {
    tx_pgm(kExitCmd, sizeof(kExitCmd));
    WaitVsync(2);
    EspUartFlushRx();
    ESP_MODE(ESP_MODE_AT);
}

static void tx_buf(const u8 *p, u8 n) {
    while (n--) EspUartPut(*p++);
}

static u8 __attribute__((noinline)) coproc_finish(u8 op, u8 *rsp, u8 cap, u8 *olen, u16 tmo) {
    u8 rlen = 0;
    u8 ok = wait_frame(0xDAu, rsp, cap, &rlen, tmo);
    coproc_close();
    if (olen) *olen = rlen;
    return ok && rlen >= 2u && rsp[0] == op && rsp[1] == 0u;
}
static u8 __attribute__((noinline)) coproc_xact(u8 cmd, u8 has_sub, u8 op, u8 flags,
                                                const void *req, u8 req_len,
                                                u8 want_rsp, void *rsp, u8 rsp_cap, u8 *out_len) {
    if (!coproc_open_hdr(cmd, (u8)((has_sub ? 2u : 0u) + req_len), has_sub, op, flags)) return 0u;
    tx_buf((const u8 *)req, req_len);

    u16 tmo = (has_sub && op == ESP_COPROC_SYS_LINK_TEST) ? 960u : 80u;
    u8 rlen = 0;
    u8 ok = wait_frame(want_rsp, (u8 *)rsp, rsp_cap, &rlen, tmo);
    if (out_len) *out_len = rlen;
    u8 auto_exit = (u8)(ok && has_sub && rlen >= 2u && ((const u8 *)rsp)[1] == 0u &&
                        op == ESP_COPROC_SYS_LINK_START);
    if (!auto_exit) coproc_close();
    else ESP_MODE(ESP_MODE_UNKNOWN);
    return ok;
}

u32 __attribute__((noinline)) EspCoprocFwBuild(void) {
    u8 rsp[4], rlen = 0;
    if (!coproc_xact(0x56u, 0u, 0u, 0u, 0, 0u, 0xD6u, rsp, 4u, &rlen) || rlen < 4u) return 0;
    return (u32)rsp[0] | ((u32)rsp[1] << 8) | ((u32)rsp[2] << 16) | ((u32)rsp[3] << 24);
}

s16 esp_coproc_tz_min;
char esp_coproc_local_hhmm[6];

static void __attribute__((noinline)) fmt_hhmm(u8 hh, u8 mm, char out[6]) {
    out[0] = (char)('0' + hh / 10u);
    out[1] = (char)('0' + hh % 10u);
    out[2] = ':';
    out[3] = (char)('0' + mm / 10u);
    out[4] = (char)('0' + mm % 10u);
    out[5] = 0;
}

u8 __attribute__((noinline)) EspCoprocClockEx(u8 flags, s16 set_tz_min,
                                              char utc_hhmm[6], s16 *tz_min_out) {
    u8 req[4], rsp[12], rlen = 0;
    if (utc_hhmm) utc_hhmm[0] = 0;
    esp_coproc_local_hhmm[0] = 0;
    req[0] = flags;
    req[1] = 0u;
    req[2] = (u8)((u16)set_tz_min & 0xFFu);
    req[3] = (u8)(((u16)set_tz_min >> 8) & 0xFFu);
    if (!coproc_xact(0x58u, 0u, 0u, 0u, flags ? req : 0, flags ? 4u : 0u,
                     0xD8u, rsp, sizeof(rsp), &rlen) || rlen < sizeof(rsp)) {
        /* Firmware without the binary protocol leaves the request in its AT
         * line buffer. End that line so the next AT command is not spoiled. */
        EspUartPut('\r'); EspUartPut('\n');
        WaitVsync(4);
        EspUartFlushRx();
        return 0u;
    }
    s16 tz = (s16)((u16)rsp[4] | ((u16)rsp[5] << 8));
    if (tz >= -720 && tz <= 840) esp_coproc_tz_min = tz;
    if (tz_min_out) *tz_min_out = esp_coproc_tz_min;
    /* Seconds since 1970 UTC, not the reply's local hour and minute. */
    u32 utc = (u32)rsp[0] | ((u32)rsp[1] << 8) | ((u32)rsp[2] << 16) | ((u32)rsp[3] << 24);
    if (!(rsp[9] & 1u) || utc < 1577836800UL) return 1u; /* not synced, or before 2020 */
    u16 minutes = (u16)((utc / 60u) % 1440u);
    u8 uh = (u8)(minutes / 60u), um = (u8)(minutes % 60u);
    if (utc_hhmm) fmt_hhmm(uh, um, utc_hhmm);
    if (rsp[6] < 24u && rsp[7] < 60u) { uh = rsp[6]; um = rsp[7]; }
    fmt_hhmm(uh, um, esp_coproc_local_hhmm);
    return 1u;
}

u8 __attribute__((noinline)) EspCoprocClock(char utc_hhmm[6]) {
    return EspCoprocClockEx(0u, 0, utc_hhmm, 0);
}

u8 __attribute__((noinline)) EspCoprocClockSetTz(s16 tz_min, char utc_hhmm[6], s16 *applied_out) {
    return EspCoprocClockEx(ESP_COPROC_CLK_SET_TZ, tz_min, utc_hhmm, applied_out);
}

u8 __attribute__((noinline)) EspCoprocSysCtl(u8 op, u8 flags, const void *req, u8 req_len,
                                             void *rsp, u8 rsp_cap, u8 *rsp_len) {
    u8 buf[56], rlen = 0;
    if (rsp_len) *rsp_len = 0;
    if (!coproc_xact(0x5Au, 1u, op, flags, req, req_len, 0xDAu, buf, sizeof(buf), &rlen))
        return 0u;
    if (rlen < 2u || buf[0] != op || buf[1] != 0u) return 0u;
    u8 plen = (u8)(rlen - 2u);
    if (rsp && rsp_cap && plen) {
        u8 copy = plen < rsp_cap ? plen : rsp_cap;
        memcpy(rsp, buf + 2u, copy);
    }
    if (rsp_len) *rsp_len = plen;
    return 1u;
}

u8 EspCoprocLinkStatus(u8 *saved, u8 *state) {
    u8 st[4], len = 0;
    if (!EspCoprocSysCtl(ESP_COPROC_SYS_LINK_STATUS, 0u, 0, 0u, st, sizeof(st), &len) || len < 2u)
        return 0u;
    if (saved) *saved = st[0];
    if (state) *state = st[1];
    return 1u;
}

u8 __attribute__((noinline)) EspCoprocLinkSave(const char *host, u16 port, u8 is_v6) {
    u8 hlen = (u8)strlen(host);
    if (!hlen || hlen > 63u) return 0u;
    if (!coproc_open_hdr(0x5Au, (u8)(12u + hlen), 1u, ESP_COPROC_SYS_LINK_SAVE, 0u)) return 0u;
    u8 h[10] = { is_v6 ? 2u : 1u, 3u, 0u, 1u, (u8)port, (u8)(port >> 8), 0u, 0u, 10u, 0u };
    tx_buf(h, 10u);
    tx_buf((const u8 *)host, hlen);
    u8 rsp[4];
    return coproc_finish(ESP_COPROC_SYS_LINK_SAVE, rsp, sizeof(rsp), 0, 80u);
}

u8 EspCoprocLinkStart(void) {
    return EspCoprocSysCtl(ESP_COPROC_SYS_LINK_START, 0u, 0, 0u, 0, 0u, 0);
}

u8 EspCoprocLinkTest(const char *host, EspCoprocLinkTestRes *out) {
    u8 len = 0, hlen = host ? (u8)strlen(host) : 0u;
    if (!out || hlen > 63u) return 0u;
    return EspCoprocSysCtl(ESP_COPROC_SYS_LINK_TEST, 0u, host, hlen, out, (u8)sizeof(*out), &len) &&
           len >= (u8)sizeof(*out);
}

static u8 __attribute__((noinline)) sys_get(u8 op, u8 flags, void *out, u8 sz) {
    u8 len = 0;
    if (!out) return 0u;
    return EspCoprocSysCtl(op, flags, 0, 0u, out, sz, &len) && len >= sz;
}

u8 __attribute__((noinline)) EspCoprocPkiInfoGet(u8 slot, EspCoprocPkiInfo *out) {
    return sys_get(ESP_COPROC_SYS_PKI_INFO, slot, out, (u8)sizeof(*out));
}

u8 __attribute__((noinline)) EspCoprocSslInfoGet(EspCoprocSslInfo *out) {
    return sys_get(ESP_COPROC_SYS_SSL_INFO, 0u, out, (u8)sizeof(*out));
}

u8 __attribute__((noinline)) EspCoprocWifiInfoGet(EspCoprocWifiInfo *out) {
    return sys_get(ESP_COPROC_SYS_WIFI_INFO, 0u, out, (u8)sizeof(*out));
}

static void copy_field(char *dst, u8 cap, const u8 *rsp, u8 off, u8 flen, u8 olen) {
    if (!dst || !cap) return;
    u8 c = flen < (u8)(cap - 1u) ? flen : (u8)(cap - 1u);
    if ((u8)(off + c) <= olen) memcpy(dst, rsp + off, c);
    else c = 0u;
    dst[c] = 0;
}

u8 __attribute__((noinline)) EspCoprocEnroll(const char *host, const char *req_line,
                                             u8 *srv_status, u8 *pki_ok,
                                             char *name_out, u8 name_cap,
                                             char *rec_out, u8 rec_cap) {
    u8 hlen = (u8)strlen(host), rlen = (u8)strlen(req_line);
    if (!hlen || hlen > 48u || !rlen || rlen > 96u) return 0u;
    if (!coproc_open_hdr(0x5Au, (u8)(4u + hlen + rlen), 1u, ESP_COPROC_SYS_ENROLL, 0u)) return 0u;
    EspUartPut(hlen); EspUartPut(rlen);
    tx_buf((const u8 *)host, hlen);
    tx_buf((const u8 *)req_line, rlen);

    u8 rsp[74], olen = 0;
    if (!coproc_finish(ESP_COPROC_SYS_ENROLL, rsp, sizeof(rsp), &olen, 960u) || olen < 6u) return 0u;
    if (srv_status) *srv_status = rsp[2];
    if (pki_ok) *pki_ok = rsp[3];
    copy_field(name_out, name_cap, rsp, 6u, rsp[4], olen);
    copy_field(rec_out, rec_cap, rsp, (u8)(6u + rsp[4]), rsp[5], olen);
    return 1u;
}

u8 EspCoprocBl6Get(u8 *presence, u8 *unos_shell) {
    u8 bi[34], len = 0;
    if (!EspCoprocSysCtl(ESP_COPROC_SYS_BL6_GET, 0u, 0, 0u, bi, sizeof(bi), &len) || len < 16u)
        return 0u;
    if (presence) *presence = bi[0] ? 1u : 0u;
    if (unos_shell) *unos_shell = (bi[2] && !strncmp_P((const char *)(bi + 8u), PSTR("UNOS.UZE"), 8u)) ? 1u : 0u;
    return 1u;
}

u8 EspCoprocBl6SetPresence(u8 show) {
    return EspCoprocSysCtl(ESP_COPROC_SYS_BL6_SET_PRESENCE, show ? 1u : 0u, 0, 0u, 0, 0u, 0);
}

u8 EspCoprocBl6SetBootShell(u8 unos) {
    char nm[8];
    if (unos) { memcpy_P(nm, PSTR("UNOS.UZE"), 8u); return EspCoprocSysCtl(ESP_COPROC_SYS_BL6_SET_RETURN, 1u, nm, 8u, 0, 0u, 0); }
    return EspCoprocSysCtl(ESP_COPROC_SYS_BL6_SET_RETURN, 0u, 0, 0u, 0, 0u, 0);
}

u8 __attribute__((noinline)) EspCoprocFwOtaUrl(PGM_P url, u8 url_len, u8 flags, u16 max_frames, void (*poll)(void)) {
    if (!url || url_len < 10u || url_len > 235u) return ESP_COPROC_OTA_ST_NO_COPROC;
    if (!coproc_open_hdr(0x57u, (u8)(10u + url_len), 0u, 0u, 0u)) return ESP_COPROC_OTA_ST_NO_COPROC;
    EspUartPut(ESP_COPROC_OTA_OP_FETCH_URL);
    EspUartPut(flags);
    for (u8 i = 0; i < 8u; i++) EspUartPut(0u);
    tx_pgm((const u8 *)url, url_len);
    u8 rsp[12], rlen = 0;
    u8 ok = wait_frame_cb(0xD7u, rsp, sizeof(rsp), &rlen, max_frames, poll);
    if (!ok || rlen < 1u) return ESP_COPROC_OTA_ST_TIMEOUT;
    if (rsp[0] != ESP_COPROC_OTA_ST_OK || (flags & 1u)) coproc_close();
    else ESP_MODE(ESP_MODE_UNKNOWN);
    return rsp[0];
}

u8 __attribute__((noinline)) EspCoprocAppDbgSet(u8 enable, u8 cols, u8 rows, EspCoprocAppDbg *out) {
    u8 req[2] = { cols, rows }, len = 0;
    if (!enable) {
        return EspCoprocSysCtl(ESP_COPROC_SYS_APP_DBG, ESP_COPROC_APP_DBG_DISABLE, 0, 0u, 0, 0u, 0);
    }
    return EspCoprocSysCtl(ESP_COPROC_SYS_APP_DBG, ESP_COPROC_APP_DBG_ENABLE, req, 2u,
                           out, out ? (u8)sizeof(*out) : 0u, &len) &&
           (!out || len >= (u8)sizeof(*out));
}

u8 __attribute__((noinline)) EspCoprocAppDbgPoll(EspCoprocAppDbg *out) {
    u8 len = 0;
    if (!out) return 0u;
    return EspCoprocSysCtl(ESP_COPROC_SYS_APP_DBG, ESP_COPROC_APP_DBG_POLL, 0, 0u,
                           out, (u8)sizeof(*out), &len) && len >= (u8)sizeof(*out);
}

u8 __attribute__((noinline)) EspCoprocAppDbgPushScreen(const u8 *vram_buf, u16 total_bytes) {
    if (!vram_buf || !total_bytes) return 0u;
    EspUartFlushRx();
    tx_pgm(kPingOpen, sizeof(kPingOpen));
    if (!wait_frame(0x81u, 0, 0, 0, 32u)) return 0u;
    u8 seq = 1u, ok = 1u;
    for (u16 off = 0; off < total_bytes; ) {
        u16 rem = (u16)(total_bytes - off);
        u8 chunk = rem > 232u ? 232u : (u8)rem;
        EspUartPut(0xA5u); EspUartPut(0x5Au); EspUartPut(seq++); EspUartPut(4u);
        EspUartPut((u8)(4u + chunk)); EspUartPut(0u);
        EspUartPut(ESP_COPROC_SYS_APP_DBG); EspUartPut(ESP_COPROC_APP_DBG_SCR);
        EspUartPut((u8)(off & 0xFFu)); EspUartPut((u8)(off >> 8));
        tx_buf(vram_buf + off, chunk);
        u8 rsp[4], rlen = 0;
        if (!wait_frame(0xDAu, rsp, sizeof(rsp), &rlen, 40u) || rlen < 2u || rsp[1] != 0u) {
            ok = 0u;
            break;
        }
        off = (u16)(off + chunk);
    }
    coproc_close();
    return ok;
}

u8 EspCoprocAppDbgMsg(const char *msg) {
    u8 len = msg ? (u8)strlen(msg) : 0u;
    if (len > 47u) len = 47u;
    return EspCoprocSysCtl(ESP_COPROC_SYS_APP_DBG, ESP_COPROC_APP_DBG_MSG, msg, len, 0, 0u, 0);
}
