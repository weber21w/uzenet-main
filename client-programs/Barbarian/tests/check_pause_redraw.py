"""Check pause choice updates touch only BACK/QUIT, preserving all other pixels."""
from pathlib import Path
import re,subprocess,json,hashlib
R=Path(__file__).resolve().parents[1];O=R/'build/pause-menu-redraw';O.mkdir(exist_ok=True)
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
source=r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef int32_t s32;
#define PROGMEM
#define BARB_NET 0
#define BARB_SID 0
#define BARB_NOINLINE __attribute__((noinline))
#include "data/platform-layout.h"
#define BTN_Y 2
#define BTN_SELECT 4
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_B 1
#define BARB_PAD_START 32
@STATE@
typedef struct{u16 p1,p2;} BarbarianInput;
#include "barbarian_clock.h"
#include "platform/pause.inc"
static BarbarianState barb;
static u8 barbFrontend,menuDirty,barbLineBuf[107],ram[32768],saved[32768],workBuf[512],cachedPose[4],camera,composeEnding[2],barbHudShown;
static u16 front,back,menuRaw;static volatile u8 menuCancel;
static unsigned writes,bytes,swaps;static int partial;
static u16 ReadJoypad(u8 pad){return 0;}
static void BarbarianInit(BarbarianState *g){memset(g,0,sizeof *g);}
static u8 BarbarianEndingMessage(const BarbarianState *g){return 0;}
static void BarbarianSpiWriteBytes(uint32_t a,const u8*p,u8 n){
 assert(a+n<=sizeof ram);
 if(partial){unsigned row=(a-front)/107,col=(a-front)%107;
  assert((row>=61&&row<66)||(row>=77&&row<82));assert(col==camera+36&&n==8);
 }
 memcpy(ram+a,p,n);writes++;bytes+=n;
}
static void Present(void){u16 t=front;front=back;back=t;swaps++;}
#include "platform/frontend.inc"
int main(void){
 BarbarianClock clock={1,0,0};
 for(unsigned buffer=0;buffer<2;buffer++)for(unsigned pan=0;pan<3;pan++){
  front=buffer*13696;back=13696-front;camera=pan*13+(pan==2);
  memset(ram,0xa5,sizeof ram);barbFrontend=7;menuChoice=0;menuDirty=1;
  partial=0;writes=bytes=0;FrontendDraw();
  assert(bytes==13696+60+80&&writes==143&&back!=front);
  for(unsigned choice=1;choice<3;choice++){
   memcpy(saved,ram,sizeof ram);pauseState[3]=choice==1?1:2;pauseState[0]=choice==1?2:1;
   unsigned oldswaps=swaps;FrontendPause(&clock);assert(menuDirty==3&&swaps==oldswaps);
   partial=1;writes=bytes=0;FrontendDraw();assert(writes==10&&bytes==80&&menuDirty==0);
   for(unsigned a=0;a<sizeof ram;a++)if(ram[a]!=saved[a]){
    assert(a>=front&&a<front+13696);unsigned row=(a-front)/107,col=(a-front)%107;
    assert(((row>=61&&row<66)||(row>=77&&row<82))&&col>=camera+36&&col<camera+44);
   }
  }
 }
 return 0;
}
'''.replace('@STATE@',state)
(O/'check.c').write_text(source)
subprocess.run(['gcc','-std=c99','-O2','-I',str(R),str(O/'check.c'),'-o',str(O/'check')],check=True)
subprocess.run([str(O/'check')],check=True)
report=dict(passed=True,choice_changes=12,both_buffers=True,cameras=[0,13,27],selection_writes=10,
 selection_bytes=80,full_clear_only_on_open=True,heading_preserved=True,no_present_on_choice_change=True,
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
(O/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
