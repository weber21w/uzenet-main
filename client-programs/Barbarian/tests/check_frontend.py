"""Exercise actual menu inputs, framebuffer writes and connection lifecycle."""
from pathlib import Path
import re,subprocess,json
R=Path(__file__).resolve().parents[1];O=R/'build/frontend-check';O.mkdir(exist_ok=True)
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
prefix=r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef int32_t s32;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define pgm_read_word(p) (*(const u16 *)(p))
#define PSTR(s) (s)
#define BARB_SID 1
#include "data/platform-layout.h"
#define BTN_Y 2
#define BTN_SELECT 4
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_B 1
@STATE@
#include "barbarian_clock.h"
typedef struct{u16 p1,p2;} BarbarianInput;
#include "platform/pause.inc"
static BarbarianState barb;
static u8 barbFrontend=1,menuDirty,barbLineBuf[107],ram[32768],scene,song,workBuf[512],cachedPose[4],camera=13,composeEnding[2],barbHudShown=255;
static u16 front,back=BARB_FB_BYTES,raw,menuRaw;
static volatile u8 menuCancel;
static unsigned writes,begins,closes,atBegin;
enum{UMP_OFF,UMP_ENTER,UMP_CONNECT,UMP_WAIT,UMP_ROOM,UMP_RUN,UMP_FAILED,BN_CHECK};
static struct{u8 phase,error,chord;}barbNetwork;
static u16 ReadJoypad(u8 pad){return pad?0:raw;}
static void ClearVsyncCounter(void){}
static void SidSelect(u8 n){song=n;}
static void LoadBG(u8 n){scene=n;memset(ram,0,sizeof ram);}
static void BarbarianInit(BarbarianState *g){memset(g,0,sizeof *g);}
static void BarbarianSpiWriteBytes(uint32_t a,const u8*p,u8 n){assert(a+n<=sizeof ram);memcpy(ram+a,p,n);writes++;}
static void Present(void){u16 t=back;back=front;front=t;}
static void BarbarianNetworkBegin(void){barbNetwork.phase=UMP_ENTER;barbNetwork.error=0;begins++;atBegin=writes;}
static void BarbarianNetworkClose(void){barbNetwork.phase=0;barbFrontend=barbNetwork.error?5:2;menuDirty=2;closes++;}
#include "platform/frontend.inc"
static BarbarianClock clock={1,3,4};static BarbarianInput input;
static u8 poll(u16 buttons){
    raw=buttons;input=(BarbarianInput){((buttons>>4)&15)|((buttons&1)?16:0)|((buttons&8)?32:0)|((buttons&4)?64:0),0};
    u8 blocked=FrontendUpdate(&input,&clock);
    if(menuDirty==4){LoadBG(2);menuDirty=0;}
    else if(menuDirty==3){LoadBG(0);MenuText(BARB_MT_PRESS_START,115,7);Present();menuDirty=0;}
    else if(menuDirty){if(menuDirty==2){LoadBG(255);SidSelect(2);}FrontendDraw();}
#if BARB_NET
    if(barbFrontend==4&&!barbNetwork.phase)BarbarianNetworkBegin();
#endif
    return blocked;
}
static void press(u16 buttons){poll(0);poll(buttons);}
'''.replace('@STATE@',state)
driver=r'''
int main(void){
    barb.frame=137;press(BTN_START);assert(barbFrontend==2&&barb.frame==137&&scene==255&&song==2);
    for(u8 i=0;i<90;i++)poll(BTN_START);
    assert(barbFrontend==2&&barb.frame==137);press(BTN_START);
    assert(!barbFrontend&&barb.partie==1&&barb.GOTOU==16&&!clock.pending1&&!clock.pending2);
    assert(!poll(BTN_START));assert(!(input.p1&96)); /* held start cannot restart */
    barb.frame=137;barb.xA=17;barb.vieA=7;BarbarianState frozen=barb;
    u16 frozenFront=front;u8 saved[BARB_FB_BYTES];
    for(u16 i=0;i<BARB_FB_BYTES;i++)ram[front+i]=(i*73+17)&255;
    memcpy(saved,ram+front,BARB_FB_BYTES);
    press(BTN_START);assert(barbFrontend==7&&!menuChoice);
    for(u8 i=0;i<90;i++)poll(BTN_START);
    assert(!memcmp(&barb,&frozen,sizeof barb));
    press(BTN_DOWN);assert(menuChoice==1&&barbFrontend==7);
    assert(!memcmp(ram+frozenFront,saved,BARB_FB_BYTES));
    press(BTN_Y);assert(barbFrontend==7&&(pauseState[0]&127)==3);
    poll(BTN_Y);assert(barbFrontend==7);poll(0);assert(!barbFrontend);
    assert(front==frozenFront&&!memcmp(ram+front,saved,BARB_FB_BYTES));
    assert(!memcmp(&barb,&frozen,sizeof barb)&&barbHudShown==255);
    assert(composeEnding[back?1:0]==255&&!clock.pending1&&!clock.pending2);
    press(BTN_START);press(BTN_DOWN);press(BTN_B);assert(barbFrontend==2);
    poll(BTN_B);assert(barbFrontend==2); /* held Quit cannot start a new battle */
    press(BTN_DOWN);press(BTN_B);
    assert(!barbFrontend&&barb.partie==2);
    press(BTN_START);press(BTN_DOWN);press(BTN_B);assert(barbFrontend==2);
    press(BTN_DOWN);press(BTN_DOWN);press(BTN_DOWN);assert(menuChoice==3);
    press(BTN_B);assert(barbFrontend==6);press(BTN_Y);assert(barbFrontend==2);
    press(BTN_Y);assert(barbFrontend==1&&scene==0);
    press(BTN_START|BTN_SELECT);
#if BARB_NET
    assert(barbFrontend==4&&barbNetwork.phase==UMP_ENTER&&begins==1&&writes==atBegin);
    poll(BTN_START|BTN_SELECT);assert(barbFrontend==4&&writes==atBegin);
    assert(!input.p1&&!input.p2);press(BTN_Y);
    assert(barbFrontend==2&&!barbNetwork.phase&&closes==1);
    barbFrontend=4;barbNetwork.phase=UMP_ENTER;menuCancel=1;poll(0);
    assert(barbFrontend==2&&!barbNetwork.phase&&!menuCancel); /* brief press latched during SD */
    barbNetwork.error=3;barbFrontend=5;menuDirty=2;poll(0);
    unsigned red=0;for(unsigned i=front;i<front+10240;i++)red+=(ram[i]>>4)==3||(ram[i]&15)==3;
    assert(red>10);press(BTN_B);assert(barbFrontend==4&&begins==2&&!barbNetwork.error);
    barbNetwork.phase=UMP_WAIT;poll(0);assert(barbFrontend==4);
    barbNetwork.phase=BN_CHECK;poll(0);assert(!barbFrontend);
#else
    assert(barbFrontend==5);press(BTN_Y);assert(barbFrontend==2);
#endif
    puts("Menus: title, held input, solo/local, controls, back, online cancel/retry and status pass");
}
'''
for net in (0,1):
    c=O/f'check-{net}.c';exe=O/f'check-{net}';c.write_text(f'#define BARB_NET {net}\n'+prefix+driver)
    subprocess.run(['gcc','-O1','-g','-fsanitize=address,undefined','-I'+str(R),str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
report=dict(passed=True,online_and_offline_builds=True,held_buttons=True,gameplay_frozen=True,
            explicit_modes=True,controls=True,cancel_retry=True,entry_poll_before_redraw=True,pause_back_quit=True,exact_resume_frame=True,release_gate=True)
(R/'build/frontend-check.json').write_text(json.dumps(report,indent=2)+'\n')
