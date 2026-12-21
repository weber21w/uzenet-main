#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
u8 s240_workspace[2048];
struct {struct{u8 data[26],count,flags;}rx;u16 tx,started,since;u8 phase,ready,tail,reserve,tag,pending,length,pos;} serial;
#define gn_phase s240_workspace[1117]
#define gn_reply s240_workspace[1118]
#define gn_prefix s240_workspace[1279]
#define gn_hero s240_workspace[1373]
#define gn_control s240_workspace[1374]
#define gn_offset (*(u16*)(s240_workspace+1629))
#define gn_last_reply (*(u16*)(s240_workspace+1885))
#define net_boot serial.tag
#define net_position serial.pos
#define net_matched serial.rx.count
#define net_ready serial.ready
#define net_since serial.since
u8 link_state,link_error,player_count,view_player,player_class,gauntlet_online,gauntlet_demo,input_latched;
u16 link_frame,local_input[3];
u8 save_pending;
#define SAVE_WAITING (save_pending==2)
#define SAVE_JOINED() (save_pending=0)
enum {N_OFF,N_BOOT,N_ENTRY,N_FORMAT,N_CAPS,N_START,N_MATCH,N_READY,N_INPUT,N_JOIN_BEGIN,N_JOIN_DATA,N_JOIN_FINISH,N_NAME,N_BARRIER,N_FAILED,N_LOAD,N_REBUILD,N_RESTORE,N_PREPARE};
enum {UM_READY=6,UM_JOINING=8,UM_REPLY=0xb1,UM_OOB=64,UM_OK=128,UM_NAME_FORMAT=28,UM_JOIN=26,UM_START=1,UM_POLL=2,UM_EXCHANGE=3,UM_DISPLAY_NAME=30,UM_BARRIER=22};
#define NET_DELAY 2
#define gn_size local_input[2]
#define EMU_HINT_UZELINK 0
#define EMU_HINT_ESP8266 1
static u8 trace[64],length,read_ok,idle;
static void log(u8 tag,u8 value){trace[length++]=tag;trace[length++]=value;}
void LinkInit(void){log(1,0);link_state=0;gn_phase=0;input_latched=0;view_player=0;}
void EmulatorHint(u8 a,u8 b){log(2,a);log(3,b);}
void NetEmulatorHints(void){EmulatorHint(0,0);EmulatorHint(1,1);}
u16 Now(void){log(4,0);return 53421;}
void Baud(u16 rate){log(5,rate);log(6,rate>>8);}
void Pump(void){log(7,0);}
u8 Idle(void){return !(serial.pending|serial.length);}
void Fail(u8 code){log(9,code);gn_phase=N_FAILED;link_error=code;link_state=4;}
void JoinBegin(void){log(10,0);gn_phase=N_PREPARE;link_state=2;gn_offset=0;}
void LinkJoined(const u8*p,u8 n){log(11,n);if(n)log(12,*p);}
void DropSample(void){log(13,0);if(gn_prefix)--gn_prefix;else if(input_latched){--input_latched;local_input[0]=local_input[1];local_input[1]=local_input[2];}}
u8 JoinRead(void){log(14,0);return read_ok;}
void LinkJoinProgress(u8 n){log(15,n);}
u8 JoinAdvance(void){gn_offset+=16;if(!(gn_offset&255))LinkJoinProgress(gn_offset/(gn_size/99+1));return gn_offset==gn_size;}
void LinkResume(void){log(16,0);}
void SendOperation(u8 op){log(17,op);}
void um_flow(void *s,u8 free){(void)s;log(18,free);}
#include "reference/net_policy.c"
extern u8 LinkTick(u16*,u16*);
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void init(u16 n){
 memset(&serial,0,sizeof serial);length=0;
 gn_phase=n%19;gn_reply=(n>>4)%27;serial.length=(n%17)==0;serial.phase=(n>>3)%8;
 serial.rx.data[0]=(n%19)?UM_REPLY:0;serial.rx.data[2]=(n%13)==0?0:(n%11)==0?8:128;
 serial.rx.data[3]=(n>>5)%4;serial.rx.data[4]=(n>>6)%17;serial.rx.data[5]=2;serial.rx.data[6]=0x70;
 gn_prefix=n%4;gn_control=(n>>4)&1;gn_hero=3;gn_offset=(n&63)*512+((n&64)?0:16);gn_last_reply=123;
 link_state=(n>>4)%5;link_error=0;player_count=1+(n&1);view_player=(n>>3)&1;player_class=2;
 save_pending=(n>>5)%3;gauntlet_online=(n%7)!=0;gauntlet_demo=(n%29)==0;input_latched=(n>>2)%4;link_frame=65535;
 local_input[0]=0x1234;local_input[1]=0x4567;local_input[2]=0x89ab;read_ok=n&1;idle=(n%5)!=0;
 DDRD=255;DDRA=PORTA=0;
}
static void snapshot(u8*out,u16 a,u16 b,u8 result){
 u8 bytes[]={save_pending,gn_phase,gn_reply,gn_prefix,gn_control,gn_hero,gn_offset,gn_offset>>8,gn_last_reply,gn_last_reply>>8,link_state,link_error,input_latched,view_player,link_frame,link_frame>>8,DDRD,DDRA,PORTA,a,a>>8,b,b>>8,result};
 memcpy(out,bytes,sizeof bytes);memcpy(out+sizeof bytes,local_input,6);memcpy(out+sizeof bytes+6,&serial,sizeof serial);
}
int main(void){
 for(u16 n=0;n<8192;++n){
  u8 expected[72],actual[72],effects[64];u16 a=0x5678,b=0x1234;
  init(n);u8 result=LinkTickReference(&a,&b),count=length;snapshot(expected,a,b,result);memcpy(effects,trace,count);
  init(n);a=0x5678;b=0x1234;result=LinkTick(&a,&b);snapshot(actual,a,b,result);
  CHECK(!memcmp(expected,actual,sizeof actual));CHECK(count==length);CHECK(!memcmp(effects,trace,count));++cases;
 }
 passed=1;test_done();for(;;);
}
