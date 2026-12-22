#include <avr/pgmspace.h>
#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
u8 ram[JOUST7800_RAM_SIZE],joust_network_phase;
struct {u8 before[4],data[57],after[4];} state __attribute__((section(".bss.setup_request_state")));
__asm__(".global net\n.set net,state+4");
#define net state.data
struct {u8 before[4],data[64],after[4];} workspace;
extern const u8 JoustNet_Config[25] PROGMEM,RefConfig[25] PROGMEM;
extern void JoustNet_SetupRequest(void),RefSetupRequest(void);
volatile u8 setup_request_result,setup_request_error,setup_request_marker;
volatile u16 setup_request_case;
static u8 expected_ram[JOUST7800_RAM_SIZE],expected_state[sizeof state],expected_workspace[sizeof workspace],trace[2][12],expected_trace[2][12],count,seen;
static void event(u8 kind,u8 phase,u8 op,u8 n){
 if(count>=2){setup_request_error=1;return;}
 u8 *p=trace[count++];p[0]=kind;p[1]=phase;p[2]=op;p[3]=n;p[4]=joust_network_phase;p[5]=net[44];p[6]=net[54];p[7]=R8(Difficulty);p[8]=net[45];p[9]=net[46];p[10]=net[39];p[11]=net[40];
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 *JoustNet_Workspace(void){
 event(1,0,0,0);
 if(setup_request_case&128){net[44]^=12;net[54]^=8;W8(Difficulty,R8(Difficulty)^165);joust_network_phase^=77;net[39]=5;net[40]=3;}
 return workspace.data+((setup_request_case&512)?32:0);
}
bool JoustNet_Request(u8 phase,u8 op,u8 n){
 event(2,phase,op,n);net[44]=op;if(setup_request_case&256)joust_network_phase=phase;return (setup_request_case&256)!=0;
}
bool JoustNet_SendRequest(u8 phase,u8 op,u8 n,u8 *body){
 if(body!=workspace.data+((setup_request_case&512)?32:0))setup_request_error=2;
 event(3,phase,op,n);body[2]=op;if(setup_request_case&256)joust_network_phase=phase;return (setup_request_case&256)!=0;
}
static void reset(void){
 const u8 phases[]={29,0,30,255},ops[]={12,0,28,42};
 count=0;memset(trace,0,sizeof trace);memset(state.before,165,4);memset(state.after,90,4);memset(&workspace,60,sizeof workspace);
 for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+setup_request_case);
 for(u8 i=0;i<57;i++)net[i]=i*13+setup_request_case;
 joust_network_phase=phases[setup_request_case&3];net[44]=ops[(setup_request_case>>2)&3];net[54]=(setup_request_case&16)?8:0;
 net[39]=(setup_request_case&32)?(u8)((setup_request_case>>8)|1):0;
 net[40]=(setup_request_case&64)?(u8)((setup_request_case>>7)|1):0;
 W8(Difficulty,setup_request_case>>4);
}
int main(void){
 for(u8 i=0;i<25;i++)if(pgm_read_byte(JoustNet_Config+i)!=pgm_read_byte(RefConfig+i)){setup_request_error=4;setup_request_result=0x5a;for(;;){}}
 for(setup_request_case=0;setup_request_case<16384;setup_request_case++){
 reset();setup_request_marker=1;JoustNet_SetupRequest();setup_request_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 memcpy(expected_ram,ram,sizeof ram);memcpy(expected_state,&state,sizeof state);memcpy(expected_workspace,&workspace,sizeof workspace);memcpy(expected_trace,trace,sizeof trace);
 u8 phase=joust_network_phase,saved_count=count;
 if(count==2){if(trace[1][2]==28)seen|=1;else if(trace[1][2]==42)seen|=2;else if(trace[1][2]==1)seen|=4;}
 reset();setup_request_marker=3;RefSetupRequest();setup_request_marker=4;
 if(setup_request_error || zero || phase!=joust_network_phase || saved_count!=count || memcmp(expected_ram,ram,sizeof ram) || memcmp(expected_state,&state,sizeof state) || memcmp(expected_workspace,&workspace,sizeof workspace) || memcmp(expected_trace,trace,sizeof trace)){
 setup_request_error=3;setup_request_result=0x5a;for(;;){}
 }
 }
 if(seen!=7){setup_request_error=5;setup_request_result=0x5a;for(;;){}}
 setup_request_result=0xa5;for(;;){}
}
