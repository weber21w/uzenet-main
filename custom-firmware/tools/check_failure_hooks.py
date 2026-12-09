"""Compile the actual patched SDK read/write functions against return-value stubs."""
from pathlib import Path
import argparse,hashlib,json,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args()
sdk=a.checkout/'esp-idf/components/esp-tls'
def function(source,signature):
    start=source.index(signature);opening=source.index('{',start);depth=1;end=opening+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]+'\n'
plain=(sdk/'esp_tls.c').read_text();mbed=(sdk/'esp_tls_mbedtls.c').read_text()
common=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#include <sys/types.h>
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
#define ESP_INT_EVENT_TRACKER_CAPTURE(...) ((void)0)
#define ESP_TLS_ERR_SSL_WANT_READ -0x6900
#define ESP_TLS_ERR_SSL_WANT_WRITE -0x6880
#define MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY -0x7880
#define MBEDTLS_SSL_OUT_CONTENT_LEN 16
typedef struct {int ssl,sockfd,error_handle;} esp_tls_t;
static int reply,replies,reply_errno,observations,last_op,last_result,last_errno;
static int simulate(void){errno=reply_errno;++replies;return reply;}
#ifndef NO_HOOK
void un_net_io_mark(unsigned op,int result,int err){
    ++observations;last_op=op;last_result=result;last_errno=err;errno=EDOM;
}
#endif
'''
stubs=[r'''
static ssize_t recv(int fd,char *data,size_t n,int flags){(void)fd;(void)data;(void)n;(void)flags;return simulate();}
static ssize_t send(int fd,const char *data,size_t n,int flags){(void)fd;(void)data;(void)n;(void)flags;return simulate();}
''',r'''
static ssize_t mbedtls_ssl_read(int *ssl,unsigned char *data,size_t n){(void)ssl;(void)data;(void)n;return simulate();}
static ssize_t mbedtls_ssl_write(int *ssl,const unsigned char *data,size_t n){(void)ssl;(void)data;(void)n;return simulate();}
''']
main=r'''
int main(void){
    esp_tls_t tls={0};char data[32]={0};
    int cases[]={7,0,-1,ESP_TLS_ERR_SSL_WANT_READ,ESP_TLS_ERR_SSL_WANT_WRITE,MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY};
    for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
        reply=cases[i];reply_errno=ECONNRESET;observations=replies=0;
        int result=READ(&tls,data,8);
#ifdef TLS
        assert(result==(reply==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY?0:reply));
#else
        assert(result==reply);
#endif
        assert(errno==ECONNRESET && replies==1);
#ifndef NO_HOOK
#ifdef TLS
        assert(observations==((reply==ESP_TLS_ERR_SSL_WANT_READ || reply==ESP_TLS_ERR_SSL_WANT_WRITE)?0:1));
#else
        assert(observations==1);
#endif
        if(observations)assert(last_op==READ_OP && last_result==result && last_errno==(result<0?ECONNRESET:0));
#endif
    }
    reply=0;observations=0;assert(WRITE(&tls,data,8)==0);
#ifndef NO_HOOK
    assert(observations==1 && last_op==WRITE_OP && last_result==0 && last_errno==0);
#endif
    reply=-123;reply_errno=EPIPE;observations=0;
    assert(WRITE(&tls,data,8)==-123 && errno==EPIPE);
#ifndef NO_HOOK
    assert(observations==1 && last_result==-123 && last_errno==EPIPE);
#endif
    reply=8;observations=0;assert(WRITE(&tls,data,8)==8);
    assert(errno==EPIPE);
    observations=0;reply=0;assert(READ(&tls,data,0)==0 && !observations);
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='un-failure-hooks-') as name:
    work=Path(name)
    for n,source in enumerate((plain,mbed)):
        hook=function(source,'static void un_observe_io(')
        read='esp_mbedtls_read' if n else 'tcp_read';write='esp_mbedtls_write' if n else 'tcp_write'
        body=common+stubs[n]+'extern void un_net_io_mark(unsigned,int,int) __attribute__((weak));\n'+hook
        body+=function(source,('ssize_t ' if n else 'static ssize_t ')+read+'(')
        body+=function(source,('ssize_t ' if n else 'static ssize_t ')+write+'(')
        body+=f'\n#define READ {read}\n#define WRITE {write}\n#define READ_OP {3 if n else 1}\n#define WRITE_OP {4 if n else 2}\n'
        if n:body+='\n#define TLS\n'
        path=work/f'test{n}.c';path.write_text(body+main)
        for sanitize in (False,True):
            for absent in (False,True):
                command=['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Wno-unused-variable','-Os']
                if sanitize:command+=['-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
                if absent:command+=['-DNO_HOOK']
                subprocess.run(command+[str(path),'-o',str(work/'test')],check=True)
                subprocess.run([str(work/'test')],check=True)
print('PASS: actual patched TCP/TLS I/O, fatal errors, EOF, WANT exclusions, zero-length calls, weak-hook absence, unchanged returns/errno, native and ASan/UBSan')
print(json.dumps({p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [sdk/'esp_tls.c',sdk/'esp_tls_mbedtls.c']}))
root=Path(__file__).resolve().parents[1]
page=function((root/'firmware/un_diagnostics.inc').read_text(),'static uint8_t un_diag_page(')
for defines,expected,excluded in [
    ([], 'un_failure_previous','un_rt_previous'),
    (['CONFIG_UN_RUNTIME_TRACE'], 'un_rt_previous','un_failure_previous'),
    (['CONFIG_UN_RELAY','CONFIG_UN_FAULT_INJECTION'], 'un_fault_page','un_failure_previous')]:
    output=subprocess.check_output(['cc','-E','-P','-x','c',*['-D'+d for d in defines],'-'],input=page,text=True)
    assert expected in output and excluded not in output
print('PASS: normal, optional runtime-trace and private fault diagnostic page ownership')
