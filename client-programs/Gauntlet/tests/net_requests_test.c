#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "../network/compat.h"
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "un_minimal.h"
u8 s240_workspace[2048],view_player,input_latched;
UnMinimal serial;u16 local_input[3];
#define gn_phase s240_workspace[1117]
#define gn_operation s240_workspace[1535]
#define gn_offset (*(u16*)(s240_workspace+1629))
#define net_body serial.rx.data
#define net_since serial.since
#define gn_size local_input[2]
#define NET_DELAY 2
enum {N_OFF,N_BOOT,N_ENTRY,N_FORMAT,N_CAPS,N_START,N_MATCH,N_READY,N_INPUT,N_JOIN_BEGIN,N_JOIN_DATA,N_JOIN_FINISH,N_NAME,N_BARRIER,N_FAILED,N_LOAD,N_REBUILD,N_RESTORE,N_PREPARE};
static u8 accepted,calls,request_size;
u16 Now(void){++calls;return 53421;}
static u8 Idle(void){return !(serial.pending|serial.length);}
u8 um_request(UnMinimal*s,u8*body,u8 size){++calls;request_size=size;return s==&serial&&body==net_body&&accepted;}
void JoinWrite(void){++calls;for(u8 i=0;i<16;++i)net_body[5+i]=gn_offset+i;}
static u8 Request(u8 op,u8 n){if(!Idle())return 0;net_body[2]=op;if(!um_request(&serial,net_body,n))return 0;gn_operation=op;net_since=Now();return 1;}
#include "reference/net_requests.c"
extern void SendOperation(u8);
extern u32 StateAddress(u16);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();for(;;);}}while(0)
static void init(u16 seed){
 memset(&serial,0xa5,sizeof serial);serial.pending=(seed%5)==0;serial.length=(seed%7)==0;gn_operation=0;
 gn_phase=(seed/17)%19;gn_offset=seed*16;view_player=seed&1;input_latched=1+seed%3;
 local_input[0]=0x1234;local_input[1]=0x5678;local_input[2]=0xabcd;accepted=!!(seed&2);calls=0;request_size=255;
}
int main(void){
 for(u16 seed=0;seed<4096;++seed){
  u8 op=seed%41;init(seed);SendOperationReference(op);UnMinimal expect=serial;u8 operation=gn_operation,count=calls,n=request_size;
  init(seed);SendOperation(op);CHECK(!memcmp(&serial,&expect,sizeof serial));CHECK(gn_operation==operation&&calls==count&&request_size==n);++cases;
 }
 u16 at=0;do{CHECK(StateAddress(at)==StateAddressReference(at));++cases;}while(++at);
 passed=1;test_done();for(;;);
}
