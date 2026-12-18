#include "rig.h"
#include "benchmark.h"
#include "un_minimal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
RigResult rig_result;
static uint32_t ticks,low_at,ack_end;
static uint8_t drive,active,caps_sent,allow,mode,exits;
static unsigned queued;
static uint16_t echoes;
#ifdef RIG_BENCH_ENDPOINT
static uint16_t requests,retries,tag_wraps;
static uint8_t service_valid,service_tag,service_op,service_cached[22],service_n;
#endif
static UnRx module_rx;
static uint8_t output[128];static unsigned head,tail;
#define MS (28636363UL/8/1000)
uint32_t RigClock(void){ticks+=MS/64;return ticks;}
uint16_t RigFrames(void){ticks+=MS/64;return (uint16_t)(ticks/(28636363UL/8/60));}
static void put(uint8_t b){assert(tail<sizeof output);output[tail++]=b;}
static void escaped(uint8_t b){if(b==0x7e||b==0x7d){put(0x7d);b^=32;}put(b);}
static void reply(uint8_t type,const uint8_t *data,unsigned n){
 head=tail=0;uint8_t crc=un_crc8(0,type);put(0x7e);escaped(type);
 for(unsigned i=0;i<n;i++){escaped(data[i]);crc=un_crc8(crc,data[i]);}
 escaped(crc);put(0x7e);
}
uint8_t um_pin(void){return !drive && (!active || ticks>=ack_end);}
void um_drive(uint8_t low){
 if(drive==low)return;
 drive=low;
 if(!active){if(low)low_at=ticks;else if(ticks-low_at>=20*MS){active=1;ack_end=ticks+40*MS;}}
 else if(!low)allow=(mode==3||mode==7)?64:3;
}
uint8_t RigTestPause(uint8_t buffered){
 um_drive(0);
 queued=buffered&&mode==6?tail-head:buffered&&mode==7?4:0;
 return queued;
}
#ifdef RIG_BENCH_FLOW
void RigFlowWait(uint8_t frames){
 ticks+=(uint32_t)frames*(28636363UL/8/60);
 if(mode==24&&head)return;
 if(drive || (mode==22 && !queued)){
  unsigned incoming=tail-head-queued;
  unsigned burst=mode==21?incoming:incoming<25?incoming:25;
  queued+=burst;
  if(queued>=uart_rx_pause_level)um_drive(0);
 }
}
uint8_t RigFlowQueued(void){return queued;}
uint8_t RigFlowPaused(void){return !drive;}
#endif
uint8_t um_write(uint8_t b){
 uint8_t n=un_receive(&module_rx,b);
 if(n){
  if(module_rx.data[0]==UN_ECHO){
   echoes++;if(mode==2)return 1;
   if(mode==1||mode==23)module_rx.data[1]^=1;
   reply(UN_ECHO_REPLY,module_rx.data+1,n-1);
  }
#ifdef RIG_BENCH_ENDPOINT
  else if(module_rx.data[0]==UM_REQUEST){
   assert(n==3&&mode>=10);requests++;
   uint8_t tag=module_rx.data[1],op=module_rx.data[2],duplicate=service_valid&&tag==service_tag;
   assert(op==UM_SERVICE_INFO||op==UM_NET_STATUS);
   if(duplicate){assert(op==service_op);retries++;}
   else{
    assert(tag==(uint8_t)(service_tag+1));if(!tag)tag_wraps++;
    service_valid=1;service_tag=tag;service_op=op;
    service_cached[0]=tag;service_cached[1]=UM_OK;
    service_n=op==UM_SERVICE_INFO?7:22;
    for(uint8_t i=2;i<service_n;i++)service_cached[i]=i;
   }
   if(mode==14)return 1;
   uint8_t sent[22];memcpy(sent,service_cached,service_n);
   if(mode==12)sent[0]++;
   if(mode==13&&duplicate)sent[service_n-1]^=1;
   reply(UM_REPLY,sent,service_n);
   if(mode==11)output[tail-2]^=1;
  }
#endif
  else if(module_rx.data[0]==UN_EXIT){exits++;reply(0x83,0,0);}
 }
 return 1;
}
int16_t RigTestRead(void){
 if(active&&!caps_sent&&drive&&ticks>=ack_end){uint8_t p[10]={'U','N',4,2,0xe5,1,0,13,12,40};if(mode==4){p[7]=24;p[8]=23;}if(mode==5){p[7]=55;p[8]=54;}reply(0x80,p,10);caps_sent=1;}
#ifdef RIG_BENCH_FLOW
 if(uart_rx_pause_level){
  if(!queued)return -1;
  queued--;rig_result.bytes++;return output[head++];
 }
#endif
 if(head==tail || (!drive&&!allow&&!queued))return -1;
 if(!drive){if(queued)queued--;else allow--;}
 rig_result.bytes++;return output[head++];
}
static void reset(uint8_t m){
 memset(&rig_result,0,sizeof rig_result);memset(&module_rx,0,sizeof module_rx);
#ifdef RIG_BENCH_ENDPOINT
 requests=retries=tag_wraps=service_valid=service_tag=service_op=service_n=0;
#endif
 ticks=low_at=ack_end=0;drive=active=caps_sent=allow=echoes=exits=0;head=tail=queued=0;mode=m;
}
int main(void){
 reset(0);assert(RigBinaryUart(16,0));assert(rig_result.samples==16&&echoes==16&&exits==1&&!drive);
 assert(rig_result.uart_tail==3&&rig_result.uart_bound==13&&rig_result.sample_ticks>16*MS);
 reset(0);assert(RigBinaryUart(1024,0));assert(rig_result.samples==1024&&echoes==1024&&exits==1&&!drive);
 reset(0);assert(RigBinaryUart(64,1));assert(rig_result.samples==64&&echoes==64&&exits==1&&!drive);
 for(uint8_t m=4;m<=5;m++){reset(m);assert(RigBinaryUart(16,1));assert(rig_result.samples==16&&rig_result.uart_bound==(m==4?24:55));}
 for(uint8_t buffered=0;buffered<2;buffered++)for(uint8_t m=1;m<=3;m++){reset(m);assert(!RigBinaryUart(16,buffered)&&!drive&&exits==1);assert(ticks<4000UL*MS);}
 reset(6);assert(RigBinaryUart(64,1));assert(rig_result.samples==64&&rig_result.uart_tail==0);
 reset(7);assert(!RigBinaryUart(16,1));assert(rig_result.uart_tail>rig_result.uart_bound+2&&!drive&&exits==1);
#ifdef RIG_BENCH_ENDPOINT
 reset(10);assert(RigBinaryUart(1024,2));
 assert(rig_result.samples==1024&&requests==1088&&retries==64&&tag_wraps==4&&exits==1&&!drive);
 for(uint8_t m=11;m<=14;m++){
  reset(m);assert(!RigBinaryUart(32,2)&&exits==1&&!drive);
  assert(rig_result.samples<32);
 }
 puts("PASS endpoint client: 1024 alternating requests, 64 exact cached retries, four tag wraps; reject CRC/tag/replay changes and timeout");
#endif
#ifdef RIG_BENCH_FLOW
 reset(20);assert(RigBinaryUart(128,3));assert(rig_result.samples==128&&rig_flow_peak<=31&&rig_flow_stops>=256&&exits==1&&!drive&&!uart_rx_pause_level);
 for(uint8_t fault=21;fault<=24;fault++){
  reset(fault);assert(!RigBinaryUart(8,3)&&exits==1&&!drive&&!uart_rx_pause_level);
 }
 puts("PASS ISR-flow bench policy: fragmented escaped replies, bounded queues, stopped delivery; reject excess occupancy, pause leak, wrong payload, missing remainder");
#endif
 puts("PASS binary UART: PA7 entry/exit, escaped echo comparison, tail measurement, corruption, timeout and over-bound failure");
}
