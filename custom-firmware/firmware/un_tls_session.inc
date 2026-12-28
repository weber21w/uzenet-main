/* TLS 1.2 session resumption / RFC 5077 session ticket cache for the UzeNet
 * saved link (CONFIG_UN_DEFERRED_LINK). Skips the ~2.4 s software client
 * signing step on reconnects and reboots while never affecting stock user AT
 * TLS connections. Automatically invalidates on any handshake error or saved
 * link change so clients seamlessly fall back to a full handshake. */
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
#include "un_tls_session.h"
#include "mbedtls/ssl.h"
#include "mbedtls/version.h"
#include <stdlib.h>

static mbedtls_ssl_session un_tls_ram_sess;
static uint8_t un_tls_ram_valid;
static uint32_t un_tls_ram_host_hash;
static uint32_t un_tls_nvs_body_hash;
static const void *un_tls_restored_owner;
static uint8_t un_tls_attempted_resume;
#if defined(CONFIG_UN_BOOT6_HOST) && defined(CONFIG_UN_BOOT6_HTTP)
static mbedtls_ssl_session un_tls_aux_sess;
static uint8_t un_tls_aux_valid;
static uint8_t un_tls_aux_attempted;
static const void *un_tls_aux_owner;
static void un_tls_aux_clear(void) {
    if (un_tls_aux_valid) {
        mbedtls_ssl_session_free(&un_tls_aux_sess);
        un_tls_aux_valid = 0u;
    }
    un_tls_aux_attempted = 0u;
}
#endif

static uint32_t un_tls_current_host_hash(void) {
    return unts_endpoint_hash(un_link_rec.host, un_link_rec.port,
                              un_link_rec.auth, un_link_rec.pki, un_link_rec.ca);
}

static void un_tls_ram_clear(void) {
    if (un_tls_ram_valid) {
        mbedtls_ssl_session_free(&un_tls_ram_sess);
        un_tls_ram_valid = 0u;
    }
    un_tls_ram_host_hash = 0u;
}

static void un_tls_nvs_erase(void) {
    UnLinkNvs handle;
    un_tls_nvs_body_hash = 0u;
    if (nvs_open("uzenet", NVS_READWRITE, &handle) != ESP_OK) return;
    if (nvs_erase_key(handle, "tlstkt") == ESP_OK) (void)nvs_commit(handle);
    nvs_close(handle);
}

static void un_tls_session_clear(void) {
    un_tls_ram_clear();
    un_tls_nvs_erase();
    un_tls_restored_owner = NULL;
    un_tls_attempted_resume = 0u;
}

void un_tls_session_restore(const void *owner, void *ssl_ptr) {
    mbedtls_ssl_context *ssl = (mbedtls_ssl_context *)ssl_ptr;
    if (!owner || !ssl) return;
#if defined(CONFIG_UN_BOOT6_HOST) && defined(CONFIG_UN_BOOT6_HTTP)
    if (un_tls_aux_owner && owner == un_tls_aux_owner) {
        if (ssl->MBEDTLS_PRIVATE(state) != MBEDTLS_SSL_HELLO_REQUEST) return;
        un_tls_aux_attempted = 0u;
        if (un_tls_aux_valid) {
            if (mbedtls_ssl_set_session(ssl, &un_tls_aux_sess) == 0) {
                un_tls_aux_attempted = 1u;
            } else {
                un_tls_aux_clear();
            }
        }
        return;
    }
#endif
    if (!un_link_tls_active || !un_link_saved) return;
    if (owner == un_tls_restored_owner) return;
    if (ssl->MBEDTLS_PRIVATE(state) != MBEDTLS_SSL_HELLO_REQUEST) return;
    un_tls_restored_owner = owner;
    un_tls_attempted_resume = 0u;

    uint32_t host_hash = un_tls_current_host_hash();
    if (un_tls_ram_valid && un_tls_ram_host_hash == host_hash) {
        if (mbedtls_ssl_set_session(ssl, &un_tls_ram_sess) == 0) {
            un_tls_attempted_resume = 1u;
            return;
        }
        un_tls_ram_clear();
    }
#if defined(MBEDTLS_VERSION_NUMBER) && (MBEDTLS_VERSION_NUMBER >= 0x03020000)
    UnLinkNvs handle;
    if (nvs_open("uzenet", NVS_READONLY, &handle) != ESP_OK) return;
    size_t sz = 0u;
    esp_err_t err = nvs_get_blob(handle, "tlstkt", NULL, &sz);
    if (err != ESP_OK || sz <= sizeof(UnTlsTicketHeader) ||
        sz > sizeof(UnTlsTicketHeader) + UN_TLS_TKT_MAX_BYTES) {
        nvs_close(handle);
        return;
    }
    uint8_t *buf = (uint8_t *)malloc(sz);
    if (!buf) { nvs_close(handle); return; }
    err = nvs_get_blob(handle, "tlstkt", buf, &sz);
    nvs_close(handle);
    const uint8_t *body = NULL;
    size_t body_len = 0u;
    if (err == ESP_OK && unts_unpack(buf, sz, host_hash, &body, &body_len)) {
        mbedtls_ssl_session tmp;
        mbedtls_ssl_session_init(&tmp);
        if (mbedtls_ssl_session_load(&tmp, body, body_len) == 0 &&
            mbedtls_ssl_set_session(ssl, &tmp) == 0) {
            un_tls_nvs_body_hash = unts_hash(body, body_len);
            un_tls_attempted_resume = 1u;
        }
        mbedtls_ssl_session_free(&tmp);
    }
    free(buf);
#endif
}

void un_tls_session_save(const void *owner, void *ssl_ptr) {
    mbedtls_ssl_context *ssl = (mbedtls_ssl_context *)ssl_ptr;
    if (!owner || !ssl) return;
#if defined(CONFIG_UN_BOOT6_HOST) && defined(CONFIG_UN_BOOT6_HTTP)
    if (un_tls_aux_owner && owner == un_tls_aux_owner) {
        un_tls_aux_attempted = 0u;
        mbedtls_ssl_session next;
        mbedtls_ssl_session_init(&next);
        if (mbedtls_ssl_get_session(ssl, &next) == 0) {
            un_tls_aux_clear();
            un_tls_aux_sess = next;
            un_tls_aux_valid = 1u;
        } else {
            mbedtls_ssl_session_free(&next);
        }
        return;
    }
#endif
    if (!un_link_tls_active || !un_link_saved) return;
    if (owner != un_tls_restored_owner) return;
    un_tls_restored_owner = NULL;
    un_tls_attempted_resume = 0u;

    uint32_t host_hash = un_tls_current_host_hash();
    mbedtls_ssl_session next;
    mbedtls_ssl_session_init(&next);
    if (mbedtls_ssl_get_session(ssl, &next) != 0) {
        mbedtls_ssl_session_free(&next);
        return;
    }
    un_tls_ram_clear();
    un_tls_ram_sess = next;
    un_tls_ram_host_hash = host_hash;
    un_tls_ram_valid = 1u;

#if defined(MBEDTLS_VERSION_NUMBER) && (MBEDTLS_VERSION_NUMBER >= 0x03020000)
    size_t olen = 0u;
    (void)mbedtls_ssl_session_save(&un_tls_ram_sess, NULL, 0u, &olen);
    if (olen > 0u && olen <= UN_TLS_TKT_MAX_BYTES) {
        size_t total = sizeof(UnTlsTicketHeader) + olen;
        uint8_t *buf = (uint8_t *)malloc(total);
        if (buf) {
            size_t written = 0u;
            if (mbedtls_ssl_session_save(&un_tls_ram_sess, buf + sizeof(UnTlsTicketHeader),
                                         olen, &written) == 0 && written == olen) {
                uint32_t bh = unts_hash(buf + sizeof(UnTlsTicketHeader), written);
                if (bh != un_tls_nvs_body_hash) {
                    UnTlsTicketHeader hdr;
                    hdr.magic = UN_TLS_TKT_MAGIC;
                    hdr.host_hash = host_hash;
                    hdr.body_hash = bh;
                    hdr.body_len = (uint16_t)written;
                    hdr.reserved = 0u;
                    memcpy(buf, &hdr, sizeof(hdr));
                    UnLinkNvs handle;
                    if (nvs_open("uzenet", NVS_READWRITE, &handle) == ESP_OK) {
                        if (nvs_set_blob(handle, "tlstkt", buf, total) == ESP_OK &&
                            nvs_commit(handle) == ESP_OK) {
                            un_tls_nvs_body_hash = bh;
                        }
                        nvs_close(handle);
                    }
                }
            }
            free(buf);
        }
    }
#endif
}

void un_tls_session_fail(const void *owner) {
    if (!owner) return;
#if defined(CONFIG_UN_BOOT6_HOST) && defined(CONFIG_UN_BOOT6_HTTP)
    if (un_tls_aux_owner && owner == un_tls_aux_owner) {
        if (un_tls_aux_attempted) {
            un_tls_aux_clear();
        }
        return;
    }
#endif
    if (owner != un_tls_restored_owner) return;
    un_tls_restored_owner = NULL;
    if (un_tls_attempted_resume) {
        un_tls_attempted_resume = 0u;
        un_tls_ram_clear();
        un_tls_nvs_erase();
    }
}
#else
static void un_tls_session_clear(void) {}
#endif
