"""Keep each live descriptor owned by one cleanup layer in the pinned SDK."""
def patch_mbedtls_delete(source):
    anchor='''        if (tls->is_tls) {
            mbedtls_net_free(&tls->server_fd);'''
    assert source.count(anchor)==1
    return source.replace(anchor,'''        if (tls->is_tls) {
            /* Relinquish the generic alias before the backend closes it.
             * Another task may reuse the descriptor immediately afterward. */
            if (tls->sockfd == tls->server_fd.fd) tls->sockfd = -1;
            mbedtls_net_free(&tls->server_fd);''',1)

def patch_malloc_failure(source):
    anchor='void *malloc(size_t n)'
    assert source.count(anchor)==1
    source=source.replace(anchor,'''#include <stdint.h>
#include <errno.h>
extern void un_heap_failure_mark(unsigned, unsigned) __attribute__((weak));
'''+anchor,1)
    anchor='    return _heap_caps_malloc(n, MALLOC_CAP_32BIT, return_addr, 0);'
    assert source.count(anchor)==1
    return source.replace(anchor,'''    void *result = _heap_caps_malloc(n, MALLOC_CAP_32BIT, return_addr, 0);
    if (!result && n && un_heap_failure_mark) {
        int saved_errno = errno;
        un_heap_failure_mark((unsigned)(uintptr_t)return_addr, n);
        errno = saved_errno;
    }
    return result;''',1)
