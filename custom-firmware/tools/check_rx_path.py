"""Exercise actual RX ownership callbacks and the portable trace under sanitizers."""
from pathlib import Path
import argparse,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('--checkout',type=Path,required=True);a=ap.parse_args()
flags=['-std=c11','-Wall','-Wextra','-Werror','-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
with tempfile.TemporaryDirectory(prefix='un-rx-path-')as d:
    work=Path(d);target=work/'trace'
    subprocess.run(['cc',*flags,'-I'+str(root/'include'),str(root/'tests/test_rx_path.c'),str(root/'src/un_rx_path.c'),'-o',str(target)],check=True)
    subprocess.run([str(target)],check=True)
    source=(a.checkout/'esp-idf/components/tcpip_adapter/tcpip_adapter_lwip.c').read_text()
    structure=source[source.index('struct tcpip_adapter_pbuf {'):source.index('\nstruct tcpip_adapter_api_call_data')]
    funcs=source[source.index('static void tcpip_adapter_free_pbuf('):source.index('static int tcpip_adapter_ap_recv_cb(')]
    header=r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CONFIG_UN_RX_PATH_TRACE 1
#define ESP_IF_WIFI_STA 0
#define PBUF_RAW 0
#define PBUF_REF 0
struct pbuf {void *payload;};
struct pbuf_custom {struct pbuf pbuf;void (*custom_free_function)(struct pbuf *);};
struct netif {int id;};
static struct netif sta,ap,*esp_netif[]={&sta};
static int fail_at,fail_pbuf,allocs,driver_frees,binds,releases,errors,copy_errors;
static void *driver;static struct pbuf *queued;
static void *os_malloc(size_t n){return ++allocs==fail_at?NULL:malloc(n);}
static void os_free(void *p){free(p);}
static void esp_wifi_internal_free_rx_buffer(void *p){assert(p==driver&&!driver_frees);++driver_frees;free(p);driver=NULL;}
void un_rx_path_bind(struct pbuf *p,const void *b,uint16_t n,int eb){assert(n==64&&p->payload==b);++binds;assert(eb==(!CONFIG_UN_RX_PATH_COPY&&driver!=NULL));}
void un_rx_path_free(struct pbuf *p,int eb){assert(p&&eb==(!CONFIG_UN_RX_PATH_COPY&&driver!=NULL));++releases;}
void un_rx_path_failure(unsigned n){if(n==26)++copy_errors;else {assert(n==10);++errors;}}
static struct pbuf *pbuf_alloced_custom(int t,uint16_t n,int r,struct pbuf_custom *p,void *b,uint16_t cap){assert(!t&&!r&&n==64&&cap==64);if(fail_pbuf)return NULL;p->pbuf.payload=b;return &p->pbuf;}
void ethernetif_input(struct netif *n,struct pbuf *p){assert(n==&sta||n==&ap);queued=p;for(unsigned i=0;i<64;++i)assert(((unsigned char *)p->payload)[i]==i);}
'''
    main=r'''
int main(void){
 for(int is_sta=0;is_sta<2;++is_sta)for(int is_driver=0;is_driver<2;++is_driver)for(int fail=0;fail<4;++fail){
  allocs=driver_frees=binds=releases=errors=copy_errors=0;queued=NULL;driver=NULL;fail_at=fail==1?1:fail==2?2:0;fail_pbuf=fail==3;
  unsigned char *b=malloc(64);for(unsigned i=0;i<64;++i)b[i]=(unsigned char)i;if(is_driver)driver=b;
  int copying=is_sta&&is_driver&&CONFIG_UN_RX_PATH_COPY;
  int bad=fail==1||(fail==2&&copying)||fail==3;
  int rc=tcpip_adapter_recv_cb(is_sta?&sta:&ap,b,64,is_driver?b:NULL);
  assert((rc==-ENOMEM)==bad);
  if(bad){assert(!queued&&!driver_frees&&!binds&&errors==is_sta);assert(copy_errors==(is_sta&&copying&&fail==2));free(b);driver=NULL;}
  else {assert(queued&&binds==is_sta&&driver_frees==copying);((struct pbuf_custom *)queued)->custom_free_function(queued);assert(driver_frees==is_driver&&releases==is_sta);}
 }
 puts("PASS: actual SDK hold/copy paths, STA/AP, driver/heap, all allocation failures, single release ownership");
}
'''
    for copy in (0,1):
        p=work/f'ownership{copy}.c';p.write_text(header+structure+funcs+main)
        target=work/f'ownership{copy}'
        subprocess.run(['cc',*flags,'-Wno-address','-DCONFIG_UN_RX_PATH_COPY='+str(copy),str(p),'-o',str(target)],check=True)
        subprocess.run([str(target)],check=True)
