"""Exercise read-only probes with the actual pinned SDK allocator helpers."""
from pathlib import Path
import argparse,subprocess,tempfile
from stream_overlay import HEAP_PROBE,UART_PROBE
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args();sdk=a.checkout/'esp-idf'
priv=(sdk/'components/heap/port/esp8266/include/priv/esp_heap_caps_priv.h').read_text()
# Keep the real32-bit tagged layout; -no-pie places this static arena below2GiB.
common=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define CONFIG_HEAP_TRACING 1
#define HEAP_TRACE_LEAKS 1
#define HEAP_ALIGN(n) (((size_t)(n)+3u)&~3u)
#define MEM_HEAD_SIZE 8u
#define MEM2_HEAD_SIZE sizeof(mem2_blk_t)
#define MEM_BLK_MIN 4u
#define MALLOC_CAP_8BIT 4u
#define MALLOC_CAP_32BIT 2u
#define IRAM_ATTR
#define ESP_EARLY_LOGV(...) ((void)0)
#define ESP_HEAP_TRACE_ALLOC_HOOK(...) ((void)0)
static unsigned depth,locks;
#define _heap_caps_lock(n) do{(void)(n);assert(!depth);depth++;locks++;}while(0)
#define _heap_caps_unlock(n) do{(void)(n);assert(depth==1);depth--;}while(0)
#define _heap_caps_feed_wdt(n) ((void)(n))
typedef struct {uint32_t prev,next;} mem_blk_t;
typedef struct {uint32_t prev,next;const char *file;size_t line;} mem2_blk_t;
typedef struct {void *start_addr;size_t total_size;uint32_t caps;void *free_blk;size_t free_bytes,min_free_bytes;} heap_region_t;
heap_region_t g_heap_region[3];size_t g_heap_region_num=3;
int __g_heap_trace_mode;
static uint8_t arena[3][4096] __attribute__((aligned(8)));
'''
priv=priv.replace('#include "sdkconfig.h"','').replace('#pragma once','')
def function(src,signature):
 s=src.index(signature);end=src.index('{',s)+1;depth=1
 while depth:depth+=(src[end]=='{')-(src[end]=='}');end+=1
 return src[s:end]+'\n'
source=(sdk/'components/heap/src/esp_heap_caps.c').read_text()
body=common+priv+HEAP_PROBE+function(source,'void IRAM_ATTR *_heap_caps_malloc(')+r'''
static void setup(void){
 memset(arena,0,sizeof arena);
 for(unsigned i=0;i<3;i++){
  assert((uintptr_t)arena[i]<0x80000000u);
  g_heap_region[i]=(heap_region_t){arena[i],4096,i==1?2u:i==2?4u:6u,arena[i],4096,4096};
  mem_blk_set_next((mem_blk_t *)arena[i],(mem_blk_t *)(arena[i]+4088));
 }
 mem_blk_t *a=(mem_blk_t *)arena[0],*b=(mem_blk_t *)(arena[0]+256),*c=(mem_blk_t *)(arena[0]+768);
 mem_blk_set_next(a,b);mem_blk_set_next(b,c);mem_blk_set_next(c,(mem_blk_t *)(arena[0]+4088));mem_blk_set_used(b);
 mem_blk_set_next((mem_blk_t *)arena[1],(mem_blk_t *)(arena[1]+2048));
}
int main(void){
 setup();uint8_t copy[sizeof arena];memcpy(copy,arena,sizeof arena);
 heap_region_t regions[3];memcpy(regions,g_heap_region,sizeof regions);
 uint32_t a,b;un_heap_largest_blocks(&a,&b);assert(a==4080 && b==3312 && locks==3 && !depth);
 assert(!memcmp(copy,arena,sizeof arena) && !memcmp(regions,g_heap_region,sizeof regions));
 mem_blk_set_used((mem_blk_t *)arena[2]);un_heap_largest_blocks(&a,&b);assert(a==3312 && b==3312);
 /* The actual SDK allocator accepts the largest reported payload and rejects
  * one byte more when no other capable region can satisfy that request. */
 assert(!_heap_caps_malloc(3313,MALLOC_CAP_8BIT,"test",1));
 assert(_heap_caps_malloc(3312,MALLOC_CAP_8BIT,"test",1)==arena[0]+776);
 un_heap_largest_blocks(&a,&b);assert(a==248 && b==2040);
 setup();__g_heap_trace_mode=HEAP_TRACE_LEAKS;
 un_heap_largest_blocks(&a,&b);assert(a==4088-sizeof(mem2_blk_t) && b==3320-sizeof(mem2_blk_t));
 assert(!depth);puts("PASS: actual SDK heap list tagging, capabilities, used/sentinel blocks, trace headers, read-only snapshots and exact maximum allocation");
}
'''
with tempfile.TemporaryDirectory(prefix='stream-sdk-') as name:
 w=Path(name);(w/'test.c').write_text(body)
 for san in [False,True]:
  cmd=['cc','-std=gnu99','-Os','-Wall','-Wextra','-Werror','-Wno-pointer-to-int-cast','-Wno-int-to-pointer-cast','-Wno-int-conversion','-no-pie']
  if san:cmd+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
  subprocess.run(cmd+[str(w/'test.c'),'-o',str(w/'test')],check=True);subprocess.run([str(w/'test')],check=True)
 # UART query is read-only and bounded, including invalid/uninstalled/no-ring.
 t=r'''
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#define UART_NUM_MAX 2
struct Uart {void *tx_ring_buf;} u;
static struct Uart *p_uart_obj[2];static unsigned calls;
static unsigned xRingbufferGetCurFreeSize(void *p){assert(p==&u);calls++;return 0;}
'''+UART_PROBE+r'''
int main(void){assert(un_uart_tx_headroom(2)==UINT32_MAX);assert(un_uart_tx_headroom(0)==UINT32_MAX);
p_uart_obj[0]=&u;assert(un_uart_tx_headroom(0)==UINT32_MAX);u.tx_ring_buf=&u;assert(!un_uart_tx_headroom(0) && calls==1);}
'''
 (w/'uart.c').write_text(t);subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',str(w/'uart.c'),'-o',str(w/'uart')],check=True);subprocess.run([str(w/'uart')],check=True)
print('PASS: native/ASan/UBSan heap probe and UART query')
