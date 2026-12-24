/* Binary System / Admin Control (COPROC_CMD_SYS_CTL = 0x5A -> 0xDA).
 * Replaces all legacy AT+UN* custom AT commands while keeping stock ESP-AT untouched.
 * Included in un_esp.inc after all subsystem .inc files (un_saved_link, un_crash,
 * un_boot6, un_lan, un_lan_room, un_diagnostics, un_fault). */
#ifdef CONFIG_UN_COPROC

enum {
    UCP_POST_NONE       = 0,
    UCP_POST_LINK_START = 1,
    UCP_POST_LAN_START  = 2
};

static uint8_t  ucp_post_action = UCP_POST_NONE;
static uint16_t ucp_post_lan_port = 0u;

static void ucp_run_post_exit_action(void) {
    uint8_t act = ucp_post_action;
    uint16_t port = ucp_post_lan_port;
    ucp_post_action = UCP_POST_NONE;
    ucp_post_lan_port = 0u;
#ifdef CONFIG_UN_DEFERRED_LINK
    if (act == UCP_POST_LINK_START) {
        (void)un_link_spawn();
        return;
    }
#endif
#ifdef CONFIG_UN_LAN_TERMINAL
    if (act == UCP_POST_LAN_START) {
        (void)un_lan_start_port(port);
        return;
    }
#else
    (void)port;
#endif
    (void)act;
}

static int ucp_sys_ctl(void *user, const coproc_cmd_sys_ctl_t *cmd,
                       const uint8_t *data, uint16_t data_len,
                       uint8_t *out_status, uint8_t *out_buf,
                       uint16_t out_cap, uint16_t *out_len) {
    (void)user;
    *out_len = 0u;
    *out_status = COPROC_SYS_ST_UNSUPPORTED;

    switch (cmd->op) {
#ifdef CONFIG_UN_DEFERRED_LINK
    case COPROC_SYS_LINK_STATUS: {
        if (out_cap < sizeof(coproc_sys_link_status_t)) {
            *out_status = COPROC_SYS_ST_FAILED;
            return -1;
        }
        coproc_sys_link_status_t st;
        memset(&st, 0, sizeof(st));
        st.saved = un_link_saved ? 1u : 0u;
        st.state = un_link_state;
        if (un_link_saved && unsl_valid(&un_link_rec)) {
            st.kind = un_link_rec.kind;
            st.port = un_link_rec.port;
            st.keepalive = un_link_rec.keepalive;
            strncpy(st.host, un_link_rec.host, sizeof(st.host) - 1u);
        }
        memcpy(out_buf, &st, sizeof(st));
        *out_len = (uint16_t)sizeof(st);
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
    case COPROC_SYS_LINK_START: {
        if (!un_ready || un_session.active ||
            esp_get_free_heap_size() < UN_LINK_START_STACK + 1024u ||
            !un_link_claim()) {
            *out_status = COPROC_SYS_ST_BUSY;
            return -1;
        }
        ucp_post_action = UCP_POST_LINK_START;
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
    case COPROC_SYS_LINK_SAVE: {
        if (data_len <= sizeof(coproc_sys_link_save_t)) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        coproc_sys_link_save_t req;
        memcpy(&req, data, sizeof(req));
        const char *hptr = (const char *)(data + sizeof(req));
        size_t hlen = (size_t)(data_len - sizeof(req));
        while (hlen > 0u && hptr[hlen - 1u] == '\0') hlen--;
        if (!hlen || hlen >= sizeof(un_link_rec.host) ||
            (req.kind != UN_LINK_KIND_SSL && req.kind != UN_LINK_KIND_SSLV6) ||
            req.port == 0u || req.keepalive > 7200u ||
            req.auth > 3u || req.pki > 15u || req.ca > 15u) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        uint16_t reconn = req.reconnect ? req.reconnect : 10u;
        if (reconn > 6000u) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        UnLinkRecord rec;
        memset(&rec, 0, sizeof(rec));
        rec.version = UN_LINK_VERSION;
        rec.kind = req.kind;
        rec.port = req.port;
        rec.keepalive = req.keepalive;
        rec.reconnect = reconn;
        rec.auth = req.auth;
        rec.pki = req.pki;
        rec.ca = req.ca;
        memcpy(rec.host, hptr, hlen);
        memcpy(rec.sni, hptr, hlen);
        memcpy(rec.cn, hptr, hlen);
        if (!un_link_nvs_store(&rec)) {
            *out_status = COPROC_SYS_ST_FAILED;
            return -1;
        }
        memcpy(&un_link_rec, &rec, sizeof(rec));
        un_link_saved = 1u;
#ifdef CONFIG_IDF_TARGET_ESP8266
        un_tls_session_clear();
#endif
        if (un_link_state == UNSL_NONE || un_link_state == UNSL_FAILED)
            un_link_state = UNSL_HELD;
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
    case COPROC_SYS_LINK_DEL: {
        if (!un_link_nvs_erase()) {
            *out_status = COPROC_SYS_ST_FAILED;
            return -1;
        }
        memset(&un_link_rec, 0, sizeof(un_link_rec));
        un_link_saved = 0u;
        un_link_tls_active = 0u;
#ifdef CONFIG_IDF_TARGET_ESP8266
        un_tls_session_clear();
#endif
        if (un_link_state == UNSL_HELD || un_link_state == UNSL_FAILED)
            un_link_state = UNSL_NONE;
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
#ifdef CONFIG_IDF_TARGET_ESP8266
    case COPROC_SYS_CRASH_GET: {
        if (out_cap < sizeof(coproc_sys_crash_t)) {
            *out_status = COPROC_SYS_ST_FAILED;
            return -1;
        }
        coproc_sys_crash_t cr;
        memset(&cr, 0, sizeof(cr));
        bool saved = un_crash_valid();
        cr.reset_reason = (uint8_t)esp_reset_reason();
        cr.valid = saved ? 1u : 0u;
        if (saved) {
            cr.kind = (uint8_t)((un_crash[0] >> 16) & 15u);
            cr.exccause = (uint8_t)((un_crash[0] >> 8) & 255u);
            cr.pc = un_crash[1];
            cr.excvaddr = un_crash[2];
        }
        memcpy(out_buf, &cr, sizeof(cr));
        *out_len = (uint16_t)sizeof(cr);
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
    case COPROC_SYS_CRASH_CLEAR: {
        un_crash[0] = 0u;
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
#endif
#endif /* CONFIG_UN_DEFERRED_LINK */

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
    case COPROC_SYS_SSL_INFO: {
        if (out_cap < sizeof(coproc_sys_ssl_info_t)) {
            *out_status = COPROC_SYS_ST_FAILED;
            return -1;
        }
        coproc_sys_ssl_info_t si;
        memset(&si, 0, sizeof(si));
        taskENTER_CRITICAL();
        __typeof__(un_ssl_timing) t = un_ssl_timing;
        uint8_t cnt = un_ssl_failure_count;
        uint8_t nxt = un_ssl_failure_next;
        struct un_ssl_failure last_f;
        memset(&last_f, 0, sizeof(last_f));
        if (cnt > 0u) {
            uint8_t idx = (uint8_t)((nxt + UN_SSL_FAILURE_SLOTS - 1u) % UN_SSL_FAILURE_SLOTS);
            last_f = un_ssl_failures[idx];
        }
        taskEXIT_CRITICAL();
        si.ip_ms = t.ip;
        si.start_ms = t.start;
        si.dns_ms = t.dns;
        si.tcp_ms = t.tcp;
        si.done_ms = t.done;
        si.attempts = (uint16_t)(t.attempts > 65535u ? 65535u : t.attempts);
        si.failures = (uint16_t)(t.failures > 65535u ? 65535u : t.failures);
        si.stage = t.stage;
        si.result = (int8_t)(t.result < -128 ? -128 : (t.result > 127 ? 127 : t.result));
        si.err_count = cnt;
        if (cnt > 0u) {
            si.last_conn_state = (uint8_t)last_f.connection_state;
            si.last_hs_state = (uint8_t)last_f.handshake_state;
            si.last_esp_err = (int16_t)last_f.esp_error;
            si.last_tls_err = (int16_t)last_f.tls_error;
            si.last_cert_flags = (int16_t)last_f.cert_flags;
            si.last_sys_err = (int16_t)last_f.system_error;
            si.last_min_heap8 = last_f.min_heap8;
        }
        memcpy(out_buf, &si, sizeof(si));
        *out_len = (uint16_t)sizeof(si);
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
#endif

#if defined(CONFIG_UN_BOOT6_HOST) && !defined(UN_NET_HOST_TEST)
    case COPROC_SYS_BL6_GET: {
        if (out_cap < sizeof(coproc_sys_bl6_info_t)) {
            *out_status = COPROC_SYS_ST_FAILED;
            return -1;
        }
        coproc_sys_bl6_info_t bi;
        memset(&bi, 0, sizeof(bi));
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        bi.presence = p.hide_presence ? 0u : 1u;
        bi.lan_push = p.lan_push ? 1u : 0u;
        bi.theme_preset = p.theme_preset;
        bi.custom_fg = p.custom_fg;
        bi.custom_bg = p.custom_bg;
        bi.custom_accent = p.custom_accent;
        if (un_boot6_ram_return[0] != '\0') {
            bi.return_sticky = 0u;
            strncpy(bi.return_rom, un_boot6_ram_return, sizeof(bi.return_rom) - 1u);
        } else {
            bi.return_sticky = p.return_sticky ? 1u : 0u;
            strncpy(bi.return_rom, p.return_rom, sizeof(bi.return_rom) - 1u);
        }
        strncpy(bi.boot_target, un_boot6_ram_boot, sizeof(bi.boot_target) - 1u);
        memcpy(out_buf, &bi, sizeof(bi));
        *out_len = (uint16_t)sizeof(bi);
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
    case COPROC_SYS_BL6_SET_RETURN: {
        char raw[24];
        size_t n = data_len < sizeof(raw) - 1u ? data_len : sizeof(raw) - 1u;
        memcpy(raw, data, n);
        raw[n] = '\0';
        char clean[13];
        if (!un_boot6_sanitize_83(raw, clean)) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        uint8_t sticky = cmd->flags ? 1u : 0u;
        if (clean[0] != '\0' && sticky == 0u) {
            memcpy(un_boot6_ram_return, clean, sizeof(un_boot6_ram_return));
            *out_status = COPROC_SYS_ST_OK;
            return 0;
        }
        un_boot6_ram_return[0] = '\0';
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        if (clean[0] == '\0' && p.return_rom[0] == '\0' && p.return_sticky == 0u) {
            *out_status = COPROC_SYS_ST_OK;
            return 0;
        }
        memcpy(p.return_rom, clean, sizeof(p.return_rom));
        p.return_sticky = (clean[0] != '\0' && sticky != 0u) ? 1u : 0u;
        *out_status = un_boot6_nvs_save_prefs(NULL, &p) ? COPROC_SYS_ST_OK : COPROC_SYS_ST_FAILED;
        return (*out_status == COPROC_SYS_ST_OK) ? 0 : -1;
    }
    case COPROC_SYS_BL6_SET_BOOT: {
        char raw[24];
        size_t n = data_len < sizeof(raw) - 1u ? data_len : sizeof(raw) - 1u;
        memcpy(raw, data, n);
        raw[n] = '\0';
        char clean[24];
        if (!un_boot6_sanitize_target(raw, clean)) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        memcpy(un_boot6_ram_boot, clean, sizeof(un_boot6_ram_boot));
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
    case COPROC_SYS_BL6_SET_PRESENCE: {
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        p.hide_presence = cmd->flags ? 0u : 1u;
        *out_status = un_boot6_nvs_save_prefs(NULL, &p) ? COPROC_SYS_ST_OK : COPROC_SYS_ST_FAILED;
        return (*out_status == COPROC_SYS_ST_OK) ? 0 : -1;
    }
    case COPROC_SYS_BL6_SET_THEME: {
        if (data_len < 3u) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        p.theme_preset = BL6_THEME_CUSTOM;
        p.custom_fg = data[0];
        p.custom_bg = data[1];
        p.custom_accent = data[2];
        *out_status = un_boot6_nvs_save_prefs(NULL, &p) ? COPROC_SYS_ST_OK : COPROC_SYS_ST_FAILED;
        return (*out_status == COPROC_SYS_ST_OK) ? 0 : -1;
    }
    case COPROC_SYS_BL6_SET_PUSH: {
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        p.lan_push = cmd->flags ? 1u : 0u;
        *out_status = un_boot6_nvs_save_prefs(NULL, &p) ? COPROC_SYS_ST_OK : COPROC_SYS_ST_FAILED;
        return (*out_status == COPROC_SYS_ST_OK) ? 0 : -1;
    }
#endif /* CONFIG_UN_BOOT6_HOST */

#ifdef CONFIG_UN_LAN_TERMINAL
    case COPROC_SYS_LAN_START: {
        uint16_t port = LT_PORT;
        if (data_len >= 2u) {
            port = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
        }
        if (port != LT_PORT || !un_ready || ul_fenced || ul_enabled || ul_task ||
            un_session.active || un_boot_owned()) {
            *out_status = (port != LT_PORT) ? COPROC_SYS_ST_BAD_ARG : COPROC_SYS_ST_BUSY;
            return -1;
        }
        ucp_post_lan_port = port;
        ucp_post_action = UCP_POST_LAN_START;
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
#endif

#ifdef CONFIG_UN_LAN_ROOM
    case COPROC_SYS_ROOM_CTL: {
        if (cmd->flags != 0xFFu) {
            uint8_t mode = cmd->flags;
            uint8_t slot = (data_len >= 1u) ? data[0] : 0u;
            if (!un_ready || mode > UNROOM_MODE_AUTO || slot > UNROOM_MAX_SLOT) {
                *out_status = COPROC_SYS_ST_BAD_ARG;
                return -1;
            }
            ulr_stop();
            if (mode != UNROOM_MODE_OFF) {
                ulr_mode = mode;
                ulr_slot = slot;
            }
        }
        if (out_cap >= sizeof(coproc_sys_room_info_t)) {
            coproc_sys_room_info_t ri;
            memset(&ri, 0, sizeof(ri));
            ri.mode = ulr_mode;
            ri.slot = ulr_slot;
            if (ulr_room && ulr_room->used) {
                uint8_t c = ulr_room->claimed;
                ri.seats = (uint8_t)((c & 1u) + ((c >> 1) & 1u) +
                                     ((c >> 2) & 1u) + ((c >> 3) & 1u));
            }
            ri.port = UNROOM_DEFAULT_PORT;
            memcpy(out_buf, &ri, sizeof(ri));
            *out_len = (uint16_t)sizeof(ri);
        }
        *out_status = COPROC_SYS_ST_OK;
        return 0;
    }
#endif

#if defined(CONFIG_UN_RELAY) && defined(CONFIG_UN_FAULT_INJECTION)
    case COPROC_SYS_FAULT_SET: {
        if (data_len < sizeof(coproc_sys_fault_t) || !un_ready || un_session.active) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        coproc_sys_fault_t f;
        memcpy(&f, data, sizeof(f));
        if (f.mask > 15u || f.delay_ms > 2000u) {
            *out_status = COPROC_SYS_ST_BAD_ARG;
            return -1;
        }
        uint8_t p[9];
        un_diag_put32(p, f.seed);
        p[4] = (uint8_t)(f.every & 0xFFu);
        p[5] = (uint8_t)(f.every >> 8);
        p[6] = f.mask;
        p[7] = (uint8_t)(f.delay_ms & 0xFFu);
        p[8] = (uint8_t)(f.delay_ms >> 8);
        uint8_t ok = un_fault_config(p, sizeof(p));
        *out_status = ok ? COPROC_SYS_ST_OK : COPROC_SYS_ST_FAILED;
        return ok ? 0 : -1;
    }
#endif

    default:
        *out_status = COPROC_SYS_ST_UNSUPPORTED;
        return -1;
    }
}
#endif /* CONFIG_UN_COPROC */
