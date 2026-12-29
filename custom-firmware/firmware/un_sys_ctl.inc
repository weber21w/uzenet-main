/* Binary System / Admin Control (COPROC_CMD_SYS_CTL = 0x5A -> 0xDA).
 * Replaces all legacy AT+UN* custom AT commands while keeping stock ESP-AT untouched.
 * Included in un_esp.inc after all subsystem .inc files (un_saved_link, un_crash,
 * un_boot6, un_lan_room, un_diagnostics, un_fault). */
#ifdef CONFIG_UN_COPROC

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
#define UN_SYS_CTL_HW 1
#include "esp_spi_flash.h"
#include "esp_crc.h"
#include "esp_tls.h"
#include "esp_wifi.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/pk.h"
#endif

enum {
    UCP_POST_NONE       = 0,
    UCP_POST_LINK_START = 1
};

static uint8_t  ucp_post_action = UCP_POST_NONE;

static void ucp_run_post_exit_action(void) {
    uint8_t act = ucp_post_action;
    ucp_post_action = UCP_POST_NONE;
#ifdef CONFIG_UN_DEFERRED_LINK
    if (act == UCP_POST_LINK_START) { (void)un_link_spawn(); return; }
#endif
    (void)act;
}

#ifdef UN_SYS_CTL_HW

static uint32_t __attribute__((noinline)) ucp_now_ms(void) {
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static uint16_t __attribute__((noinline)) ucp_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t __attribute__((noinline)) ucp_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const esp_partition_t *__attribute__((noinline)) ucp_pki_partition(uint8_t slot) {
    static const char *const kNames[3] = { "client_ca", "client_cert", "client_key" };
    if (slot > 2u) return NULL;
    return esp_at_custom_partition_find((esp_partition_type_t)0x40,
                                        (esp_partition_subtype_t)0xff, kNames[slot]);
}

static int ucp_mbedtls_rng(void *ctx, unsigned char *out, size_t len) {
    (void)ctx;
    esp_fill_random(out, len);
    return 0;
}

static bool __attribute__((noinline)) ucp_flash_erase(uint32_t addr, uint32_t len) {
    uint32_t sectors = (len + 4095u) / 4096u;
    for (uint32_t s = 0; s < sectors; s++) {
        if (spi_flash_erase_sector((addr / 4096u) + s) != ESP_OK) return false;
    }
    return true;
}

static bool __attribute__((noinline)) ucp_flash_write_aligned(uint32_t addr, const uint8_t *src, uint16_t len) {
    uint32_t tmp[16]; /* 64 B aligned chunk buffer (safe on un_worker stack) */
    uint16_t off = 0u;
    while (off < len) {
        uint16_t n = (len - off > sizeof(tmp)) ? (uint16_t)sizeof(tmp) : (uint16_t)(len - off);
        memcpy(tmp, src + off, n);
        if (spi_flash_write(addr + off, tmp, n) != ESP_OK) {
            memset(tmp, 0, sizeof(tmp));
            return false;
        }
        off = (uint16_t)(off + n);
    }
    memset(tmp, 0, sizeof(tmp));
    return true;
}

/* Inspect ESP-AT PKI partition (0=client_ca, 1=client_cert, 2=client_key):
 * verifies 0xF1F1 header, computes IEEE CRC32 via ROM crc32_le, validates PEM
 * in-place with mbedTLS, and optionally extracts item `extract_id`. */
static bool ucp_pki_inspect(uint8_t slot, coproc_sys_pki_info_t *info,
                            int extract_id, uint8_t **pem_out, size_t *pem_len_out) {
    if (info) { memset(info, 0, sizeof(*info)); info->slot = slot; }
    if (pem_out) *pem_out = NULL;
    if (pem_len_out) *pem_len_out = 0u;

    const esp_partition_t *part = ucp_pki_partition(slot);
    if (!part || part->size < 16u || part->size > 16384u) return false;
    if (info) info->present = 1u;

    uint32_t hdr_w[2];
    if (spi_flash_read(part->address, hdr_w, sizeof(hdr_w)) != ESP_OK) return false;
    const uint8_t *hdr = (const uint8_t *)hdr_w;
    if (hdr[0] != 0xF1u || hdr[1] != 0xF1u) return true;
    uint16_t count = ucp_le16(hdr + 2);
    uint32_t body_len = ucp_le32(hdr + 4);
    if (!count || count > 8u || !body_len || (body_len & 3u) || body_len + 8u > part->size)
        return true;

    uint16_t total = (uint16_t)(body_len + 8u);
    uint8_t *img = (uint8_t *)malloc((size_t)total + 1u);
    if (!img) return false;
    if (spi_flash_read(part->address, img, total) != ESP_OK) { free(img); return false; }

    uint32_t crc = crc32_le(0u, img, total);
    uint8_t expect_type = (uint8_t)(slot + 1u);
    uint32_t off = 8u;
    bool hdr_ok = true, pem_ok = true;
    for (uint16_t i = 0; i < count; i++) {
        if (off + 4u > total) { hdr_ok = false; break; }
        uint8_t itype = img[off], iid = img[off + 1u];
        uint16_t plen = ucp_le16(img + off + 2u);
        uint32_t pad  = ((uint32_t)plen + 3u) & ~3u;
        off += 4u;
        if (itype != expect_type || plen < 16u || off + pad > total) { hdr_ok = false; break; }

        uint8_t saved = img[off + plen];
        img[off + plen] = '\0';
        if (slot == 2u) {
            mbedtls_pk_context pk;
            mbedtls_pk_init(&pk);
            if (mbedtls_pk_parse_key(&pk, img + off, (size_t)plen + 1u, NULL, 0,
                                     ucp_mbedtls_rng, NULL) != 0) pem_ok = false;
            mbedtls_pk_free(&pk);
        } else {
            mbedtls_x509_crt crt;
            mbedtls_x509_crt_init(&crt);
            if (mbedtls_x509_crt_parse(&crt, img + off, (size_t)plen + 1u) != 0) pem_ok = false;
            mbedtls_x509_crt_free(&crt);
        }
        if (extract_id >= 0 && (int)iid == extract_id && pem_out && !*pem_out) {
            uint8_t *copy = (uint8_t *)malloc((size_t)plen + 1u);
            if (copy) {
                memcpy(copy, img + off, (size_t)plen + 1u);
                *pem_out = copy;
                if (pem_len_out) *pem_len_out = (size_t)plen + 1u;
            }
        }
        img[off + plen] = saved;
        off += pad;
    }
    if (off != total) hdr_ok = false;

    if (info && hdr_ok) {
        info->valid_hdr = 1u;
        info->valid_pem = pem_ok ? 1u : 0u;
        info->image_bytes = total;
        info->item_count = count;
        info->crc32 = crc;
    }
    memset(img, 0, total);
    free(img);
    return true;
}

static bool __attribute__((noinline)) ucp_pki_flash_verify(uint8_t slot, const uint8_t *src, uint16_t len) {
    const esp_partition_t *part = ucp_pki_partition(slot);
    if (!part || !len || (len & 3u) || len > part->size) return false;
    uint32_t expect = crc32_le(0u, src, len);
    coproc_sys_pki_info_t pi;
    return ucp_flash_erase(part->address, len) &&
           ucp_flash_write_aligned(part->address, src, len) &&
           ucp_pki_inspect(slot, &pi, -1, NULL, NULL) &&
           pi.valid_hdr && pi.valid_pem && pi.crc32 == expect;
}

/* Streaming binary PKI writer state (COPROC_SYS_PKI_WRITE). */
static struct {
    uint8_t  active, slot;
    uint16_t total, written;
    uint32_t base_addr;
} ucp_pki_wr;

static esp_tls_t *ucp_tls_open(const char *host, uint16_t port,
                               const uint8_t *ca, size_t ca_len,
                               const uint8_t *cert, size_t cert_len,
                               const uint8_t *key, size_t key_len,
                               int16_t *ee_out, int16_t *te_out, int16_t *cf_out) {
    esp_tls_t *tls = esp_tls_init();
    if (!tls) return NULL;
    esp_tls_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.cacert_pem_buf = ca;       cfg.cacert_pem_bytes = ca_len;
    cfg.clientcert_pem_buf = cert; cfg.clientcert_pem_bytes = cert_len;
    cfg.clientkey_pem_buf = key;   cfg.clientkey_pem_bytes = key_len;
    cfg.common_name = host;
    cfg.timeout_ms = 12000;
    if (esp_tls_conn_new_sync(host, (int)strlen(host), port, &cfg, tls) == 1) return tls;
    if (tls->error_handle) {
        int te = 0, cf = 0;
        esp_err_t ee = esp_tls_get_and_clear_last_error(tls->error_handle, &te, &cf);
        if (ee_out) *ee_out = (int16_t)ee;
        if (te_out) *te_out = (int16_t)te;
        if (cf_out) *cf_out = (int16_t)cf;
    }
    esp_tls_conn_delete(tls);
    return NULL;
}

/* Unified TLS I/O: wr=1 writes all `len` bytes (returns 0 or -1); wr=0 reads some bytes. */
static int ucp_tls_io(esp_tls_t *tls, uint8_t *buf, size_t len, uint32_t timeout_ms, uint8_t wr) {
    uint32_t start = ucp_now_ms();
    size_t done = 0u;
    for (;;) {
        ssize_t n = wr ? esp_tls_conn_write(tls, buf + done, len - done)
                       : esp_tls_conn_read(tls, buf, len);
        if (n > 0) {
            if (!wr) return (int)n;
            done += (size_t)n;
            if (done >= len) return 0;
            continue;
        }
        if (n == 0) return wr ? -1 : 0;
        if (n == ESP_TLS_ERR_SSL_WANT_READ || n == ESP_TLS_ERR_SSL_WANT_WRITE) {
            if (ucp_now_ms() - start >= timeout_ms) return -1;
            vTaskDelay(1);
            continue;
        }
        return -1;
    }
}

static bool __attribute__((noinline)) ucp_run_job(TaskFunction_t fn, void *job, volatile uint8_t *done) {
    if (xTaskCreate(fn, "un-tls", 4608, job, 4, NULL) != pdPASS) return false;
    while (!*done) vTaskDelay(pdMS_TO_TICKS(10));
    return true;
}

typedef struct {
    char                   host[64];
    uint16_t               port;
    coproc_sys_link_test_t out;
    volatile uint8_t       done;
} ucp_link_test_job_t;

static void ucp_link_test_task(void *arg) {
    ucp_link_test_job_t *job = (ucp_link_test_job_t *)arg;
    uint32_t t0 = ucp_now_ms();
    tcpip_adapter_ip_info_t ip;
    uint8_t *ca = NULL, *cert = NULL, *key = NULL;
    size_t ca_len = 0u, cert_len = 0u, key_len = 0u;
    esp_tls_t *tls = NULL;
    coproc_sys_pki_info_t pi;

    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) != ESP_OK || !ip.ip.addr) {
        job->out.stage = COPROC_LINK_TEST_NO_WIFI;
        goto finish;
    }
    (void)ucp_pki_inspect(0u, &pi, 1, &ca, &ca_len);
    (void)ucp_pki_inspect(1u, &pi, 0, &cert, &cert_len);
    bool cert_ok = cert && pi.valid_pem;
    (void)ucp_pki_inspect(2u, &pi, 0, &key, &key_len);
    if (!ca || !cert_ok || !key || !pi.valid_pem) {
        job->out.stage = COPROC_LINK_TEST_BAD_PKI;
        goto cleanup;
    }
    int16_t ee = 0;
    tls = ucp_tls_open(job->host, job->port, ca, ca_len, cert, cert_len, key, key_len,
                       &ee, &job->out.tls_err, &job->out.cert_flags);
    if (!tls) { job->out.stage = COPROC_LINK_TEST_TLS_FAIL; goto cleanup; }

    /* 1. Raw link ping 0x37 -> expect 0x38 */
    uint8_t ping = 0x37u, b = 0u;
    job->out.stage = COPROC_LINK_TEST_PING_FAIL;
    if (ucp_tls_io(tls, &ping, 1u, 3000u, 1u) != 0) goto cleanup;
    uint32_t tw = ucp_now_ms();
    bool got = false;
    while (ucp_now_ms() - tw < 4000u) {
        int n = ucp_tls_io(tls, &b, 1u, 1000u, 0u);
        if (n < 0) break;
        if (n == 1 && b == 0x38u) { got = true; break; }
    }
    if (!got) goto cleanup;

    /* 2. Cert-only Room probe UNTOOL00 -> expect 10-byte 0x36 RSVP */
    static const uint8_t kProbe[14] = {
        0x20u,'U','N','T','O','O','L','0','0', 0x26u,0x00u,0x00u, 0x35u,0x00u
    };
    job->out.stage = COPROC_LINK_TEST_RSVP_FAIL;
    if (ucp_tls_io(tls, (uint8_t *)kProbe, sizeof(kProbe), 3000u, 1u) != 0) goto cleanup;
    uint8_t left = 10u, tmp[16];
    tw = ucp_now_ms();
    while (left && ucp_now_ms() - tw < 5000u) {
        int n = ucp_tls_io(tls, tmp, sizeof(tmp), 1000u, 0u);
        if (n <= 0) break;
        for (int i = 0; i < n && left; i++) {
            if (left == 10u && tmp[i] != 0x36u) continue;
            left--;
        }
    }
    if (!left) job->out.stage = COPROC_LINK_TEST_OK;

cleanup:
    if (tls) esp_tls_conn_delete(tls);
    if (key) { memset(key, 0, key_len); free(key); }
    if (cert) { memset(cert, 0, cert_len); free(cert); }
    if (ca) free(ca);
finish:
    {
        uint32_t dt = ucp_now_ms() - t0;
        job->out.elapsed_ms = (uint16_t)(dt > 65535u ? 65535u : dt);
        job->out.min_heap = esp_get_free_heap_size();
#if defined(CONFIG_UN_BOOT6_HOST)
        if (job->out.stage != COPROC_LINK_TEST_OK) {
            char lmsg[64];
            int16_t t = job->out.tls_err;
            snprintf(lmsg, sizeof(lmsg), "LT fail st=%u t=%s%04X cf=%04X h=%luK",
                     (unsigned)job->out.stage, t < 0 ? "-" : "",
                     (unsigned)(uint16_t)(t < 0 ? -t : t),
                     (unsigned)((uint16_t)job->out.cert_flags),
                     (unsigned long)(job->out.min_heap / 1024u));
            un_boot6_log_append(lmsg);
        }
#endif
    }
    job->done = 1u;
    vTaskDelete(NULL);
}

typedef struct {
    char             host[64];
    char             req[160];
    uint8_t          flags;
    uint8_t          rsp[120];
    uint16_t         rsp_len;
    volatile uint8_t done;
} ucp_enroll_job_t;

static void ucp_enroll_err(ucp_enroll_job_t *job, coproc_sys_enroll_rsp_t *hdr,
                           uint8_t st, const char *msg) {
    hdr->server_status = st;
    if (!msg || !msg[0]) return;
    size_t n = strlen(msg);
    if (n > 64u) n = 64u;
    hdr->name_len = (uint8_t)n;
    memcpy(job->rsp + sizeof(*hdr), msg, n);
#if defined(CONFIG_UN_BOOT6_HOST)
    un_boot6_log_append(msg);
#endif
}

static void ucp_enroll_task(void *arg) {
    ucp_enroll_job_t *job = (ucp_enroll_job_t *)arg;
    coproc_sys_enroll_rsp_t hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.server_status = 0xFEu;

    uint8_t *ca = NULL, *buf = NULL;
    size_t ca_len = 0u, got = 0u, expected = 0u;
    esp_tls_t *tls = NULL;
    char diag[68];
    int16_t ee = 0, te = 0, cf = 0;

    (void)ucp_pki_inspect(0u, NULL, 0, &ca, &ca_len);
    if (!ca) {
        ucp_enroll_err(job, &hdr, 0xFFu, "CA missing in client_ca");
        goto done;
    }

    uint16_t p0 = (job->flags & 1u) ? 34569u : 34568u;
    tls = ucp_tls_open(job->host, p0, ca, ca_len, NULL, 0u, NULL, 0u, &ee, &te, &cf);
    if (!tls && !(job->flags & 1u)) {
        int16_t ee2 = 0, te2 = 0, cf2 = 0;
        tls = ucp_tls_open(job->host, 34569u, ca, ca_len, NULL, 0u, NULL, 0u, &ee2, &te2, &cf2);
        if (!tls && !te && te2) { ee = ee2; te = te2; cf = cf2; }
    }
    free(ca);
    if (!tls) {
        snprintf(diag, sizeof(diag), "TLS :%u E=%04X T=%s%04X CF=%04X NTP=%u H=%luK",
                 (unsigned)p0, (unsigned)((uint16_t)ee), te < 0 ? "-" : "",
                 (unsigned)(uint16_t)(te < 0 ? -te : te),
                 (unsigned)((uint16_t)cf), ucp_ntp_utc ? 1u : 0u,
                 (unsigned long)(esp_get_free_heap_size() / 1024u));
        ucp_enroll_err(job, &hdr, 0xFEu, diag);
        goto done;
    }

    uint8_t nl = '\n';
    if (ucp_tls_io(tls, (uint8_t *)job->req, strlen(job->req), 4000u, 1u) != 0 ||
        ucp_tls_io(tls, &nl, 1u, 2000u, 1u) != 0) {
        ucp_enroll_err(job, &hdr, 0xFEu, "Enroll request send failed");
        goto done;
    }

    buf = (uint8_t *)malloc(4608u);
    if (!buf) {
        snprintf(diag, sizeof(diag), "Enroll OOM H=%luK",
                 (unsigned long)(esp_get_free_heap_size() / 1024u));
        ucp_enroll_err(job, &hdr, 0xFEu, diag);
        goto done;
    }
    uint32_t t0 = ucp_now_ms();
    while (got < 4608u && ucp_now_ms() - t0 < 12000u) {
        size_t want = expected ? (expected - got) : (4608u - got);
        if (!want) break;
        int n = ucp_tls_io(tls, buf + got, want, 3000u, 0u);
        if (n <= 0) break;
        got += (size_t)n;
        if (!expected && got >= 10u) {
            if (memcmp(buf, "UZE2", 4u) != 0 || buf[4] != 2u) { got = 0u; break; }
            expected = 10u + (size_t)buf[6] + (size_t)buf[7] + (size_t)ucp_le16(buf + 8);
            if (expected > 4608u) { got = 0u; break; }
        }
        if (expected && got >= expected) break;
    }
    esp_tls_conn_delete(tls);
    tls = NULL;
    if (!expected || got < expected) {
        snprintf(diag, sizeof(diag), "Enroll reply %u/%u", (unsigned)got, (unsigned)expected);
        ucp_enroll_err(job, &hdr, 0xFEu, diag);
        goto done;
    }

    uint8_t st = buf[5], nlen = buf[6], reclen = buf[7];
    uint16_t clen = ucp_le16(buf + 8);
    hdr.server_status = st;
    if (st != 0u) {
        hdr.name_len = nlen > 80u ? 80u : nlen;
        memcpy(job->rsp + sizeof(hdr), buf + 10u, hdr.name_len);
        goto done;
    }

    const uint8_t *uzp = buf + 10u + nlen + reclen;
    bool cert_ok = false, key_ok = false;
    if (clen >= 32u && memcmp(uzp, "UZP2", 4u) == 0) {
        uint16_t csz = ucp_le16(uzp + 4), ksz = ucp_le16(uzp + 6);
        if (csz && ksz && (uint32_t)8u + csz + ksz == clen) {
            for (unsigned a = 0; a < 2u && !(cert_ok && key_ok); a++) {
                cert_ok = ucp_pki_flash_verify(1u, uzp + 8u, csz);
                key_ok = cert_ok && ucp_pki_flash_verify(2u, uzp + 8u + csz, ksz);
            }
        } else {
            snprintf(diag, sizeof(diag), "Bad UZP2 len=%u", (unsigned)clen);
            ucp_enroll_err(job, &hdr, 0xFFu, diag);
            goto done;
        }
    } else {
        snprintf(diag, sizeof(diag), "Bad UZP2 hdr=%u", (unsigned)clen);
        ucp_enroll_err(job, &hdr, 0xFFu, diag);
        goto done;
    }
    if (!cert_ok || !key_ok) {
        ucp_enroll_err(job, &hdr, 0xFFu, cert_ok ? "PKI flash/verify fail: key"
                                                 : "PKI flash/verify fail: cert");
        goto done;
    }
    hdr.pki_verified = 1u;
    hdr.name_len = nlen > 24u ? 24u : nlen;
    hdr.recovery_len = reclen > 40u ? 40u : reclen;
    memcpy(job->rsp + sizeof(hdr), buf + 10u, hdr.name_len);
    memcpy(job->rsp + sizeof(hdr) + hdr.name_len, buf + 10u + nlen, hdr.recovery_len);

done:
    if (tls) esp_tls_conn_delete(tls);
    if (buf) { memset(buf, 0, 4608u); free(buf); }
    memcpy(job->rsp, &hdr, sizeof(hdr));
    job->rsp_len = (uint16_t)(sizeof(hdr) + hdr.name_len + hdr.recovery_len);
    job->done = 1u;
    vTaskDelete(NULL);
}

#endif /* UN_SYS_CTL_HW */

static int __attribute__((noinline)) ucp_reply(uint8_t *out_status, uint8_t *out_buf, uint16_t out_cap,
                                               uint16_t *out_len, const void *src, uint16_t len) {
    if (out_cap < len) { *out_status = COPROC_SYS_ST_FAILED; return -1; }
    memcpy(out_buf, src, len);
    *out_len = len;
    *out_status = COPROC_SYS_ST_OK;
    return 0;
}

static int ucp_sys_ctl(void *user, const coproc_cmd_sys_ctl_t *cmd,
                       const uint8_t *data, uint16_t data_len,
                       uint8_t *out_status, uint8_t *out_buf,
                       uint16_t out_cap, uint16_t *out_len) {
    (void)user;
    *out_len = 0u;
    uint8_t st = COPROC_SYS_ST_OK;

    switch (cmd->op) {
#ifdef CONFIG_UN_DEFERRED_LINK
    case COPROC_SYS_LINK_STATUS: {
        coproc_sys_link_status_t s;
        memset(&s, 0, sizeof(s));
        s.saved = un_link_saved ? 1u : 0u;
        s.state = un_link_state;
        if (un_link_saved && unsl_valid(&un_link_rec)) {
            s.kind = un_link_rec.kind;
            s.port = un_link_rec.port;
            s.keepalive = un_link_rec.keepalive;
            strncpy(s.host, un_link_rec.host, sizeof(s.host) - 1u);
        }
        return ucp_reply(out_status, out_buf, out_cap, out_len, &s, sizeof(s));
    }
    case COPROC_SYS_LINK_START:
        if (!un_ready || un_session.active ||
            esp_get_free_heap_size() < UN_LINK_START_STACK + 1024u || !un_link_claim()) {
            st = COPROC_SYS_ST_BUSY;
        } else {
            ucp_post_action = UCP_POST_LINK_START;
        }
        break;
    case COPROC_SYS_LINK_SAVE: {
        if (data_len <= sizeof(coproc_sys_link_save_t)) { st = COPROC_SYS_ST_BAD_ARG; break; }
        coproc_sys_link_save_t req;
        memcpy(&req, data, sizeof(req));
        const char *hptr = (const char *)(data + sizeof(req));
        size_t hlen = (size_t)(data_len - sizeof(req));
        while (hlen > 0u && hptr[hlen - 1u] == '\0') hlen--;
        uint16_t reconn = req.reconnect ? req.reconnect : 10u;
        if (!hlen || hlen >= sizeof(un_link_rec.host) ||
            (req.kind != UN_LINK_KIND_SSL && req.kind != UN_LINK_KIND_SSLV6) ||
            !req.port || req.keepalive > 7200u || req.auth > 3u ||
            req.pki > 15u || req.ca > 15u || reconn > 6000u) {
            st = COPROC_SYS_ST_BAD_ARG;
            break;
        }
        UnLinkRecord rec;
        memset(&rec, 0, sizeof(rec));
        rec.version = UN_LINK_VERSION; rec.kind = req.kind; rec.port = req.port;
        rec.keepalive = req.keepalive; rec.reconnect = reconn;
        rec.auth = req.auth; rec.pki = req.pki; rec.ca = req.ca;
        memcpy(rec.host, hptr, hlen);
        memcpy(rec.sni, hptr, hlen);
        memcpy(rec.cn, hptr, hlen);
        if (!un_link_nvs_store(&rec)) { st = COPROC_SYS_ST_FAILED; break; }
        un_link_rec = rec;
        un_link_saved = 1u;
#ifdef CONFIG_IDF_TARGET_ESP8266
        un_tls_session_clear();
#endif
        if (un_link_state == UNSL_NONE || un_link_state == UNSL_FAILED) un_link_state = UNSL_HELD;
        break;
    }
    case COPROC_SYS_LINK_DEL:
        if (!un_link_nvs_erase()) { st = COPROC_SYS_ST_FAILED; break; }
        memset(&un_link_rec, 0, sizeof(un_link_rec));
        un_link_saved = 0u;
        un_link_tls_active = 0u;
#ifdef CONFIG_IDF_TARGET_ESP8266
        un_tls_session_clear();
#endif
        if (un_link_state == UNSL_HELD || un_link_state == UNSL_FAILED) un_link_state = UNSL_NONE;
        break;
#ifdef CONFIG_IDF_TARGET_ESP8266
    case COPROC_SYS_CRASH_GET: {
        coproc_sys_crash_t cr;
        memset(&cr, 0, sizeof(cr));
        cr.reset_reason = (uint8_t)esp_reset_reason();
        if (un_crash_valid()) {
            cr.valid = 1u;
            cr.kind = (uint8_t)((un_crash[0] >> 16) & 15u);
            cr.exccause = (uint8_t)((un_crash[0] >> 8) & 255u);
            cr.pc = un_crash[1];
            cr.excvaddr = un_crash[2];
        }
        return ucp_reply(out_status, out_buf, out_cap, out_len, &cr, sizeof(cr));
    }
    case COPROC_SYS_CRASH_CLEAR:
        un_crash[0] = 0u;
        break;
#endif
#endif /* CONFIG_UN_DEFERRED_LINK */

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
    case COPROC_SYS_SSL_INFO: {
        coproc_sys_ssl_info_t si;
        memset(&si, 0, sizeof(si));
        struct un_ssl_failure last_f;
        memset(&last_f, 0, sizeof(last_f));
        taskENTER_CRITICAL();
        __typeof__(un_ssl_timing) t = un_ssl_timing;
        uint8_t cnt = un_ssl_failure_count;
        if (cnt > 0u) last_f = un_ssl_failures[(un_ssl_failure_next + UN_SSL_FAILURE_SLOTS - 1u) % UN_SSL_FAILURE_SLOTS];
        taskEXIT_CRITICAL();
        si.ip_ms = t.ip; si.start_ms = t.start; si.dns_ms = t.dns; si.tcp_ms = t.tcp; si.done_ms = t.done;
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
        return ucp_reply(out_status, out_buf, out_cap, out_len, &si, sizeof(si));
    }
#endif

#if defined(CONFIG_UN_BOOT6_HOST) && !defined(UN_NET_HOST_TEST)
    case COPROC_SYS_BL6_GET: {
        coproc_sys_bl6_info_t bi;
        memset(&bi, 0, sizeof(bi));
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        bi.presence = p.hide_presence ? 0u : 1u;
        bi.lan_push = p.lan_push ? 1u : 0u;
        bi.theme_preset = p.theme_preset;
        bi.custom_fg = p.custom_fg; bi.custom_bg = p.custom_bg; bi.custom_accent = p.custom_accent;
        if (un_boot6_ram_return[0]) {
            strncpy(bi.return_rom, un_boot6_ram_return, sizeof(bi.return_rom) - 1u);
        } else {
            bi.return_sticky = p.return_sticky ? 1u : 0u;
            strncpy(bi.return_rom, p.return_rom, sizeof(bi.return_rom) - 1u);
        }
        strncpy(bi.boot_target, un_boot6_ram_boot, sizeof(bi.boot_target) - 1u);
        return ucp_reply(out_status, out_buf, out_cap, out_len, &bi, sizeof(bi));
    }
    case COPROC_SYS_BL6_SET_RETURN:
    case COPROC_SYS_BL6_SET_BOOT: {
        char raw[24], clean[24];
        size_t n = data_len < sizeof(raw) - 1u ? data_len : sizeof(raw) - 1u;
        memcpy(raw, data, n); raw[n] = '\0';
        if (cmd->op == COPROC_SYS_BL6_SET_BOOT) {
            if (!un_boot6_sanitize_target(raw, clean)) { st = COPROC_SYS_ST_BAD_ARG; break; }
            memcpy(un_boot6_ram_boot, clean, sizeof(un_boot6_ram_boot));
            break;
        }
        if (!un_boot6_sanitize_83(raw, clean)) { st = COPROC_SYS_ST_BAD_ARG; break; }
        if (clean[0] && !cmd->flags) {
            memcpy(un_boot6_ram_return, clean, sizeof(un_boot6_ram_return));
            break;
        }
        un_boot6_ram_return[0] = '\0';
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        if (clean[0] || p.return_rom[0] || p.return_sticky) {
            memcpy(p.return_rom, clean, sizeof(p.return_rom));
            p.return_sticky = (clean[0] && cmd->flags) ? 1u : 0u;
            if (!un_boot6_nvs_save_prefs(NULL, &p)) st = COPROC_SYS_ST_FAILED;
        }
        break;
    }
    case COPROC_SYS_BL6_SET_PRESENCE:
    case COPROC_SYS_BL6_SET_THEME:
    case COPROC_SYS_BL6_SET_PUSH: {
        if (cmd->op == COPROC_SYS_BL6_SET_THEME && data_len < 3u) { st = COPROC_SYS_ST_BAD_ARG; break; }
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        if (cmd->op == COPROC_SYS_BL6_SET_PRESENCE) p.hide_presence = cmd->flags ? 0u : 1u;
        else if (cmd->op == COPROC_SYS_BL6_SET_PUSH) p.lan_push = cmd->flags ? 1u : 0u;
        else { p.theme_preset = BL6_THEME_CUSTOM; p.custom_fg = data[0]; p.custom_bg = data[1]; p.custom_accent = data[2]; }
        if (!un_boot6_nvs_save_prefs(NULL, &p)) st = COPROC_SYS_ST_FAILED;
        break;
    }
#endif

    case COPROC_SYS_APP_DBG: {
#if defined(CONFIG_UN_BOOT6_HOST) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
        uint8_t sub = cmd->flags;
        if (sub == COPROC_APP_DBG_ENABLE) {
            uint8_t cols = data_len >= 1u ? data[0] : 0u;
            uint8_t rows = data_len >= 2u ? data[1] : 0u;
            un_app_dbg_set(true, cols, rows);
            coproc_sys_app_dbg_t info;
            un_app_dbg_fill_info(&info, false);
            return ucp_reply(out_status, out_buf, out_cap, out_len, &info, sizeof(info));
        } else if (sub == COPROC_APP_DBG_POLL) {
            coproc_sys_app_dbg_t info;
            un_app_dbg_fill_info(&info, true);
            return ucp_reply(out_status, out_buf, out_cap, out_len, &info, sizeof(info));
        } else if (sub == COPROC_APP_DBG_DISABLE) {
            un_app_dbg_set(false, 0u, 0u);
        } else if (sub == COPROC_APP_DBG_SCR) {
            if (data_len < 3u) { st = COPROC_SYS_ST_BAD_ARG; break; }
            uint16_t off = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
            if (!un_app_dbg_scr_chunk(off, data + 2u, (uint16_t)(data_len - 2u))) {
                st = COPROC_SYS_ST_FAILED;
            }
        } else if (sub == COPROC_APP_DBG_MSG) {
            un_app_dbg_set_msg((const char *)data, data_len);
        } else {
            st = COPROC_SYS_ST_BAD_ARG;
        }
#else
        st = COPROC_SYS_ST_UNSUPPORTED;
#endif
        break;
    }

#ifdef CONFIG_UN_LAN_ROOM
    case COPROC_SYS_ROOM_CTL: {
        if (cmd->flags != 0xFFu) {
            uint8_t mode = cmd->flags, slot = data_len >= 1u ? data[0] : 0u;
            if (!un_ready || mode > UNROOM_MODE_AUTO || slot > UNROOM_MAX_SLOT) {
                st = COPROC_SYS_ST_BAD_ARG; break;
            }
            ulr_stop();
            if (mode != UNROOM_MODE_OFF) { ulr_mode = mode; ulr_slot = slot; }
        }
        coproc_sys_room_info_t ri;
        memset(&ri, 0, sizeof(ri));
        ri.mode = ulr_mode; ri.slot = ulr_slot; ri.port = UNROOM_DEFAULT_PORT;
        if (ulr_room && ulr_room->used) {
            uint8_t c = ulr_room->claimed;
            ri.seats = (uint8_t)((c & 1u) + ((c >> 1) & 1u) + ((c >> 2) & 1u) + ((c >> 3) & 1u));
        }
        if (out_cap >= sizeof(ri)) return ucp_reply(out_status, out_buf, out_cap, out_len, &ri, sizeof(ri));
        break;
    }
#endif

#if defined(CONFIG_UN_RELAY) && defined(CONFIG_UN_FAULT_INJECTION)
    case COPROC_SYS_FAULT_SET: {
        if (data_len < sizeof(coproc_sys_fault_t) || !un_ready || un_session.active) {
            st = COPROC_SYS_ST_BAD_ARG; break;
        }
        coproc_sys_fault_t f;
        memcpy(&f, data, sizeof(f));
        if (f.mask > 15u || f.delay_ms > 2000u) { st = COPROC_SYS_ST_BAD_ARG; break; }
        uint8_t p[9];
        un_diag_put32(p, f.seed);
        p[4] = (uint8_t)f.every; p[5] = (uint8_t)(f.every >> 8);
        p[6] = f.mask;
        p[7] = (uint8_t)f.delay_ms; p[8] = (uint8_t)(f.delay_ms >> 8);
        if (!un_fault_config(p, sizeof(p))) st = COPROC_SYS_ST_FAILED;
        break;
    }
#endif

#ifdef UN_SYS_CTL_HW
    case COPROC_SYS_PKI_INFO: {
        coproc_sys_pki_info_t pi;
        if (cmd->flags > 2u) { st = COPROC_SYS_ST_BAD_ARG; break; }
        if (!ucp_pki_inspect(cmd->flags, &pi, -1, NULL, NULL)) { st = COPROC_SYS_ST_FAILED; break; }
        return ucp_reply(out_status, out_buf, out_cap, out_len, &pi, sizeof(pi));
    }
    case COPROC_SYS_PKI_WRITE: {
        uint8_t slot = (uint8_t)(cmd->flags & 3u), sub = (uint8_t)((cmd->flags >> 4) & 3u);
        const esp_partition_t *part = ucp_pki_partition(slot);
        if (!part) { st = COPROC_SYS_ST_BAD_ARG; break; }
        if (sub == 0u) {
            uint16_t total = data_len >= 2u ? ucp_le16(data) : 0u;
            if (!total || (total & 3u) || total > part->size) { st = COPROC_SYS_ST_BAD_ARG; break; }
            ucp_pki_wr.active = 0u;
            if (!ucp_flash_erase(part->address, total)) { st = COPROC_SYS_ST_FAILED; break; }
            ucp_pki_wr.active = 1u; ucp_pki_wr.slot = slot; ucp_pki_wr.total = total;
            ucp_pki_wr.written = 0u; ucp_pki_wr.base_addr = part->address;
        } else if (sub == 1u) {
            if (!ucp_pki_wr.active || ucp_pki_wr.slot != slot || data_len <= 2u) { st = COPROC_SYS_ST_BAD_ARG; break; }
            uint16_t off = ucp_le16(data), clen = (uint16_t)(data_len - 2u);
            if ((off & 3u) || (clen & 3u) || (uint32_t)off + clen > ucp_pki_wr.total || clen > 256u) {
                st = COPROC_SYS_ST_BAD_ARG; break;
            }
            if (!ucp_flash_write_aligned(ucp_pki_wr.base_addr + off, data + 2u, clen)) {
                st = COPROC_SYS_ST_FAILED; break;
            }
            if ((uint16_t)(off + clen) > ucp_pki_wr.written) ucp_pki_wr.written = (uint16_t)(off + clen);
        } else if (sub == 2u) {
            ucp_pki_wr.active = 0u;
            coproc_sys_pki_info_t pi;
            if (!ucp_pki_inspect(slot, &pi, -1, NULL, NULL)) { st = COPROC_SYS_ST_FAILED; break; }
            uint32_t expect = data_len >= 4u ? ucp_le32(data) : 0u;
            if (out_cap >= sizeof(pi)) { memcpy(out_buf, &pi, sizeof(pi)); *out_len = sizeof(pi); }
            if (!pi.valid_hdr || !pi.valid_pem || (expect && pi.crc32 != expect)) st = COPROC_SYS_ST_FAILED;
        } else {
            st = COPROC_SYS_ST_BAD_ARG;
        }
        break;
    }
    case COPROC_SYS_LINK_TEST: {
        if (un_session.active) { st = COPROC_SYS_ST_BUSY; break; }
        ucp_link_test_job_t *job = (ucp_link_test_job_t *)calloc(1, sizeof(*job));
        if (!job) { st = COPROC_SYS_ST_FAILED; break; }
        job->port = 34567u;
        if (data_len > 0u) {
            size_t n = data_len < sizeof(job->host) - 1u ? data_len : sizeof(job->host) - 1u;
            memcpy(job->host, data, n);
        }
#ifdef CONFIG_UN_DEFERRED_LINK
        if (!job->host[0] && un_link_saved && unsl_valid(&un_link_rec)) {
            strncpy(job->host, un_link_rec.host, sizeof(job->host) - 1u);
            job->port = un_link_rec.port;
        }
#endif
        if (!job->host[0]) strcpy(job->host, "uzenet.us");
        int rc = -1;
        if (ucp_run_job(ucp_link_test_task, job, &job->done)) {
            rc = ucp_reply(out_status, out_buf, out_cap, out_len, &job->out, sizeof(job->out));
        } else {
            *out_status = COPROC_SYS_ST_FAILED;
        }
        free(job);
        return rc;
    }
    case COPROC_SYS_ENROLL: {
        if (un_session.active || data_len < 4u) { st = COPROC_SYS_ST_BAD_ARG; break; }
        uint8_t hlen = data[0], rlen = data[1];
        if (!hlen || hlen >= 64u || !rlen || rlen >= 160u || (uint16_t)(2u + hlen + rlen) > data_len) {
            st = COPROC_SYS_ST_BAD_ARG; break;
        }
        ucp_enroll_job_t *job = (ucp_enroll_job_t *)calloc(1, sizeof(*job));
        if (!job) { st = COPROC_SYS_ST_FAILED; break; }
        memcpy(job->host, data + 2u, hlen);
        memcpy(job->req, data + 2u + hlen, rlen);
        job->flags = cmd->flags;
        int rc = -1;
        if (ucp_run_job(ucp_enroll_task, job, &job->done)) {
            uint16_t copy = job->rsp_len < out_cap ? job->rsp_len : out_cap;
            rc = ucp_reply(out_status, out_buf, out_cap, out_len, job->rsp, copy);
        } else {
            *out_status = COPROC_SYS_ST_FAILED;
        }
        free(job);
        return rc;
    }
    case COPROC_SYS_WIFI_INFO: {
        coproc_sys_wifi_info_t wi;
        memset(&wi, 0, sizeof(wi));
        tcpip_adapter_ip_info_t ip;
        if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) == ESP_OK && ip.ip.addr) {
            wi.connected = 1u; wi.ip4 = ip.ip.addr; wi.gw4 = ip.gw.addr;
        }
        wi.ntp_synced = ucp_ntp_utc ? 1u : 0u;
        (void)esp_wifi_get_mac(ESP_IF_WIFI_STA, wi.mac);
        wifi_ap_record_t ap;
        wifi_config_t wcfg;
        const char *ss = NULL;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            wi.rssi = ap.rssi; wi.channel = ap.primary; ss = (const char *)ap.ssid;
        } else if (esp_wifi_get_config(ESP_IF_WIFI_STA, &wcfg) == ESP_OK) {
            ss = (const char *)wcfg.sta.ssid;
        }
        if (ss) { wi.ssid_len = (uint8_t)strnlen(ss, 32u); memcpy(wi.ssid, ss, wi.ssid_len); }
        return ucp_reply(out_status, out_buf, out_cap, out_len, &wi, sizeof(wi));
    }
    case COPROC_SYS_WIFI_JOIN: {
        if (data_len < 2u) { st = COPROC_SYS_ST_BAD_ARG; break; }
        uint8_t slen = data[0], plen = data[1];
        if (!slen || slen > 32u || plen > 64u || (uint16_t)(2u + slen + plen) > data_len) {
            st = COPROC_SYS_ST_BAD_ARG; break;
        }
        wifi_config_t wcfg;
        memset(&wcfg, 0, sizeof(wcfg));
        memcpy(wcfg.sta.ssid, data + 2u, slen);
        if (plen) memcpy(wcfg.sta.password, data + 2u + slen, plen);
        (void)esp_wifi_set_storage((cmd->flags & 1u) ? WIFI_STORAGE_FLASH : WIFI_STORAGE_RAM);
        (void)esp_wifi_set_mode(WIFI_MODE_STA);
        if (esp_wifi_set_config(ESP_IF_WIFI_STA, &wcfg) != ESP_OK ||
            (esp_wifi_disconnect(), esp_wifi_connect() != ESP_OK)) {
            st = COPROC_SYS_ST_FAILED;
        }
        break;
    }
#endif /* UN_SYS_CTL_HW */

    case COPROC_SYS_NET_BUF_CTL: {
        if (cmd->flags != 0xFFu) {
            uint16_t cw = (data_len >= 2u) ? (uint16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8)) : 0u;
            uint16_t om = (data_len >= 4u) ? (uint16_t)((uint16_t)data[2] | ((uint16_t)data[3] << 8)) : 0u;
            if (!un_net_buf_set(cmd->flags, cw, om)) {
                st = COPROC_SYS_ST_BAD_ARG;
                break;
            }
        }
        coproc_sys_net_buf_t nb;
        memset(&nb, 0, sizeof(nb));
        nb.profile = un_net_buf_profile;
        nb.wifi_rx_pkt_cap = (uint8_t)CONFIG_ESP8266_WIFI_RX_PKT_NUM;
        nb.tcp_wnd = un_lwip_tcp_wnd_override();
        nb.ota_timeout_ms = un_user_ota_timeout_ms();
        nb.tcp_wnd_default = (uint16_t)CONFIG_LWIP_TCP_WND_DEFAULT;
#if defined(UN_SYS_CTL_HW)
        nb.free_heap = esp_get_free_heap_size();
#ifdef CONFIG_UN_BOOT6_HOST
        nb.largest_free_block = un_boot6_largest_free_block();
#endif
#endif
        return ucp_reply(out_status, out_buf, out_cap, out_len, &nb, sizeof(nb));
    }

    default:
        st = COPROC_SYS_ST_UNSUPPORTED;
        break;
    }

    *out_status = st;
    return st == COPROC_SYS_ST_OK ? 0 : -1;
}
#endif /* CONFIG_UN_COPROC */
