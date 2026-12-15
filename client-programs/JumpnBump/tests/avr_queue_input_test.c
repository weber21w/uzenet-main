#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include "un_minimal.h"
#ifndef UART_TX_BUFFER_SIZE
#define UART_TX_BUFFER_SIZE 64
#endif
#define MASK (UART_TX_BUFFER_SIZE-1u)
volatile uint8_t core_result,uart_tx_head,uart_tx_tail,queue_return;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t queue_storage[UART_TX_BUFFER_SIZE+18];
uint8_t expected[UART_TX_BUFFER_SIZE+18];
volatile uint8_t audit_live,expected_head,expected_result;
extern uint8_t JnbQueueInput(uint8_t,uint8_t,uint16_t);
extern uint8_t JnbExpandPads(uint16_t,uint8_t *);
extern uint8_t CheckQueueInputAbi(uint8_t,uint8_t,uint16_t);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
extern uint16_t JnbMeasureCoreCall(void (*)(void),uint16_t,uint16_t,uint16_t);
static uint8_t frame[20],length;
static uint16_t epoch;
static uint8_t pad,slot,head,credit;
static const uint16_t edges[]={0,1,0x7d,0x7e,0x7d7d,0x7d7e,0x7e7d,0xffff};
static void fail(uint8_t code){core_result=code;for(;;);}
static uint8_t crc(uint8_t c,uint8_t b){
 c^=b;for(uint8_t i=0;i<8;i++)c=(c<<1)^((c&128)?7:0);return c;
}
static void byte(uint8_t b){
 if(b==0x7d || b==0x7e){frame[length++]=0x7d;b^=32;}
 frame[length++]=b;
}
static void prepare(void){
 uint8_t body[15]={0x31,(uint8_t)epoch,(uint8_t)(epoch>>8),slot};body[10]=pad;
 uint8_t c=0;for(uint8_t k=0;k<14;k++)c=crc(c,body[k]);body[14]=c;
 length=0;frame[length++]=0x7e;
 for(uint8_t k=0;k<15;k++)byte(body[k]);frame[length++]=0x7e;
 for(uint16_t k=0;k<sizeof queue_storage;k++)expected[k]=queue_storage[k]=(uint8_t)(k*13+core_cases*7);
 uart_tx_head=head;uart_tx_tail=(head+credit+1u)&MASK;
 expected_result=credit>=length;expected_head=head;
 if(expected_result)for(uint8_t k=0;k<length;k++){
  expected[7+expected_head]=frame[k];expected_head=(expected_head+1u)&MASK;
 }
}
static void check(void){
 prepare();audit_live=1;
 if(!CheckQueueInputAbi(pad,1u<<slot,epoch))fail(1);
 audit_live=0;
 if(queue_return!=expected_result || uart_tx_head!=expected_head ||
    uart_tx_tail!=((head+credit+1u)&MASK) || memcmp(queue_storage,expected,sizeof expected))fail(2);
 core_cases++;
}
uint8_t um_write(uint8_t b){
 uint8_t next=(uart_tx_head+1u)&MASK;if(next==uart_tx_tail)return 0;
 queue_storage[7+uart_tx_head]=b;uart_tx_head=next;return 1;
}
static __attribute__((noinline)) uint8_t ReferenceQueue(uint8_t p,uint8_t mask,uint16_t e){
 uint8_t free=(uart_tx_tail-uart_tx_head-1u)&MASK;if(free<17)return 0;
 UnMinimal packet;uint8_t *v=(uint8_t *)(void *)&packet;
 memset(v+3,0,11);v[3]=mask==1?0:mask==2?1:mask==4?2:3;v[10]=p;
 packet.phase=UM_READY;packet.pending=packet.length=0;
 um_snapshot(&packet,v,11,e);
 uint8_t need=17u+((uint8_t)(v[1]-0x7d)<2u)+((uint8_t)(v[2]-0x7d)<2u)+((uint8_t)(v[14]-0x7d)<2u);
 if(((uart_tx_tail-uart_tx_head-1u)&MASK)<need)return 0;
 um_poll(&packet,0,32);return 1;
}
static uint8_t out[6];
static __attribute__((noinline)) uint8_t ReferenceExpand(uint16_t packed,uint8_t *p){
 for(uint8_t i=0;i<4;i++){
  uint8_t v=(packed>>(i*4))&7;p[i]=0;
  if(v&1)p[i]|=64;if(v&2)p[i]|=128;if(v&4)p[i]|=16;
 }
 return 1;
}
int main(void){
 TCCR1B=_BV(CS10);
 if(JnbExpandPads(0xffff,out+1)!=1)fail(8);
 for(uint32_t e=0;e<65536;e++)for(slot=0;slot<4;slot++){
  epoch=e;pad=(e^(e>>8)^slot)&7;head=(e*13+slot)&MASK;credit=MASK;check();
 }
 for(uint16_t h=0;h<UART_TX_BUFFER_SIZE;h++)for(uint16_t f=0;f<UART_TX_BUFFER_SIZE;f++)for(uint8_t e=0;e<8;e++){
  head=h;credit=f;epoch=edges[e];pad=(h+f+e)&7;slot=(h+f+e)%4;check();
 }
 for(uint32_t packed=0;packed<65536;packed++){
  memset(out,0xa5,sizeof out);
  if(!JnbCheckCoreAbi((void (*)(void))JnbExpandPads,packed,(uint16_t)(out+1)))fail(3);
  if(out[0]!=0xa5 || out[5]!=0xa5)fail(4);
  for(uint8_t k=0;k<4;k++){
   uint8_t v=(packed>>(k*4))&7,want=((v&1)?64:0)|((v&2)?128:0)|((v&4)?16:0);
   if(out[k+1]!=want)fail(5);
  }
  core_cases++;
 }
 for(uint16_t k=0;k<4096;k++){
  epoch=edges[k&7];pad=k&7;slot=k%4;head=k&MASK;credit=MASK;prepare();
  core_clocks[0]+=JnbMeasureCoreCall((void (*)(void))JnbQueueInput,pad,1u<<slot,epoch);
  if(uart_tx_head!=expected_head || memcmp(queue_storage,expected,sizeof expected))fail(6);
  prepare();core_clocks[1]+=JnbMeasureCoreCall((void (*)(void))ReferenceQueue,pad,1u<<slot,epoch);
  if(uart_tx_head!=expected_head || memcmp(queue_storage,expected,sizeof expected))fail(7);
  core_clocks[2]+=JnbMeasureCoreCall((void (*)(void))JnbExpandPads,k,(uint16_t)(out+1),0);
  core_clocks[3]+=JnbMeasureCoreCall((void (*)(void))ReferenceExpand,k,(uint16_t)(out+1),0);
  core_cases++;
 }
 core_result=165;for(;;);
}
