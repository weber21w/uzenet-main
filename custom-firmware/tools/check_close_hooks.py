"""Exercise actual patched SDK teardown paths; never opens a real socket."""
from pathlib import Path
import argparse,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args()
tls=(a.checkout/'esp-idf/components/esp-tls/esp_tls.c').read_text()
sockets=(a.checkout/'esp-idf/components/lwip/lwip/src/api/sockets.c').read_text()
def function(source,signature):
    start=source.index(signature);end=source.index('{',start)+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]+'\n'
common=r'''
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <errno.h>
static unsigned marks,kind,fd,state,parents[3],unwinds;
#ifndef NO_HOOK
void un_close_request_mark(unsigned k,int f,unsigned c,unsigned p,unsigned g,unsigned s){
    ++marks;kind=k;fd=f;parents[0]=c;parents[1]=p;parents[2]=g;state=s;errno=EDOM;
}
#endif
extern void un_close_request_mark(unsigned,int,unsigned,unsigned,unsigned,unsigned) __attribute__((weak));
static void *xt_return_address(int level){++unwinds;errno=ERANGE;return (void*)(uintptr_t)(0x40200000u+16u*level);}
static void check(unsigned k,unsigned f,unsigned s){
#ifndef NO_HOOK
    assert(marks==1 && kind==k && fd==f && state==s);
    assert(parents[0] && parents[1]==0x40200010u && parents[2]==0x40200020u && unwinds==2);
#else
    (void)k;(void)f;(void)s;assert(!marks && !unwinds);
#endif
    marks=unwinds=0;
}
'''
tls_test=r'''
#define CONFIG_ESP_TLS_USING_MBEDTLS
#define MBEDTLS_PRIVATE(x) x
typedef struct {int sockfd,conn_state;struct {int state;} ssl;void *error_handle;} esp_tls_t;
static unsigned cleanup,closes,frees;
static void _esp_tls_conn_delete(esp_tls_t *t){(void)t;++cleanup;assert(errno==EPIPE);}
static int close(int fd){(void)fd;++closes;errno=EBADF;return -1;}
static void fake_free(void *p){(void)p;++frees;}
#define free fake_free
'''
tls_main=r'''
int main(void){
    esp_tls_t t={.sockfd=3,.conn_state=3,.ssl={.state=16}};
    errno=EPIPE;esp_tls_conn_delete(&t);check(1,3,0x100003);
    assert(cleanup==1 && closes==1 && frees==2 && errno==EBADF);
    esp_tls_conn_delete(NULL);assert(cleanup==1 && !marks && !unwinds);
    t.sockfd=-1;errno=EPIPE;esp_tls_conn_delete(&t);
    /* SDK cleanup and negative-fd behavior remain unchanged; the recorder
     * itself excludes negative descriptors. */
    check(1,(unsigned)-1,0x100003);assert(closes==1 && cleanup==2 && frees==4 && errno==EPIPE);
    return 0;
}
'''
socket_test=r'''
typedef int err_t;
typedef uint8_t u8_t;
#define ERR_OK 0
#define NETCONN_TCP 1
#define NETCONNTYPE_GROUP(t) (t)
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2
#define LWIP_DEBUGF(...) ((void)0)
#define LWIP_ASSERT(message,test) assert(test)
struct netconn {int type;};
struct lwip_sock {struct netconn *conn;union {void *pbuf;} lastdata;};
static struct netconn conn={1};static struct lwip_sock sock={&conn,{NULL}};
static int invalid,delete_result,shutdown_result,last_how;
static unsigned deletes,freed,done;
static struct lwip_sock *get_socket(int s){(void)s;return invalid?NULL:&sock;}
static int netconn_type(struct netconn *c){return c->type;}
static void sock_set_errno(struct lwip_sock *s,int e){(void)s;errno=e;}
static int err_to_errno(int e){return e?EIO:0;}
static void done_socket(struct lwip_sock *s){(void)s;++done;}
static int netconn_prepare_delete(struct netconn *c){(void)c;++deletes;return delete_result;}
static void free_socket(struct lwip_sock *s,int tcp){(void)s;(void)tcp;++freed;}
static int netconn_shutdown(struct netconn *c,int rd,int wr){(void)c;last_how=rd|(wr<<1);return shutdown_result;}
#define set_errno(e) (errno=(e))
'''
socket_main=r'''
int main(void){
    errno=EPIPE;assert(lwip_close(3)==0 && errno==0 && deletes==1 && freed==1);check(2,3,0);
    delete_result=-1;assert(lwip_close(3)==-1 && errno==EIO && done==1);check(2,3,0);
    conn.type=2;delete_result=0;assert(lwip_close(3)==0 && !marks && !unwinds);
    conn.type=1;
    for(int how=0;how<3;how++){
        assert(lwip_shutdown(3,how)==0 && errno==0 && last_how==(how==0?1:how==1?2:3));check(3,3,how);
    }
    shutdown_result=-1;assert(lwip_shutdown(3,2)==-1 && errno==EIO);check(3,3,2);
    assert(lwip_shutdown(3,4)==-1 && errno==EINVAL && !marks && !unwinds);
    conn.type=2;assert(lwip_shutdown(3,2)==-1 && errno==EOPNOTSUPP && !marks);
    invalid=1;assert(lwip_shutdown(3,2)==-1 && lwip_close(3)==-1 && !marks && !unwinds);
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='un-close-hooks-') as folder:
    work=Path(folder)
    sources=[common+tls_test+function(tls,'void __attribute__((noinline)) esp_tls_conn_delete(')+tls_main,
             common+socket_test+function(sockets,'int\nlwip_close(')+function(sockets,'int\nlwip_shutdown(')+socket_main]
    for i,source in enumerate(sources):
        path=work/f'test{i}.c';path.write_text(source)
        for sanitize in (False,True):
            for absent in (False,True):
                flags=['-std=gnu99','-Wall','-Wextra','-Werror','-Wno-unused-variable','-Os','-no-pie']
                if sanitize:flags+=['-g','-fsanitize=address,undefined','-fno-omit-frame-pointer']
                if absent:flags+=['-DNO_HOOK']
                subprocess.run(['cc',*flags,str(path),'-o',str(work/'test')],check=True)
                subprocess.run([str(work/'test')],check=True)
print('PASS: actual TLS delete/socket close/shutdown, caller levels, errno, cleanup, invalid descriptors, UDP exclusions, weak-hook absence; native/ASan/UBSan')
