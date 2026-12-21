"""Run production game/rollback C with mocked SPI and decoded ESP replies (WSL).

Transport framing is supplied by the shared UzeNet client; this tests the game
adapter, not Wi-Fi or the ESP firmware. Native state is packed like AVR state.
"""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'Barbarian.c').read_text()
header=(ROOT/'Barbarian.h').read_text()
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',header,re.S)[0]
defines='\n'.join(re.findall(r'^#define BARB_(?:PAD|SFX)_.*$',header,re.M))
net=(ROOT/'network/barbarian_net.inc').read_text()
net=re.sub(r'typedef char BarbNetUartLayout\[.*?;', '',net,flags=re.S)
net=net.replace('#include <util/atomic.h>','')
core=source[source.index('static void BarbarianSetOriginalDefaults'):source.index('static void BarbarianSdLoadSector')]
tick=source[source.index('BARB_NOINLINE void BarbarianTick'):source.index('static void BarbarianLoadSpritesToSpi(void){')]
prefix=r'''
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
typedef uint32_t u32;typedef int32_t s32;
#define BARB_NET 1
#include "data/platform-layout.h"
#define BARB_NOINLINE
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
static u16 read_word(const void *p){const u8 *b=p;return b[0]|((u16)b[1]<<8);}
#define pgm_read_word(p) read_word(p)
#define memcpy_P memcpy
#define ATOMIC_BLOCK(x) for(u8 once=1;once;once=0)
#define ATOMIC_RESTORESTATE 0
#define BARB_SPIROFF_SFX_DATA 65536UL
#define BARB_AUDIO_DATA_BYTES 50609UL
#define BARB_MAX_SIMUL_SFX 2
#define BARB_AUDIO_STAGE_SLOT_BYTES 12288
#define BARB_M748_RENDER_START 104
#define BARB_M748_RENDER_LINES 112
#define M74_CFG_ENABLE 1
#define BARB_DEBUG_FRAME_VSYNC_COUNTER 1
enum {BTN_UP=1,BTN_DOWN=2,BTN_LEFT=4,BTN_RIGHT=8,BTN_A=16,BTN_B=32,
 BTN_X=64,BTN_Y=128,BTN_START=256,BTN_SELECT=512,
 RXEN0=4,TXEN0=3,U2X0=1,UCSZ01=2,UCSZ00=1,PD3=3};
static u8 UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTD,DDRD,m74_config;
volatile u8 sync_phase,sync_pulse;
static u16 now,joy;
static u16 GetVsyncCounter(void){return now;}
static u16 ReadJoypad(u8 n){(void)n;return joy;}
static void WaitVsync(u8 n){now+=n;}
#pragma pack(push,1)
@STATE@
#pragma pack(pop)
@DEFINES@
typedef struct{u16 p1,p2;} BarbarianInput;
#include "barbarian_clock.h"
#include "network/barbarian_net.h"
UnUart un_uart;
static BarbarianState barb;
#include "platform/blade.inc"
static u8 spi[131072],canonical[256][4],mockOpcode,mockReply[26],mockLength,automatic;
static u8 replayCursor,replayEnd,mockHandshake;
static unsigned sounds,loads;
static void BarbarianMemClear(u8 *p,u16 n){memset(p,0,n);}
static void BarbarianMixPlayChannel(s8 c,u8 s,s8 l){(void)c;(void)s;(void)l;if(!barbNetReplaying)sounds++;}
static void BarbarianMixHaltChannel(s8 c){(void)c;if(!barbNetReplaying)sounds++;}
static void LoadBG(u8 scene){if(barbNetSimulating)BarbarianNetworkScene(scene);else loads++;}
static void BarbarianSpiReadBytes(u32 a,u8 *p,u8 n){assert(n<=32&&a+n<=sizeof(spi));memcpy(p,spi+a,n);}
static void BarbarianSpiWriteBytes(u32 a,const u8 *p,u8 n){assert(n<=32&&a+n<=sizeof(spi));memcpy(spi+a,p,n);}
void um_poll(UnMinimal *s,u16 t,u8 budget){(void)t;(void)budget;s->length=0;}
u8 um_request(UnMinimal *s,u8 *p,u8 n){(void)n;if(s->pending||s->length)return 0;mockOpcode=p[2];s->pending=1;s->length=1;return 1;}
u8 um_retry(UnMinimal *s){(void)s;return 1;}
void um_uart_flow(void){}
void um_flow(UnMinimal *s,u8 n){(void)s;(void)n;}
void um_abort(UnMinimal *s){s->phase=UM_IDLE;}
void um_start(UnMinimal *s,u16 t,u8 a,u8 b){(void)t;(void)a;(void)b;s->phase=UM_READY;}
u8 um_cancel(UnMinimal *s,u8 *p){(void)s;(void)p;return 0;}
u8 um_byte(UnMinimal *s,u8 b){(void)s;(void)b;return 0;}
u8 um_uart_read(void){
 if(mockHandshake&&un_uart.serial.phase==UM_ENTRY){mockHandshake=0;un_uart.serial.phase=UM_READY;return 0;}
 if(mockLength){u8 n=mockLength;mockLength=0;memcpy(un_uart.serial.rx.data,mockReply,n);un_uart.serial.pending=0;return n;}
 if(!automatic||!un_uart.serial.pending)return 0;
 u8 *v=un_uart.serial.rx.data;memset(v,0,26);v[0]=UM_REPLY;v[2]=UM_OK;
 u8 n=3;
 if(mockOpcode==UM_REPLAY_READ||mockOpcode==UM_REPLAY_NEXT){
  if(mockOpcode==UM_REPLAY_NEXT)replayCursor++;
  if(replayCursor!=replayEnd){n=8;v[3]=replayCursor;memcpy(v+4,canonical[replayCursor],4);}
 }
 un_uart.serial.pending=0;return n;
}
#include "data/source-round-reset.inc"
'''.replace('@STATE@',state).replace('@DEFINES@',defines)
driver=r'''
static void BarbarianInit(BarbarianState *g){BarbarianSetOriginalDefaults(g);}
NET
static void reset(void){
 memset(&barbNetwork,0,sizeof barbNetwork);memset(&un_uart,0,sizeof un_uart);
 BarbarianSetOriginalDefaults(&barb);barb.partie=2;barb.demo=barb.IA=0;barb.GOTOU=16;
 barbNetwork.scene=barbNetwork.loadedScene=2;barbNetwork.phase=UMP_RUN;
 un_uart.serial.phase=UM_READY;automatic=1;now=joy=sounds=loads=0;
}
static void reply(u8 phase,u8 n,u8 status,u8 a,u8 b){
 barbNetwork.phase=phase;memset(mockReply,0,sizeof mockReply);mockLength=n;
 mockReply[0]=UM_REPLY;mockReply[2]=status;mockReply[3]=a;mockReply[4]=b;
 BarbarianNetworkPoll();
}
int main(void){
 unsigned comparisons=0;
 bladeLevel[0]=1;bladeLevel[1]=2;BarbarianNetworkSnapshot(7,0);
 bladeLevel[0]=3;bladeLevel[1]=0;BarbarianNetworkSnapshot(7,1);
 assert(bladeLevel[0]==1&&bladeLevel[1]==2);
 reset();memcpy(barbNetwork.setup,barbNetConfig,sizeof barbNetConfig);
 automatic=0;barbNetwork.phase=UMP_ENTER;un_uart.serial.phase=UM_ENTRY;mockHandshake=1;
 BarbarianNetworkPoll();assert(un_uart.serial.phase==UM_READY&&!mockHandshake);
 BarbarianNetworkPoll();assert(barbNetwork.phase==UMP_CONNECT&&mockOpcode==UM_START);
 for(unsigned seed=1;seed<=48;seed++){
  reset();barb.randSeed=seed;u32 rng=seed;
  for(unsigned frame=0;frame<256;frame++){
   rng=rng*1664525UL+1013904223UL;
   canonical[frame][0]=(rng>>17)&31;canonical[frame][1]=0;
   canonical[frame][2]=(rng>>24)&31;canonical[frame][3]=0;
  }
  /* Warm gameplay up, then repair windows spanning uint8 frame wrap. */
  for(unsigned t=0;t<600;t++)BarbarianNetworkStep(canonical[t&255],0);
  for(unsigned depth=1;depth<=4;depth++)for(unsigned start=250;start<258;start++){
   BarbarianState initial=barb;u8 scene=barbNetwork.scene;u8 initialBlade[2];memcpy(initialBlade,bladeLevel,2);
   barbNetwork.frame=start;
   for(unsigned k=0;k<depth;k++)BarbarianNetworkStep(canonical[(start+k)&255],0);
   BarbarianState expected=barb;u32 hash=BarbarianNetworkHash();u8 expectedScene=barbNetwork.scene;u8 expectedBlade[2];memcpy(expectedBlade,bladeLevel,2);
   barb=initial;barbNetwork.scene=scene;barbNetwork.frame=start;memcpy(bladeLevel,initialBlade,2);
   const u8 predicted[4]={0,0,0,0};
   for(unsigned k=0;k<depth;k++)BarbarianNetworkStep(predicted,0);
   unsigned before=sounds;
   un_uart.serial.rx.data[3]=(u8)start;barbNetwork.resume=UMP_WAIT;
   replayCursor=start;replayEnd=start+depth;
   BarbarianNetworkRepair();
   assert(barbNetwork.phase==BN_NEXT&&barbNetwork.frame==(u8)(start+depth));
   assert(!memcmp(&barb,&expected,sizeof barb)&&barbNetwork.scene==expectedScene);
   assert(!memcmp(bladeLevel,expectedBlade,2));
   assert(BarbarianNetworkHash()==hash&&sounds==before&&loads==0);comparisons++;
  }
 }
 reset();barbNetwork.frame=2;
 reply(UMP_WAIT,5,UM_REPAIR,254,4);assert(barbNetwork.phase==BN_REPAIR);
 reply(UMP_WAIT,5,UM_REPAIR,253,5);assert(barbNetwork.phase==UMP_FAILED);
 reply(UMP_WAIT,5,UM_REPAIR,0,1);assert(barbNetwork.phase==UMP_FAILED);
 reply(UMP_WAIT,7,UM_OK,0,0);assert(barbNetwork.phase==UMP_RUN);
 reply(UMP_WAIT,2,UM_OK,0,0);assert(barbNetwork.phase==UMP_FAILED);
 reply(BN_CHECK,3,0,0,0);assert(barbNetwork.phase==BN_CHECK_DONE);
 reply(BN_CHECK,4,UM_ERROR,9,0);assert(barbNetwork.phase==UMP_FAILED&&barbNetwork.error==9);
 reset();un_uart.serial.length=1;BarbarianNetworkNext();assert(barbNetwork.phase==BN_NEXT);
 un_uart.serial.length=0;barbNetwork.sample=31;BarbarianNetworkNext();
 assert(barbNetwork.phase==UMP_WAIT&&un_uart.request[3]==31&&!barbNetwork.sample);
 reset();barbNetwork.checkDue=1;BarbarianNetworkNext();assert(barbNetwork.phase==BN_CHECK);
 assert(mockOpcode==UM_CHECK&&!barbNetwork.checkDue);
 BarbarianNetworkPoll();assert(barbNetwork.phase==BN_NEXT);
 reset();barbNetwork.scene=3;BarbarianNetworkPresent();assert(loads==1&&barbNetwork.loadedScene==3);
 BarbarianNetworkPresent();assert(loads==1);
 reset();u32 hash=BarbarianNetworkHash();barb.randSeed++;assert(hash!=BarbarianNetworkHash());
 printf("Network: %u rollback comparisons; 1..4-frame repairs, wrap, grant ownership, checks, scene fences passed\n",comparisons);
}
'''.replace('NET\n',net+'\n')
with tempfile.TemporaryDirectory(prefix='barbarian-net-') as d:
    c=Path(d)/'test.c';exe=Path(d)/'test'
    c.write_text(prefix+core+tick+driver)
    fw=Path('/mnt/c/uzenet-master/custom-firmware')
    subprocess.run(['gcc','-std=gnu99','-O1','-g','-fsanitize=undefined,address',
                    '-I'+str(ROOT),'-I'+str(ROOT/'default/net-kernel'),
                    '-I'+str(fw/'client'),'-I'+str(fw/'include'),str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
