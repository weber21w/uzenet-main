#include <string.h>
#include "joust_prediction.h"
struct __attribute__((packed)) {u8 prefix[52],status,pad[2];u16 preview;} net;
volatile u8 net_preview_result,net_preview_marker;
volatile u16 net_preview_case;
static u8 expected[sizeof net],input[4],saved[4],playing;
extern u8 JoustNet_Preview(u8,u8*),RefNetPreview(u8,u8*);
bool JoustNet_Playing(void){
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
 return playing;
}
static void reset(void){
 for(u8 i=0;i<sizeof net;i++)((u8*)&net)[i]=net_preview_case+i*13;
 net.preview=net_preview_case;net.status=(u8)((net_preview_case>>3)^net_preview_case);
 playing=(net_preview_case&31)!=31;memset(input,165,sizeof input);
}
int main(void){
 for(net_preview_case=0;;net_preview_case++){
  u8 raw=(u8)((net_preview_case>>4)^net_preview_case);
  reset();net_preview_marker=1;u8 a=JoustNet_Preview(raw,input+1);net_preview_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(expected,&net,sizeof net);memcpy(saved,input,4);
  reset();net_preview_marker=3;u8 b=RefNetPreview(raw,input+1);net_preview_marker=4;
  if(zero || a!=b || memcmp(expected,&net,sizeof net) || memcmp(saved,input,4)){net_preview_result=0x5a;for(;;){}}
  if(net_preview_case==65535)break;
 }
 net_preview_result=0xa5;for(;;){}
}
