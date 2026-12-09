"""Record explicit teardown callers in the pinned, open SDK boundaries."""
HOOK = '''#include <stdint.h>
#include <errno.h>
#include "esp8266/backtrace.h"
extern void un_close_request_mark(unsigned, int, unsigned, unsigned, unsigned, unsigned) __attribute__((weak));
'''

def request(kind, fd, state, indent='    '):
    return '\n'.join(indent+line if line else '' for line in [
        'if (un_close_request_mark) {',
        '    int saved_errno = errno;',
        '    un_close_request_mark('+str(kind)+', '+fd+',',
        '        (unsigned)(uintptr_t)__builtin_return_address(0),',
        '        (unsigned)(uintptr_t)xt_return_address(1),',
        '        (unsigned)(uintptr_t)xt_return_address(2), '+state+');',
        '    errno = saved_errno;',
        '}', ''])

def patch_tls_delete(source):
    signature='void esp_tls_conn_delete(esp_tls_t *tls)'
    assert source.count(signature)==1
    source=HOOK+source.replace(signature,'void __attribute__((noinline)) esp_tls_conn_delete(esp_tls_t *tls)',1)
    anchor='''    if (tls != NULL) {
        _esp_tls_conn_delete(tls);'''
    assert source.count(anchor)==1
    observation='''    if (tls != NULL) {
        unsigned un_close_state = (unsigned)tls->conn_state & 0xffffu;
#ifdef CONFIG_ESP_TLS_USING_MBEDTLS
        un_close_state |= ((unsigned)tls->ssl.MBEDTLS_PRIVATE(state) & 0xffffu) << 16;
#endif
'''+request(1,'tls->sockfd','un_close_state','        ')+'''        _esp_tls_conn_delete(tls);'''
    return source.replace(anchor,observation,1)

def patch_sockets(source):
    source=HOOK+source
    anchor='  err = netconn_prepare_delete(sock->conn);'
    assert source.count(anchor)==1
    source=source.replace(anchor,'  if (is_tcp) {\n'+request(2,'s','0','    ')+'  }\n'+anchor,1)
    anchor='  err = netconn_shutdown(sock->conn, shut_rx, shut_tx);'
    assert source.count(anchor)==1
    return source.replace(anchor,request(3,'s','(unsigned)how','  ')+anchor,1)
