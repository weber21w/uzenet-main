"""Check the real round-clock code against the independent Amiga counter trace.

The binary initializes 450 and subtracts one per observed seven-field event.
The port stores the same value as whole HUD units plus a decimal remainder.
This checks the complete timeout, not just the displayed initial value.
"""
from pathlib import Path
import re
import subprocess
import tempfile

R = Path(__file__).resolve().parents[1]
source = (R/'Barbarian.c').read_text()
header = (R/'Barbarian.h').read_text()
state = re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;', header, re.S)[0]
start = source.index('static void BarbarianRoundClockStep(')
end = source.index('\n}\n', start) + 3
helper = source[start:end]
end = source.index('\n\t/* affichetemps label */')
start = source.rfind('\n\tif(g->GOTOU == 0){', 0, end)
clock = source[start:end]
test = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
typedef int16_t s16;typedef int32_t s32;
STATE
HELPER
static void Tick(BarbarianState *g){CLOCK}
int main(void){
 const int starts[]={0,1,7,1000,32760,-32768,-10};
 unsigned checked=0;
 for(unsigned i=0;i<sizeof starts/sizeof starts[0];i++){
  BarbarianState g={0};g.temps=g.chrono=starts[i];
  g.partie=2;g.chronometre=45;g.Aoccupe=g.Boccupe=1;
  for(unsigned fields=0;fields<=3150;fields++){
   if(fields){g.temps=(s16)((u16)g.temps+1);Tick(&g);}
   unsigned remain=450-fields/7;
   assert(g.chronometre==(int)(remain/10));
   assert(g.chronoPart==(int)(remain%10));
   assert(g.tempsfini==(fields==3150));
   assert(g.sortieA==(fields==3150) && g.sortieB==(fields==3150));
   if(fields<3150)assert(g.Aoccupe && g.Boccupe);
   checked++;
  }
  Tick(&g);assert(!g.chronometre && !g.chronoPart);
 }
 /* A paused game does not advance simulation time; repeated calls must not
  * consume the fractional tail or reach timeout early. */
 BarbarianState p={0};p.temps=p.chrono=1000;p.partie=2;
 p.chronometre=0;p.chronoPart=9;
 for(unsigned i=0;i<1000;i++)Tick(&p);
 assert(p.chronoPart==9 && !p.tempsfini);
 for(unsigned i=1;i<=63;i++){
  p.temps++;Tick(&p);assert(p.tempsfini==(i==63));
 }
 puts("PASS: 22057 PAL clock states, seven wrap epochs, exact 450-unit timeout at 3150 ticks, paused/final fraction");
 assert(checked==22057);
}
'''.replace('STATE', state).replace('HELPER', helper).replace('CLOCK', clock)
with tempfile.TemporaryDirectory(prefix='barb-amiga-clock-') as temp:
    t=Path(temp);(t/'clock.c').write_text(test)
    subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror',str(t/'clock.c'),'-o',str(t/'clock')],check=True)
    subprocess.run([str(t/'clock')],check=True)
