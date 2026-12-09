"""Exercise actual trial controller and generated SDK RX ownership paths."""
from pathlib import Path
import argparse, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('--checkout',type=Path,default=root/'upstream/esp-at')
a=ap.parse_args()
with tempfile.TemporaryDirectory(prefix='un-network-bench-') as tmp:
    work=Path(tmp)
    flags=['-std=c11','-Wall','-Wextra','-Werror','-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
    target=work/'controller'
    subprocess.run(['cc',*flags,'-I'+str(root/'include'),str(root/'tests/test_network_bench.c'),str(root/'src/un_rx_filter.c'),'-o',str(target)],check=True)
    subprocess.run([str(target)],check=True)
    source=(a.checkout/'esp-idf/components/tcpip_adapter/tcpip_adapter_lwip.c').read_text()
    struct=source[source.index('struct tcpip_adapter_pbuf {'):source.index('\nstruct tcpip_adapter_api_call_data')]
    start=source.index('static void tcpip_adapter_free_pbuf(')
    end=source.index('static int tcpip_adapter_ap_recv_cb(',start)
    funcs=source[start:end]
    header=r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CONFIG_UN_NETWORK_BENCH 1
#define ESP_IF_WIFI_STA 0
#define PBUF_RAW 0
#define PBUF_REF 0
struct pbuf {void *payload;};
struct pbuf_custom {struct pbuf pbuf;void (*custom_free_function)(struct pbuf*);};
struct netif {int id;};
static struct netif sta,ap;static struct netif *esp_netif[]={&sta};
static int copy_mode,fail_malloc,fail_pbuf,alloc_calls,frees,driver_frees,rx_calls,release_calls,alloc_fails,copy_fails,held;
static void *driver;static struct pbuf *queued;
static void *os_malloc(size_t n){++alloc_calls;if(fail_malloc==alloc_calls)return NULL;return malloc(n);}
static void os_free(void *p){assert(p);++frees;free(p);}
static void esp_wifi_internal_free_rx_buffer(void *p){assert(p==driver);++driver_frees;assert(driver_frees==1);free(p);driver=NULL;}
int un_network_bench_copy(void){return copy_mode;}
uint32_t un_network_bench_rx(uint16_t n,int eb){assert(n==64);++rx_calls;held+=eb;return 42;}
void un_network_bench_free(uint32_t at,int eb){assert(at==42);++release_calls;held-=eb;assert(held>=0);}
void un_network_bench_alloc_fail(int copy){if(copy)++copy_fails;else ++alloc_fails;}
static struct pbuf *pbuf_alloced_custom(int type,uint16_t len,int ref,struct pbuf_custom *p,void *buffer,uint16_t cap){assert(!type&&!ref&&len==64&&cap==64);if(fail_pbuf)return NULL;p->pbuf.payload=buffer;return &p->pbuf;}
void ethernetif_input(struct netif *n,struct pbuf *p){assert(n==&sta||n==&ap);queued=p;for(int i=0;i<64;i++)assert(((unsigned char*)p->payload)[i]==(unsigned char)i);}
'''
    main=r'''
int main(void){
 for(int sta_case=0;sta_case<2;sta_case++)for(int driver_case=0;driver_case<2;driver_case++)for(int copy=0;copy<2;copy++)for(int fail=0;fail<4;fail++){
  copy_mode=copy;fail_malloc=fail==1?1:fail==2?2:0;fail_pbuf=fail==3;
  alloc_calls=frees=driver_frees=rx_calls=release_calls=alloc_fails=copy_fails=held=0;queued=NULL;driver=NULL;
  unsigned char *buffer=malloc(64);for(int i=0;i<64;i++)buffer[i]=(unsigned char)i;
  if(driver_case)driver=buffer;
  int copying=sta_case&&driver_case&&copy;
  int failed=fail==1||(fail==2&&copying)||fail==3;
  int rc=tcpip_adapter_recv_cb(sta_case?&sta:&ap,buffer,64,driver_case?buffer:NULL);
  assert((rc==-ENOMEM)==failed);
  if(failed){
   assert(!queued&&!driver_frees&&!rx_calls&&!held&&alloc_fails==sta_case);
   assert(copy_fails==(sta_case&&copying&&fail==2));
   /* Error leaves original ownership with its caller. */
   free(buffer);driver=NULL;
  }else{
   assert(queued&&rx_calls==sta_case&&held==(sta_case&&driver_case&&!copying));
   assert(driver_frees==copying);
   ((struct pbuf_custom*)queued)->custom_free_function(queued);
   assert(driver_frees==driver_case&&release_calls==sta_case&&!held);
  }
 }
 puts("PASS: actual SDK common RX/free callbacks, STA/AP, driver/heap, copy/no-copy, every allocation failure, exact release ownership");
}
'''
    p=work/'ownership.c';p.write_text(header+struct+funcs+main)
    target=work/'ownership'
    subprocess.run(['cc',*flags,'-Wno-address',str(p),'-o',str(target)],check=True)
    subprocess.run([str(target)],check=True)
