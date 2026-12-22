#include "joust_net.h"
#include "tools/native_net_queries_avr.h"
#include <string.h>
u8 net[JN_STATE_SIZE],joust_network_phase,joust_frontend_mode;
u16 joust_network_frame;
volatile u8 step_result,step_error,step_marker,step_zero;
volatile u32 step_case;
static u16 clock_value;
static u8 clock_calls;
extern void JoustNet_CompleteStep(void),RefStep(void),StepInvoke(void (*)(void));
__asm__(".section .text.StepInvoke,\"ax\",@progbits\n.global StepInvoke\n.type StepInvoke,@function\nStepInvoke:\nmovw r30,r24\nicall\nsts step_zero,r1\nret\n.size StepInvoke,.-StepInvoke\n");
u16 GetVsyncCounter(void){
 clock_calls++;
 if(joust_network_phase!=JN_HASH || net[JN_SUM1]!=1 || net[JN_SUM1+1] || net[JN_SUM2] || net[JN_SUM2+1] || net[JN_CURSOR] || net[JN_CURSOR+1])step_error=1;
 if(clock_value&1)net[17]^=0xa5;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
 return clock_value;
}
static u8 before[JN_STATE_SIZE],after[JN_STATE_SIZE];
static u8 check(void){
 for(u8 i=0;i<sizeof net;i++)net[i]=(u8)(i*37+(u8)clock_value);
 memcpy(before,net,sizeof net);u8 phase=joust_network_phase,mode=joust_frontend_mode;
 u16 frame=joust_network_frame;
 clock_calls=0;step_marker=1;StepInvoke(JoustNet_CompleteStep);step_marker=2;
 u8 actual_phase=joust_network_phase;
 if(step_zero || clock_calls!=(!(frame&63)) || frame!=joust_network_frame || mode!=joust_frontend_mode)step_error=2;
 memcpy(after,net,sizeof net);memcpy(net,before,sizeof net);joust_network_phase=phase;
 clock_calls=0;step_marker=3;StepInvoke(RefStep);step_marker=4;
 if(step_zero || clock_calls!=(!(frame&63)) || frame!=joust_network_frame || mode!=joust_frontend_mode || actual_phase!=joust_network_phase || memcmp(after,net,sizeof net))step_error=3;
 step_case++;return !step_error;
}
int main(void){
 for(u32 frame=0;frame<65536UL;frame++)for(u8 variant=0;variant<4;variant++){
  joust_network_frame=frame;joust_frontend_mode=(variant&1?3:0)|(variant&2?252:0);
  clock_value=(u16)(frame*73+variant);joust_network_phase=frame;if(!check())goto bad;
 }
 for(u16 mode=0;mode<256;mode++)for(u16 low=0;low<256;low++){
  joust_frontend_mode=mode;joust_network_frame=((u16)(u8)(mode*73)<<8)|low;
  clock_value=(u16)(mode*257+low);joust_network_phase=low;if(!check())goto bad;
 }
 for(u32 clock=0;clock<65536UL;clock++){
  clock_value=clock;joust_network_frame=(u16)(clock<<6);joust_frontend_mode=clock>>8;joust_network_phase=clock;
  if(!check())goto bad;
 }
 step_result=0xa5;for(;;){}
bad:step_result=0x5a;for(;;){}
}
