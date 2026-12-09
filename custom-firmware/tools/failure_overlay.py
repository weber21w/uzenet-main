"""Observe pinned SDK I/O returns without altering return values or errno."""
IO_HOOK = '''extern void un_net_io_mark(unsigned, int, int) __attribute__((weak));
static void un_observe_io(unsigned operation, int result)
{
    int saved_errno = errno;
    if (un_net_io_mark) un_net_io_mark(operation, result, result < 0 ? saved_errno : 0);
    errno = saved_errno;
}
'''

def patch_plain(source):
    anchor='static ssize_t tcp_read('
    assert source.count(anchor)==1
    source=source.replace(anchor,IO_HOOK+'\n'+anchor,1)
    for operation,name,call in [(1,'read','recv(tls->sockfd, data, datalen, 0)'),
                                (2,'write','send(tls->sockfd, data, datalen, 0)')]:
        anchor='    return '+call+';'
        assert source.count(anchor)==1,name
        source=source.replace(anchor,'    ssize_t result = '+call+';\n'
                              '    if (datalen) un_observe_io('+str(operation)+', result);\n'
                              '    return result;',1)
    return source

def patch_mbedtls(source):
    anchor='ssize_t esp_mbedtls_read('
    assert source.count(anchor)==1
    source=source.replace(anchor,IO_HOOK+'\n'+anchor,1)
    anchor='    ssize_t ret = mbedtls_ssl_read(&tls->ssl, (unsigned char *)data, datalen);'
    assert source.count(anchor)==1
    source=source.replace(anchor,anchor+'''
    if (datalen && ret != ESP_TLS_ERR_SSL_WANT_READ && ret != ESP_TLS_ERR_SSL_WANT_WRITE)
        un_observe_io(3, ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY ? 0 : ret);''',1)
    anchor='        ssize_t ret = mbedtls_ssl_write(&tls->ssl, (unsigned char*) data + written, write_len);'
    assert source.count(anchor)==1
    source=source.replace(anchor,anchor+'''
        if (ret != ESP_TLS_ERR_SSL_WANT_READ && ret != ESP_TLS_ERR_SSL_WANT_WRITE)
            un_observe_io(4, ret);''',1)
    return source

def patch_transport(source):
    anchor='static const char *TAG = "TRANS_SSL";'
    assert source.count(anchor)==1
    hook='''#include <errno.h>
extern void un_net_io_mark(unsigned, int, int) __attribute__((weak));
static void un_observe_poll(unsigned operation, int result, int system_error)
{
    int saved_errno = errno;
    if (un_net_io_mark) un_net_io_mark(operation, result, system_error);
    errno = saved_errno;
}
'''
    source=source.replace(anchor,hook+'\n'+anchor,1)
    for op,direction in [(5,'read'),(6,'write')]:
        start=source.index('static int ssl_poll_'+direction+'(')
        end=source.index('\nstatic int ',start+1)
        body=source[start:end]
        anchor='    if (ret > 0 && FD_ISSET'
        assert body.count(anchor)==1
        body=body.replace(anchor,'    if (ret < 0) un_observe_poll('+str(op)+', ret, errno);\n'+anchor)
        anchor='        ret = -1;'
        assert body.count(anchor)==1
        body=body.replace(anchor,'        un_observe_poll('+str(op)+', -1, sock_errno);\n'+anchor)
        source=source[:start]+body+source[end:]
    anchor='''    if ((poll = esp_transport_poll_write(t, timeout_ms)) <= 0) {'''
    assert source.count(anchor)==1
    source=source.replace(anchor,anchor+'\n        if (!poll) un_observe_poll(6, 0, 0);',1)
    return source
