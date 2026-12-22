#include "joust_net.h"
#include "tools/native_net_queries_avr.h"
#include <string.h>
u8 net[JN_STATE_SIZE],joust_network_phase;
volatile u8 query_result,query_error,query_marker,query_raw,query_high,query_zero;
volatile u32 query_case;
extern bool RefPlaying(void);
extern u8 RefPhase(void);
extern void QueryInvoke(u8 (*fn)(void));
__asm__(".section .text.QueryInvoke,\"ax\",@progbits\n.global QueryInvoke\n.type QueryInvoke,@function\nQueryInvoke:\nmovw r30,r24\nicall\nsts query_raw,r24\nsts query_high,r25\nsts query_zero,r1\nret\n.size QueryInvoke,.-QueryInvoke\n");
static u8 before[JN_STATE_SIZE];
static void check(u8 playing){
 memcpy(before,net,sizeof net);u8 phase=joust_network_phase;
 query_marker=1;QueryInvoke(playing?(u8 (*)(void))JoustNet_Playing:JoustNet_Phase);query_marker=2;
 u8 actual=query_raw;
 if(query_zero || (playing && (query_high || actual>1)) || phase!=joust_network_phase || memcmp(before,net,sizeof net))query_error=1;
 query_marker=3;QueryInvoke(playing?(u8 (*)(void))RefPlaying:RefPhase);query_marker=4;
 if(query_zero || actual!=query_raw || phase!=joust_network_phase || memcmp(before,net,sizeof net))query_error=2;
 query_case++;
 if(query_error){query_result=0x5a;for(;;){}}
}
int main(void){
 for(u8 i=0;i<sizeof net;i++)net[i]=(u8)(i*37+19);
 for(u16 phase=0;phase<256;phase++)for(u16 flags=0;flags<256;flags++){
  joust_network_phase=phase;net[JN_SCORE_FLAGS]=flags;check(1);
 }
 /* Every raw pending/length combination at the only phase that reads it. */
 joust_network_phase=JNET_ROOM;
 for(u16 pending=0;pending<256;pending++)for(u16 length=0;length<256;length++){
  net[JN_SERIAL_PENDING]=pending;net[JN_SERIAL_LENGTH]=length;check(0);
 }
 /* Every raw phase, including unknown values, with idle and busy variants. */
 for(u16 phase=0;phase<256;phase++)for(u8 variant=0;variant<4;variant++){
  joust_network_phase=phase;net[JN_SERIAL_PENDING]=(variant&1)?128:0;net[JN_SERIAL_LENGTH]=(variant&2)?255:0;check(0);
 }
 query_result=0xa5;for(;;){}
}
