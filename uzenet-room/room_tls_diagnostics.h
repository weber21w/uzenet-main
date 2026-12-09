#ifndef ROOM_TLS_DIAGNOSTICS_H
#define ROOM_TLS_DIAGNOSTICS_H
/* Failure-only observations. Preserve errno and the OpenSSL error queue;
 * never log TLS application data, certificates or key material. */
static void room_tls_alert(const SSL *ssl, int where, int value)
{
    if(!(where & SSL_CB_ALERT))return;
    int saved_errno=errno;
    syslog(LOG_INFO,"room: TLS alert fd=%d direction=%s level=%u description=%u",
           SSL_get_fd(ssl),(where & SSL_CB_READ)?"received":"sent",
           (unsigned)value>>8,(unsigned)value&255u);
    errno=saved_errno;
}
static void room_tls_io_failure(client_t *c,const char *operation,int result,int error,int system_error)
{
    int saved_errno=errno;
    unsigned long detail=ERR_peek_last_error();
    char message[192];
    ERR_error_string_n(detail,message,sizeof(message));
    syslog(LOG_INFO,"room: TLS %s ended uid=%u fd=%d result=%d ssl_error=%d errno=%d openssl=%lu detail=%s",
           operation,(unsigned)c->ident.user_id,c->fd,result,error,system_error,detail,message);
    errno=saved_errno;
}
#endif
