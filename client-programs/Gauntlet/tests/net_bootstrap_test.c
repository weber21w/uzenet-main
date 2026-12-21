#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "un_minimal.h"
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;
u8 s240_workspace[2048];UnMinimal serial;
#define gn_phase s240_workspace[1117]
#define gn_last_reply (*(u16*)(s240_workspace+1885))
#define net_boot serial.tag
#define net_position serial.pos
#define net_matched serial.rx.count
#define net_ready serial.ready
#define net_since serial.since
#define N_ENTRY 2
static u16 now,effects;static u8 rxpos,rxlen,txleft,idle;
static void record(u8 b){effects=(effects<<5)|(effects>>11);effects^=b;}
static void event(u8 tag,u16 v){record(tag);record(v);record(v>>8);}
u16 Now(void){event(1,now);return now;}
void Fail(u8 code){event(2,code);gn_phase=14;}
s16 GnUartRead(void){event(3,rxpos);return rxpos==rxlen?-1:pgm_read_byte(PSTR("x\r\nOK\r\n>\r\r\nOK\r\ny\r\nOK\r\n>\r\nOK\r\n\r\n")+rxpos++);}
u8 GnUartTxIdle(void){event(4,idle);return idle;}
void Baud(u16 rate){event(5,rate);}
void um_start(UnMinimal*s,u16 stamp,u8 tail,u8 hardware){event(6,s==&serial);event(7,stamp);event(8,tail);event(9,hardware);}
u8 um_write(u8 byte){event(10,byte);if(!txleft)return 0;--txleft;return 1;}
#include "reference/net_bootstrap.c"
extern void Bootstrap(void);
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();for(;;);}}while(0)
static void init(u16 seed){
 memset(&serial,0,sizeof serial);effects=rxpos=0;gn_phase=1;gn_last_reply=987;
 net_boot=seed%8;net_position=seed%3;net_matched=(seed/7)%4;net_ready=(seed/8)&1;
 now=seed*13;net_since=now-(seed%12==0?5001:seed%12==1?1104:seed%12==2?1105:seed%12==3?101:seed%12==4?102:seed%12==5?5000:seed*7%6000);
 idle=(seed/16)&1;rxlen=(seed/32)%33;txleft=seed%28;
}
int main(void){for(u16 seed=0;seed<8192;++seed){
 init(seed);BootstrapReference();UnMinimal expected=serial;u16 trace=effects,last=gn_last_reply;u8 phase=gn_phase,r=rxpos,t=txleft;
 init(seed);Bootstrap();CHECK(!memcmp(&serial,&expected,sizeof serial));CHECK(trace==effects&&last==gn_last_reply&&phase==gn_phase&&r==rxpos&&t==txleft);++cases;
 }passed=1;test_done();for(;;);}
