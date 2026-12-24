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

static u8 wait_frame(u8 want_op, u8 *pay, u8 cap, u8 *out_len, u16 max_frames) {
    u8 hdr[6], hp = 0, plen = 0, got = 0;
    for (u16 f = 0; f < max_frames; f++) {
        s16 c;
        while ((c = EspUartGet()) >= 0) {
            u8 b = (u8)c;
            if (!hp) { if (b == 0xA5u) hdr[hp++] = b; continue; }
            if (hp < 6u) {
                hdr[hp++] = b;
                if (hp == 6u) {
                    if (hdr[5] || hdr[4] > 96u) { hp = 0; continue; }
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
        WaitVsync(1);
    }
    return 0u;
}

static void tx_pgm(const u8 *p, u8 n) {
    while (n--) EspUartPut(pgm_read_byte(p++));
}

/* Unified transaction: open coproc (BORROW_NET), send cmd, read reply, exit unless auto_exit. */
static u8 __attribute__((noinline)) coproc_xact(u8 cmd, u8 has_sub, u8 op, u8 flags,
                                                const void *req, u8 req_len,
                                                u8 want_rsp, void *rsp, u8 rsp_cap, u8 *out_len) {
    EspUartFlushRx();
    tx_pgm(kPingOpen, sizeof(kPingOpen));
    if (!wait_frame(0x81u, 0, 0, 0, 32u)) return 0u;
    u8 total = (u8)((has_sub ? 2u : 0u) + req_len);
    EspUartPut(0xA5u); EspUartPut(cmd); EspUartPut(1u); EspUartPut(4u);
    EspUartPut(total); EspUartPut(0u);
    if (has_sub) { EspUartPut(op); EspUartPut(flags); }
    const u8 *rp = (const u8 *)req;
    for (u8 i = 0; i < req_len; i++) EspUartPut(rp[i]);

    u8 rlen = 0;
    u8 ok = wait_frame(want_rsp, (u8 *)rsp, rsp_cap, &rlen, 80u);
    if (out_len) *out_len = rlen;
    u8 auto_exit = (u8)(ok && has_sub && rlen >= 2u && ((const u8 *)rsp)[1] == 0u &&
                        (op == ESP_COPROC_SYS_LINK_START || op == ESP_COPROC_SYS_LAN_START));
    if (!auto_exit) {
        tx_pgm(kExitCmd, sizeof(kExitCmd));
        WaitVsync(2);
        EspUartFlushRx();
        ESP_MODE(ESP_MODE_AT);
    } else {
        ESP_MODE(ESP_MODE_UNKNOWN);
    }
    return ok;
}

u32 __attribute__((noinline)) EspCoprocFwBuild(void) {
    u8 rsp[4], rlen = 0;
    if (!coproc_xact(0x56u, 0u, 0u, 0u, 0, 0u, 0xD6u, rsp, 4u, &rlen) || rlen < 4u) return 0;
    return (u32)rsp[0] | ((u32)rsp[1] << 8) | ((u32)rsp[2] << 16) | ((u32)rsp[3] << 24);
}

u8 __attribute__((noinline)) EspCoprocSysCtl(u8 op, u8 flags, const void *req, u8 req_len,
                                             void *rsp, u8 rsp_cap, u8 *rsp_len) {
    u8 buf[46], rlen = 0;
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
    u8 pkt[74];
    pkt[0] = is_v6 ? 2u : 1u; pkt[1] = 3u; pkt[2] = 0u; pkt[3] = 1u;
    pkt[4] = (u8)port; pkt[5] = (u8)(port >> 8);
    pkt[6] = 0u; pkt[7] = 0u; pkt[8] = 10u; pkt[9] = 0u;
    memcpy(pkt + 10u, host, hlen);
    return EspCoprocSysCtl(ESP_COPROC_SYS_LINK_SAVE, 0u, pkt, (u8)(10u + hlen), 0, 0u, 0);
}

u8 EspCoprocLinkStart(void) {
    return EspCoprocSysCtl(ESP_COPROC_SYS_LINK_START, 0u, 0, 0u, 0, 0u, 0);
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

u8 EspCoprocLanStart(u16 port) {
    u8 p[2] = { (u8)port, (u8)(port >> 8) };
    return EspCoprocSysCtl(ESP_COPROC_SYS_LAN_START, 0u, p, 2u, 0, 0u, 0);
}
