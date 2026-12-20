"""Verify adaptive pad/mouse polling and the compiled UzeVBP timing contract."""
from pathlib import Path
import shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1];source=(r/'rcp_input.c').read_text()
a=source.index('void RcpReadControllers(void){');b=source.index('\n#endif',a)
test='''#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;
#define MOUSE_SIGNATURE 32768u
unsigned joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
unsigned fast,slow,device1,device2;
void ReadControllers(void){fast++;joypad1_status_lo=device1;joypad2_status_lo=device2;}
void RcpReadControllersTimed(void){slow++;joypad1_status_lo=device1;joypad2_status_lo=device2;joypad1_status_hi=device1?123:0;joypad2_status_hi=device2?456:0;}
'''+source[a:b]+'''
int main(void){
 for(unsigned n=0;n<256;n++)RcpReadControllers();
 assert(slow==4 && fast==252);
 device1=32768;RcpReadControllers();RcpReadControllers();
 unsigned start=slow;
 for(unsigned n=0;n<128;n++)RcpReadControllers();
 assert(slow==start+128 && joypad1_status_hi==123);
 device1=0;RcpReadControllers();assert(!joypad1_status_lo);
 start=fast;for(unsigned n=0;n<64;n++)RcpReadControllers();assert(fast>=start+63);
 device2=32768;RcpReadControllers();RcpReadControllers();start=slow;
 for(unsigned n=0;n<128;n++)RcpReadControllers();
 assert(slow==start+128 && joypad2_status_hi==456);
 device2=0;RcpReadControllers();RcpReadControllers();
 assert(!joypad1_status_hi && !joypad2_status_hi);
 puts("PASS fast pads, periodic detection, mouse on either port, unplug, stale-axis clearing and counter wrap");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
subprocess.run(['python3',str(r/'tools/check_mouse_timing_avr.py')],cwd=r,check=True)
game=(r/'RcProAm.c').read_text();a=game.index('static void WaitFreshVsync(void){');b=game.index('\n#if !RCPROAM_ADPCM4',a)
fresh='''#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include "rcp_frontend.h"
RcpFrontend ui;unsigned flag,lines,polls,pumps;
void RcpReadControllers(void){polls++;lines-=6;}
unsigned GetVsyncFlag(void){return flag;}
unsigned prep_lines_left(void){return lines;}
void ClearVsyncFlag(void){flag=0;}
void RcpFrontendPump(void){pumps++;flag=1;}
'''+game[a:b]+'''
int main(void){
 ui.screen=RCP_UI_RACE;flag=1;lines=70;WaitFreshVsync();
 assert(polls==1 && !pumps && !flag);
 flag=1;lines=60;WaitFreshVsync();assert(polls==2 && pumps==1 && !flag);
 flag=0;lines=70;WaitFreshVsync();assert(polls==3 && pumps==2 && !flag);
 ui.screen=RCP_UI_TITLE;flag=0;WaitFreshVsync();assert(polls==3 && pumps==3 && !flag);
 puts("PASS one race poll before fresh-edge gate, remaining preparation window checked after polling, menus retain their own poll");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(fresh)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(r),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
