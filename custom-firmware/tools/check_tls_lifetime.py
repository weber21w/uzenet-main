"""Isolate the pinned SDK's descriptor ownership; no real network/hardware I/O."""
from pathlib import Path
import argparse,json,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args();sdk=a.checkout/'esp-idf'
def original(repo,file):return subprocess.check_output(['git','-C',str(repo),'show','HEAD:'+file],text=True)
def function(source,signature):
 start=source.index(signature);end=source.index('{',start)+1;depth=1
 while depth:
  depth+=(source[end]=='{')-(source[end]=='}');end+=1
 return source[start:end]+'\n'
body=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {int fd;} mbedtls_net_context;
#include <errno.h>
#define MBEDTLS_PRIVATE(x) x
#define CONFIG_ESP_TLS_USING_MBEDTLS 1
extern void un_close_request_mark(unsigned,int,unsigned,unsigned,unsigned,unsigned) __attribute__((weak));
static void *xt_return_address(int level){(void)level;return NULL;}
typedef struct {int sockfd,is_tls,conn_state;struct {int state;} ssl;mbedtls_net_context server_fd;void *error_handle;} esp_tls_t;
static unsigned closes,shutdowns,frees;
static bool reuse_descriptor,replacement_open,replacement_closed;
static int close(int fd){
 assert(fd==3 || fd==4);++closes;
 if(replacement_open){replacement_open=false;replacement_closed=true;}
 else if(reuse_descriptor && closes==1)replacement_open=true;
 return 0;
}
static int shutdown(int fd,int how){assert((fd==3 || fd==4) && how==2);++shutdowns;return 0;}
static void esp_mbedtls_cleanup(esp_tls_t *tls){(void)tls;}
static void fake_free(void *p){(void)p;++frees;}
#define free fake_free
"""
body+=function(original(sdk/'components/mbedtls/mbedtls_v3/mbedtls','library/net_sockets.c'),'void mbedtls_net_free(')
body+=function((sdk/'components/esp-tls/esp_tls_mbedtls.c').read_text(),'void esp_mbedtls_conn_delete(')
body+='#define _esp_tls_conn_delete esp_mbedtls_conn_delete\n'
body+=function((sdk/'components/esp-tls/esp_tls.c').read_text(),'void __attribute__((noinline)) esp_tls_conn_delete(')
body+=r"""
int main(void){
 esp_tls_t tls={.sockfd=3,.is_tls=1,.server_fd={.fd=3}};
 esp_tls_conn_delete(&tls);assert(closes==1 && shutdowns==1 && frees==2 && tls.sockfd==-1);
 closes=shutdowns=frees=0;tls.sockfd=3;tls.server_fd.fd=3;reuse_descriptor=true;
 esp_tls_conn_delete(&tls);assert(closes==1 && !replacement_closed && replacement_open);
 closes=shutdowns=frees=0;reuse_descriptor=false;tls.is_tls=0;tls.sockfd=3;
 esp_tls_conn_delete(&tls);assert(closes==1 && !shutdowns);
 closes=shutdowns=frees=0;replacement_open=false;tls.is_tls=1;tls.sockfd=3;tls.server_fd.fd=4;
 esp_tls_conn_delete(&tls);assert(closes==2 && shutdowns==1 && tls.server_fd.fd==-1);
 closes=shutdowns=0;tls.sockfd=3;tls.server_fd.fd=-1;
 esp_tls_conn_delete(&tls);assert(closes==1 && !shutdowns);
 closes=shutdowns=0;tls.sockfd=-1;tls.server_fd.fd=3;
 esp_tls_conn_delete(&tls);assert(closes==1 && shutdowns==1);
 closes=shutdowns=0;tls.sockfd=tls.server_fd.fd=-1;
 esp_tls_conn_delete(&tls);assert(!closes && !shutdowns);
 frees=0;esp_tls_conn_delete(NULL);assert(!closes && !shutdowns && !frees);
 puts("PASS: candidate TLS descriptor ownership closes once; replacement socket survives simulated reuse; plain-TCP control unchanged.");
}
"""
with tempfile.TemporaryDirectory(prefix='sdk-teardown-probe-') as directory:
 p=Path(directory);(p/'test.c').write_text(body)
 for sanitize in [False,True]:
  flags=['-std=gnu99','-Wall','-Wextra','-Werror','-Os','-no-pie']
  if sanitize:flags+=['-g','-fsanitize=address,undefined','-fno-omit-frame-pointer']
  subprocess.run(['cc',*flags,str(p/'test.c'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
print('PASS: actual SDK TLS single descriptor ownership, simulated FD reuse, partial initialization, distinct descriptors, plain TCP and null cleanup;native/ASan/UBSan')
