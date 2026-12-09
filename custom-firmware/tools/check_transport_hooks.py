"""Exercise actual SDK SSL select/read/write paths with boundary stubs."""
from pathlib import Path
import argparse,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args()
source=(a.checkout/'esp-idf/components/tcp_transport/transport_ssl.c').read_text()
def function(signature):
    start=source.index(signature);end=source.index('{',start)+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]+'\n'
body=r'''
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/socket.h>
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
typedef struct {int sockfd,error_handle;} esp_tls_t;
typedef struct {esp_tls_t *tls;} transport_ssl_t;
typedef transport_ssl_t *esp_transport_handle_t;
static int poll_result,poll_errno,socket_error,exception,io_result=7,available;
static unsigned observations,last_op;
static int last_result,last_errno;
#ifndef NO_HOOK
void un_net_io_mark(unsigned op,int result,int error){
    ++observations;last_op=op;last_result=result;last_errno=error;errno=EDOM;
}
#endif
extern void un_net_io_mark(unsigned,int,int) __attribute__((weak));
static void *esp_transport_get_context_data(esp_transport_handle_t t){return t;}
static struct timeval *esp_transport_utils_ms_to_timeval(int ms,struct timeval *t){t->tv_sec=ms/1000;t->tv_usec=(ms%1000)*1000;return t;}
static int test_select(int n,fd_set *r,fd_set *w,fd_set *e,struct timeval *t){
    (void)n;(void)r;(void)w;(void)t;if(!exception)FD_ZERO(e);errno=poll_errno;return poll_result;
}
static int test_getsockopt(int fd,int level,int name,void *value,void *length){
    (void)fd;(void)level;(void)name;(void)length;*(int*)value=socket_error;return 0;
}
#define select test_select
#define getsockopt test_getsockopt
static int esp_tls_get_bytes_avail(esp_tls_t *t){(void)t;return available;}
static int esp_tls_conn_read(esp_tls_t *t,unsigned char *p,int n){(void)t;(void)p;(void)n;return io_result;}
static int esp_tls_conn_write(esp_tls_t *t,const unsigned char *p,int n){(void)t;(void)p;(void)n;return io_result;}
static void esp_transport_set_errors(esp_transport_handle_t t,int e){(void)t;(void)e;}
#define esp_transport_poll_read ssl_poll_read
#define esp_transport_poll_write ssl_poll_write
'''
body+=function('static void un_observe_poll(')
for name in ['ssl_poll_read','ssl_poll_write','ssl_write','ssl_read']:
    # Skip the unrelated forward declaration of ssl_close.
    body+=function('static int '+name+'(')
body+=r'''
int main(void){
    esp_tls_t tls={.sockfd=2};transport_ssl_t t={&tls};char data[16]={0};
    poll_result=0;poll_errno=EAGAIN;
    assert(ssl_read(&t,data,8,20)==0 && !observations && errno==EAGAIN);
    assert(ssl_write(&t,data,8,20)==0 && errno==EAGAIN);
#ifndef NO_HOOK
    assert(observations==1 && last_op==6 && !last_result && !last_errno);
#endif
    for(unsigned op=5;op<=6;op++){
        observations=0;poll_result=-1;poll_errno=ENOMEM;
        int result=op==5?ssl_read(&t,data,8,20):ssl_write(&t,data,8,20);
        assert(result==-1 && errno==ENOMEM);
#ifndef NO_HOOK
        assert(observations==1 && last_op==op && last_result==-1 && last_errno==ENOMEM);
#endif
        observations=0;poll_result=1;poll_errno=EAGAIN;exception=1;socket_error=ECONNRESET;
        result=op==5?ssl_read(&t,data,8,20):ssl_write(&t,data,8,20);
        assert(result==-1 && errno==EAGAIN);
#ifndef NO_HOOK
        assert(observations==1 && last_op==op && last_result==-1 && last_errno==ECONNRESET);
#endif
        exception=0;
    }
    observations=0;poll_result=1;poll_errno=0;
    assert(ssl_read(&t,data,8,20)==7 && ssl_write(&t,data,8,20)==7 && !observations);
    available=4;poll_result=-1;
    assert(ssl_read(&t,data,8,20)==7 && !observations);
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='un-transport-hooks-') as folder:
    work=Path(folder);(work/'test.c').write_text(body)
    for sanitize in (False,True):
        for absent in (False,True):
            flags=['-std=gnu99','-Wall','-Wextra','-Werror','-Wno-unused-variable','-Os','-no-pie']
            if sanitize:flags+=['-g','-fsanitize=address,undefined','-fno-omit-frame-pointer']
            if absent:flags+=['-DNO_HOOK']
            subprocess.run(['cc',*flags,str(work/'test.c'),'-o',str(work/'test')],check=True)
            subprocess.run([str(work/'test')],check=True)
print('PASS: actual SSL transport poll failures/timeouts, SO_ERROR, ordinary idle reads, available bytes, weak-hook absence and unchanged results/errno; native/ASan/UBSan')
