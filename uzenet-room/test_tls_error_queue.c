/* A stale thread-local OpenSSL error must not turn an idle socket fatal. */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <syslog.h>
static unsigned failures,alerts;
static void diagnostic_syslog(int level,const char *format,...){
    (void)level;
    char message[512];va_list args;va_start(args,format);
    vsnprintf(message,sizeof(message),format,args);va_end(args);
    if(strstr(message,"TLS read ended"))++failures;
    if(strstr(message,"TLS alert"))++alerts;
}
#undef syslog
#define syslog diagnostic_syslog
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
int main(int argc, char **argv){
    assert(argc==3);
    SSL_CTX *ctx=SSL_CTX_new(TLS_client_method()); assert(ctx);
    SSL_CTX_set_info_callback(ctx,room_tls_alert);
    SSL_CTX *server_ctx=SSL_CTX_new(TLS_server_method()); assert(server_ctx);
    assert(SSL_CTX_use_certificate_file(server_ctx,argv[1],SSL_FILETYPE_PEM)==1);
    assert(SSL_CTX_use_PrivateKey_file(server_ctx,argv[2],SSL_FILETYPE_PEM)==1);
    SSL *server=SSL_new(server_ctx); assert(server);
    client_t c={0}; c.using_tls=1; c.ssl=SSL_new(ctx); assert(c.ssl);
    pthread_mutex_init(&c.send_lock,NULL);
    BIO *in=NULL, *out=NULL;
    assert(BIO_new_bio_pair(&in,0,&out,0)==1);
    SSL_set_bio(c.ssl,in,in); SSL_set_connect_state(c.ssl);
    SSL_set_bio(server,out,out); SSL_set_accept_state(server);
    for(int i=0;i<100 && (!SSL_is_init_finished(c.ssl) || !SSL_is_init_finished(server));i++){
        SSL_do_handshake(c.ssl); SSL_do_handshake(server);
    }
    assert(SSL_is_init_finished(c.ssl) && SSL_is_init_finished(server));
    unsigned char drain;
    /* Consume post-handshake tickets before seeding the stale error. */
    SSL_read(c.ssl,&drain,1);
    for(int i=0;i<2;i++){
        ERR_put_error(ERR_LIB_SSL,0,SSL_R_BAD_LENGTH,__FILE__,__LINE__);
        unsigned char byte;
        assert(recv_data(&c,&byte,1)<0);
        assert(c.tls_read_error==SSL_ERROR_WANT_READ);
    }
    assert(!failures && !alerts);
    /* Inject an invalid encrypted record through the real BIO transport.
     * Its fatal read and alert must remain visible without altering the
     * result, errno or OpenSSL's explanation of the failure. */
    unsigned char bad_record[37]={23,3,3,0,32};
    assert(BIO_write(out,bad_record,sizeof(bad_record))==sizeof(bad_record));
    assert(recv_data(&c,&drain,1)<=0);
    assert(c.tls_read_error==SSL_ERROR_SSL && failures==1 && alerts==1);
    unsigned long detail=ERR_peek_last_error();assert(detail);
    errno=123;
    room_tls_io_failure(&c,"read",-1,SSL_ERROR_SSL,123);
    assert(errno==123 && ERR_peek_last_error()==detail);
    SSL_free(c.ssl); SSL_free(server); SSL_CTX_free(ctx); SSL_CTX_free(server_ctx);
    pthread_mutex_destroy(&c.send_lock);
    puts("PASS: stale TLS errors preserve retryable reads; bad records retain failure/alert evidence and API state");
    return 0;
}
