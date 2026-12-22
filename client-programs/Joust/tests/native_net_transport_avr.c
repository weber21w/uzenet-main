#include <avr/io.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
typedef uint8_t u8;
u8 net[57],joust_network_phase,joust_frontend_mode;
static u8 workspace[152];
struct {u8 before[4],data[26],after[4];} packet;
volatile u8 transport_result,transport_error,transport_marker;
volatile uint16_t transport_case;
static u8 expected_net[57],expected_workspace[152],expected_packet[sizeof packet],trace[24],expected_trace[24],count;
extern bool JoustNet_SendRequest(u8,u8,u8,u8*),JoustNet_Request(u8,u8,u8),RefSend(u8,u8,u8,u8*),RefRequest(u8,u8,u8);
extern void JoustNet_Fail(void),RefFail(void);
static void event(u8 kind,u8 arg){
 if(count>=3){transport_error=1;return;}
 u8 *p=trace+count++*8;p[0]=kind;p[1]=arg;p[2]=joust_network_phase;p[3]=net[30];p[4]=net[31];p[5]=net[54];p[6]=joust_frontend_mode;p[7]=UCSR0B;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 um_request(void *state,u8 *body,u8 n){
 if(state!=net || body[2]!=(u8)(transport_case*37) || n!=(transport_case%23) || body!=(transport_case%3==2?net+42:packet.data))transport_error=2;
 event(1,n);body[0]^=137;net[30]^=33;net[31]^=81;joust_network_phase^=77;
 return (transport_case&4)?(u8)((transport_case>>3)|1):0;
}
void um_flow(void *state,u8 free){
 if(state!=net || free)transport_error=3;
 event(2,free);
 if(transport_case&256){net[54]^=8;joust_frontend_mode^=8;}
}
uint16_t GetVsyncCounter(void){event(3,0);return transport_case*7919u;}
u8 *JoustNet_Workspace(void){event(4,0);return workspace;}
static void reset(void){
 count=0;memset(trace,0,sizeof trace);
 for(u8 i=0;i<57;i++)net[i]=i*13+transport_case;
 for(u8 i=0;i<152;i++)workspace[i]=i*7+transport_case;
 memset(&packet,165,sizeof packet);
 for(u8 i=0;i<26;i++)packet.data[i]=i*17+transport_case;
 joust_network_phase=transport_case>>3;joust_frontend_mode=(transport_case>>5)%10;
 UCSR0B=transport_case;DDRA=transport_case>>2;PORTA=transport_case>>4;
}
static __attribute__((noinline)) u8 invokeAsm(void){
 u8 phase=transport_case>>5,op=transport_case*37,n=transport_case%23;
 switch(transport_case%3){
 case 0:JoustNet_Fail();return 0;
 case 1:return JoustNet_SendRequest(phase,op,n,packet.data);
 default:return JoustNet_Request(phase,op,n);
 }
}
static __attribute__((noinline)) u8 invokeRef(void){
 u8 phase=transport_case>>5,op=transport_case*37,n=transport_case%23;
 switch(transport_case%3){
 case 0:RefFail();return 0;
 case 1:return RefSend(phase,op,n,packet.data);
 default:return RefRequest(phase,op,n);
 }
}
int main(void){
 for(transport_case=0;transport_case<8192;transport_case++){
 reset();transport_marker=1;u8 a=invokeAsm();transport_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 memcpy(expected_net,net,sizeof net);memcpy(expected_workspace,workspace,sizeof workspace);memcpy(expected_packet,&packet,sizeof packet);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,mode=joust_frontend_mode,uart=UCSR0B,ddr=DDRA,port=PORTA,saved_count=count;
 reset();transport_marker=3;u8 b=invokeRef();transport_marker=4;
 if(transport_error || zero || a!=b || phase!=joust_network_phase || mode!=joust_frontend_mode || uart!=UCSR0B || ddr!=DDRA || port!=PORTA || saved_count!=count || memcmp(expected_net,net,sizeof net) || memcmp(expected_workspace,workspace,sizeof workspace) || memcmp(expected_packet,&packet,sizeof packet) || memcmp(expected_trace,trace,sizeof trace)){
 transport_error|=128;transport_result=0x5a;for(;;){}
 }
 }
 transport_result=0xa5;for(;;){}
}
