#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MBEDTLS_PRIVATE(x) x
#define ESP_LOGV(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
#define MBEDTLS_SSL_HEADER_LEN 13
#define MBEDTLS_MAX_IV_LENGTH 16
#define MBEDTLS_SSL_MAC_ADD 32
#define MBEDTLS_SSL_PADDING_ADD 256
#define MBEDTLS_SSL_MAX_CID_EXPANSION 0
#define MBEDTLS_SSL_OUT_BUFFER_LEN (2048+13+16+32+256)
#define MBEDTLS_ERR_SSL_ALLOC_FAILED -0x7f00
#define COUNTER_SIZE 8
#define CACHE_IV_SIZE 16
#define CACHE_BUFFER_SIZE 24
#define TX_IDLE_BUFFER_SIZE (13+24)
#define CHECK_OK(x) do {int e=(x);if(e)return e;} while(0)
#define __containerof(p,t,m) ((t*)((char*)(p)-offsetof(t,m)))
typedef enum {ESP_MBEDTLS_SSL_BUF_CACHED,ESP_MBEDTLS_SSL_BUF_NO_CACHED} esp_mbedtls_ssl_buf_states;
struct esp_mbedtls_ssl_buf {esp_mbedtls_ssl_buf_states state;unsigned int len;unsigned char buf[];};
#define SSL_BUF_HEAD_OFFSET_SIZE ((int)offsetof(struct esp_mbedtls_ssl_buf,buf))
#define MBEDTLS_SSL_HANDSHAKE_OVER 27
typedef struct {unsigned char *out_buf,*out_ctr,*out_hdr,*out_len,*out_iv,*out_msg;unsigned out_msgtype,out_msglen,out_left,state;} mbedtls_ssl_context;
static unsigned allocations,frees,fail_at,bytes_sent,trace_count,trace_site,trace_bytes,keep_pending;
static int real_result=17;
static void *mbedtls_calloc(size_t n,size_t size){if(++allocations==fail_at){errno=ENOMEM;return NULL;}return calloc(n,size);}
static void mbedtls_free(void *p){if(p)++frees;free(p);}
extern void un_tls_buffer_failure_mark(unsigned,unsigned) __attribute__((weak));
#ifndef NO_TRACE_HOOK
void un_tls_buffer_failure_mark(unsigned site,unsigned bytes){trace_count++;trace_site=site;trace_bytes=bytes;errno=EDOM;}
#endif
static int __real_mbedtls_ssl_write(mbedtls_ssl_context *s,unsigned char *b,size_t n){
    (void)b;assert(n==17);s->out_left=keep_pending;
    if(real_result>0){bytes_sent+=(unsigned)real_result;++s->out_ctr[7];}
    return real_result;
}
