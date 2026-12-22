#include "joust_net.h"
#include "tools/native_net_queries_avr.h"
#include <string.h>
u8 net[JN_STATE_SIZE],joust_network_phase;
volatile u8 inputs_result,inputs_error,inputs_marker,inputs_ok,inputs_p0,inputs_p1,inputs_zero;
volatile u32 inputs_case;
static u8 pump_mode,pump_count,local;
extern bool RefInputs(u8,u8 *,u8 *);
extern void InputsInvoke(void);
__asm__(".section .text.InputsInvoke,\"ax\",@progbits\n.global InputsInvoke\n.type InputsInvoke,@function\nInputsInvoke:\ncall JoustNet_ReadInputs\nsts inputs_ok,r24\nsts inputs_p0,r18\nsts inputs_p1,r20\nsts inputs_zero,r1\nret\n.size InputsInvoke,.-InputsInvoke\n");
void JoustNet_Pump(void){
 pump_count++;
 if(pump_mode&1){joust_network_phase=JN_RUN;net[JN_SERIAL_PENDING]=net[JN_SERIAL_LENGTH]=0;}
 if(pump_mode&2){net[JN_RX_INPUT0]^=0xa5;net[JN_RX_INPUT1]+=37;net[17]^=0x5a;}
 if(pump_mode&4){joust_network_phase=JN_RUN;net[JN_SERIAL_LENGTH]=128;}
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static u8 before[JN_STATE_SIZE],after[JN_STATE_SIZE];
static u8 check(void){
 memcpy(before,net,sizeof net);u8 phase=joust_network_phase;
 pump_count=0;inputs_marker=1;InputsInvoke();inputs_marker=2;
 u8 ok=inputs_ok,a=inputs_p0,b=inputs_p1,actual_phase=joust_network_phase;
 if(inputs_zero || ok>1 || pump_count!=1)inputs_error=1;
 memcpy(after,net,sizeof net);memcpy(net,before,sizeof net);joust_network_phase=phase;
 u8 out[4]={91,165,90,73};pump_count=0;
 inputs_marker=3;bool expected=RefInputs(local,out+1,out+2);inputs_marker=4;
 if(expected!=ok || pump_count!=1 || actual_phase!=joust_network_phase || memcmp(after,net,sizeof net))inputs_error=2;
 if(out[0]!=91 || out[3]!=73 || (ok?(a!=out[1] || b!=out[2]):(out[1]!=165 || out[2]!=90)))inputs_error=3;
 inputs_case++;return !inputs_error;
}
int main(void){
 for(u8 i=0;i<sizeof net;i++)net[i]=i*37+19;
 pump_mode=0;
 for(u16 a=0;a<256;a++)for(u16 b=0;b<256;b++){
  joust_network_phase=JN_RUN;net[JN_SERIAL_PENDING]=net[JN_SERIAL_LENGTH]=0;
  net[JN_RX_INPUT0]=a;net[JN_RX_INPUT1]=b;local=a^b;if(!check())goto bad;
 }
 for(u16 pending=0;pending<256;pending++)for(u16 length=0;length<256;length++){
  joust_network_phase=JN_RUN;net[JN_SERIAL_PENDING]=pending;net[JN_SERIAL_LENGTH]=length;local=pending+length;if(!check())goto bad;
 }
 for(u16 phase=0;phase<256;phase++)for(pump_mode=0;pump_mode<8;pump_mode++){
  joust_network_phase=phase;net[JN_SERIAL_PENDING]=phase&1?128:0;net[JN_SERIAL_LENGTH]=phase&2?255:0;
  net[JN_RX_INPUT0]=phase*73;net[JN_RX_INPUT1]=phase*37;local=phase;if(!check())goto bad;
 }
 inputs_result=0xa5;for(;;){}
bad:inputs_result=0x5a;for(;;){}
}
