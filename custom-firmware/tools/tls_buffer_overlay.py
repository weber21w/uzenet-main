"""Failure-atomic application TX resizing for the pinned ESP8266 TLS port."""
def patch_dynamic_tx(source):
    anchor='#include "sdkconfig.h"'
    assert source.count(anchor)==1
    source=source.replace(anchor,anchor+'''
#include <errno.h>
extern void un_tls_buffer_failure_mark(unsigned, unsigned) __attribute__((weak));
#define UN_TLS_BUFFER_FAILURE(site, bytes) do { \
    int saved_errno = errno; \
    if (un_tls_buffer_failure_mark) un_tls_buffer_failure_mark(site, bytes); \
    errno = saved_errno; \
} while (0)
''',1)
    start=source.index('int esp_mbedtls_add_tx_buffer(')
    stop=source.index('int esp_mbedtls_add_rx_buffer(',start)
    body=source[start:stop]
    grow='''            memcpy(cache_buf, ssl->MBEDTLS_PRIVATE(out_buf), CACHE_BUFFER_SIZE);
            esp_mbedtls_free_buf(ssl->MBEDTLS_PRIVATE(out_buf));
            init_tx_buffer(ssl, NULL);
            cached = 1;'''
    assert body.count(grow)==1
    body=body.replace(grow,'''            memcpy(cache_buf, ssl->MBEDTLS_PRIVATE(out_buf), CACHE_BUFFER_SIZE);
            cached = 1;''',1)
    error='''        ret = MBEDTLS_ERR_SSL_ALLOC_FAILED;
        goto exit;'''
    assert body.count(error)==1
    body=body.replace(error,'''        UN_TLS_BUFFER_FAILURE(1, SSL_BUF_HEAD_OFFSET_SIZE + buffer_len);
'''+error,1)
    init='    esp_mbedtls_init_ssl_buf(esp_buf, buffer_len);'
    assert body.count(init)==1
    body=body.replace(init,'''    /* Keep the old counter/IV and pointers intact until replacement exists. */
    if (cached) {
        esp_mbedtls_free_buf(ssl->MBEDTLS_PRIVATE(out_buf));
        init_tx_buffer(ssl, NULL);
    }
'''+init,1)
    shrink='''    esp_mbedtls_free_buf(ssl->MBEDTLS_PRIVATE(out_buf));
    init_tx_buffer(ssl, NULL);

    esp_buf = mbedtls_calloc(1, SSL_BUF_HEAD_OFFSET_SIZE + TX_IDLE_BUFFER_SIZE);'''
    assert body.count(shrink)==1
    body=body.replace(shrink,'    esp_buf = mbedtls_calloc(1, SSL_BUF_HEAD_OFFSET_SIZE + TX_IDLE_BUFFER_SIZE);',1)
    error='''        return MBEDTLS_ERR_SSL_ALLOC_FAILED;'''
    assert body.count(error)==1
    body=body.replace(error,'''        UN_TLS_BUFFER_FAILURE(2, SSL_BUF_HEAD_OFFSET_SIZE + TX_IDLE_BUFFER_SIZE);
        /* Shrinking is optional. Retain the valid full buffer and preserve
         * the real write's result, especially bytes already sent. */
        return 0;''',1)
    init='    esp_mbedtls_init_ssl_buf(esp_buf, TX_IDLE_BUFFER_SIZE);'
    assert body.count(init)==1
    body=body.replace(init,'''    esp_mbedtls_free_buf(ssl->MBEDTLS_PRIVATE(out_buf));
    init_tx_buffer(ssl, NULL);
'''+init,1)
    return source[:start]+body+source[stop:]

def retain_application_tx(source):
    anchor='''    ESP_LOGV(TAG, "--> free out");'''
    assert source.count(anchor)==1
    return source.replace(anchor,anchor+'''

    /* Reserve a full TX buffer for an established connection. Repeatedly
     * shrinking to37 bytes and growing to2389 can fail under RX pressure,
     * even when total free heap exceeds the requested contiguous block.
     * Handshake-time reclamation remains dynamic; ssl_free/session_reset
     * release their buffers directly and are unaffected. */
    if (ssl->MBEDTLS_PRIVATE(state) == MBEDTLS_SSL_HANDSHAKE_OVER)
        return 0;
''',1)
