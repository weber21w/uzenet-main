#include "un_rx_path.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void put16(uint8_t *p,unsigned v){p[0]=(uint8_t)(v>>8);p[1]=(uint8_t)v;}
static void put32(uint8_t *p,uint32_t v){put16(p,v>>16);put16(p+2,v&65535u);}
int main(void){
 uint8_t frame[582]={0};put16(frame+12,0x800);frame[14]=0x45;put16(frame+16,568);frame[23]=6;put16(frame+34,18081);frame[46]=0x50;put32(frame+38,1000);
 UnRxPacket p=unrp_ethernet(frame,sizeof frame);assert(p.valid&&p.bytes==528&&p.seq==1000);
 assert(!unrp_ethernet(frame,53).valid);frame[20]=0x20;assert(!unrp_ethernet(frame,sizeof frame).valid);frame[20]=0;
 put16(frame+34,80);put16(frame+36,1234);UnRxPacket other=unrp_ethernet(frame,sizeof frame);assert(!other.valid&&other.protocol==6&&other.seq==((80u<<16)|1234u));
 frame[23]=17;other=unrp_ethernet(frame,sizeof frame);assert(!other.valid&&other.protocol==17&&other.bytes==540&&other.seq==((80u<<16)|1234u));frame[23]=6;put16(frame+34,18081);
 UnRxPath s;unrp_init(&s,42,0);unrp_arrival(&s,0,p,10);p.seq=2056;unrp_arrival(&s,0,p,20);assert(s.words[UNRP_DRIVER_EXPECT]==1528&&s.words[UNRP_DRIVER_GOT]==2056);
 p.seq=1528;unrp_arrival(&s,0,p,30);assert(s.words[UNRP_DRIVER_GOT]==2056);
 unrp_init(&s,42,0);p.seq=0xfffffff0u;p.bytes=32;unrp_arrival(&s,0,p,10);p.seq=16;unrp_arrival(&s,0,p,20);assert(!s.gap[0]);
 for(unsigned i=1;i<=7;++i){p.seq=1000+i*528;p.bytes=528;unrp_bind(&s,i,p,1,100+i);unrp_mark(&s,i,UNRP_TCP,1);unrp_mark(&s,i,UNRP_OOO,1);}
 unrp_sample(&s,4101);assert(s.words[UNRP_HELD]==7&&s.words[UNRP_PEAK]==7&&s.words[UNRP_MAX_HOLD]==4000&&s.words[UNRP_OOO_PACKETS]==7);
 assert(s.snapshot[0][1]==1528&&(s.snapshot[0][4]&UNRP_OOO)&&s.snapshot[0][5]==1);
 for(unsigned i=1;i<=7;++i){unrp_mark(&s,i,UNRP_ACCEPT,1);unrp_mark(&s,i,UNRP_APP,1);unrp_release(&s,i,1,0,4200);}
 assert(!s.words[UNRP_HELD]&&s.words[UNRP_BINDS]==s.words[UNRP_FREES]&&s.words[UNRP_APP_PACKETS]==7);
 assert(s.words[UNRP_ACCEPT_BYTES]==7*528&&!s.words[UNRP_RELEASE_MISS]);
 uint8_t page[24];assert(unrp_page(&s,1,page)&&page[0]==0x32&&page[3]==0x52);assert(!unrp_page(&s,11,page));
 /* The physical ESP uses eb=NULL: it must be timed and snapshotted too. */
 unrp_init(&s,43,0);unrp_heap(&s,22000);unrp_bind(&s,1,p,0,10);unrp_mark(&s,1,UNRP_OOO,2);unrp_heap(&s,18000);
 unrp_release(&s,1,0,0,40);assert(!s.words[UNRP_PEAK]&&!s.words[UNRP_HELD]);assert(s.words[UNRP_PEAK_ALL]==1&&s.words[UNRP_MAX_HOLD]==30&&s.words[UNRP_HEAP_AT_HOLD]==18000);
 assert(s.words[UNRP_MIN_HEAP]==18000&&s.snapshot[0][0]==1&&!(s.snapshot[0][4]&UNRP_DRIVER)&&s.snapshot[0][5]==0);
 assert(unrp_page(&s,6,page)&&page[0]==(18000u&255u));assert(unrp_page(&s,7,page)&&page[0]==1);assert(unrp_page(&s,10,page)&&page[0]==0);
 unrp_bind(&s,2,p,0,45);unrp_heap(&s,20000);unrp_window(&s,50);assert(!s.words[UNRP_MAX_HOLD]&&!s.words[UNRP_SNAPSHOT_N]&&s.words[UNRP_MIN_HEAP]==20000&&s.words[UNRP_PEAK_ALL]==1&&s.words[UNRP_BINDS]==2&&s.words[UNRP_FREES]==1);unrp_sample(&s,55);assert(s.words[UNRP_MAX_HOLD]==10&&s.snapshot[0][0]==2);
 /* First ingress gap measures the buffers already held before binding the new one. */
 unrp_init(&s,43,0);unrp_heap(&s,16000);p.seq=1000;p.bytes=528;unrp_arrival(&s,0,p,1);unrp_bind(&s,1,p,0,5);unrp_mark(&s,1,UNRP_OOO,1);
 p.seq=2056;unrp_arrival(&s,0,p,105);assert(s.words[UNRP_GAP_HELD]==1&&s.words[UNRP_GAP_HEAP]==16000&&s.words[UNRP_GAP_AGE]==100);
 unrp_bind(&s,2,other,0,110);unrp_sample(&s,120);assert((s.snapshot[1][4]>>8)==17&&!(s.snapshot[1][4]&UNRP_FLOW));
 /* Sampling/free must work across millisecond clock wrap. */
 unrp_init(&s,43,0);unrp_bind(&s,1,p,0,0xfffffff0u);unrp_release(&s,1,0,0,16);assert(s.words[UNRP_MAX_HOLD]==32);
 unrp_init(&s,44,0);for(unsigned i=1;i<=33;++i)unrp_bind(&s,i,p,1,10);assert(s.words[UNRP_HELD]==33&&s.words[UNRP_OVERFLOW]==1);unrp_release(&s,33,1,0,20);assert(s.words[UNRP_HELD]==32&&s.words[UNRP_RELEASE_MISS]==1);
 puts("PASS: RX protocol parsing, sequence gaps/wrap, heap/driver lifetime and first-gap context, OOO/APP history, snapshots after release and tracker overflow");
}
