"""Test the group filter and the actual pinned station callback's buffer ownership."""
from pathlib import Path
import argparse, subprocess, tempfile

root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('--checkout',type=Path,default=root/'upstream/esp-at')
args=ap.parse_args()
with tempfile.TemporaryDirectory(prefix='un-rx-filter-') as directory:
    work=Path(directory)
    for sanitized in (False,True):
        flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitized else ['-Os']
        target=work/'filter'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',*flags,'-I'+str(root/'include'),
                        str(root/'src/un_rx_filter.c'),str(root/'tests/test_rx_filter.c'),'-o',str(target)],check=True)
        subprocess.run([str(target)],check=True)
        target=work/'at-parser'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',*flags,
                        '-DUN_RX_FILTER_AT_HOST_TEST=1','-I'+str(root/'include'),
                        str(root/'src/un_rx_filter.c'),str(root/'src/un_rx_filter_at.c'),
                        str(root/'tests/test_rx_filter_at.c'),'-o',str(target)],check=True)
        subprocess.run([str(target)],check=True)
    source=(args.checkout/'esp-idf/components/tcpip_adapter/tcpip_adapter_lwip.c').read_text()
    start=source.index('static int tcpip_adapter_sta_recv_cb(')
    end=source.index('\nstatic esp_err_t tcpip_adapter_update_default_netif',start)
    callback=source[start:end].strip()
    # Drop any trailing comment introducing the next function.
    callback=callback[:callback.rfind('}')+1]
    assert 'if (un_rx_filter_input && un_rx_filter_input(buffer, len))' in callback
    header='''#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
static int adapter_calls,driver_frees,heap_frees,filters;
static bool dropping;
static int marker;
static void *esp_netif[]={&marker};
#define ESP_IF_WIFI_STA 0
static bool mock_filter(const void *p,uint16_t n){assert(p==&marker && n==42);++filters;return dropping;}
static bool (*un_rx_filter_input)(const void *,uint16_t)=mock_filter;
static void esp_wifi_internal_free_rx_buffer(void *p){assert(p==&marker);++driver_frees;}
static void os_free(void *p){assert(p==&marker);++heap_frees;}
static int tcpip_adapter_recv_cb(void *netif,void *p,uint16_t n,void *eb){assert(netif==&marker && p==&marker && n==42);(void)eb;++adapter_calls;return -12;}
'''
    main='''
int main(void){
 assert(tcpip_adapter_sta_recv_cb(&marker,42,&marker)==-12);
 assert(adapter_calls==1 && filters==1 && !driver_frees && !heap_frees);
 dropping=true;assert(tcpip_adapter_sta_recv_cb(&marker,42,&marker)==0);
 assert(adapter_calls==1 && filters==2 && driver_frees==1 && !heap_frees);
 assert(tcpip_adapter_sta_recv_cb(&marker,42,0)==0);
 assert(adapter_calls==1 && filters==3 && driver_frees==1 && heap_frees==1);
 un_rx_filter_input=0;assert(tcpip_adapter_sta_recv_cb(&marker,42,&marker)==-12);
 assert(adapter_calls==2 && filters==3 && driver_frees==1 && heap_frees==1);
 puts("PASS: actualSDK station callback, accept/error passthrough, absent hook, drop before adapter allocation, exact buffer ownership");
}
'''
    p=work/'adapter.c';p.write_text(header+callback+main)
    target=work/'adapter'
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-no-pie',str(p),'-o',str(target)],check=True)
    subprocess.run([str(target)],check=True)
