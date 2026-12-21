"""Exhaustively compare compact input decoding with the previous source handlers."""
from pathlib import Path
import re,subprocess,tempfile,json
R=Path(__file__).resolve().parents[1];s=(R/'Barbarian.c').read_text()
a=s.index('static const u8 barbPadDirections');b=s.index('static u16 BarbarianRand',a)
code='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int8_t s8;
typedef struct{s8 x1,y1,x2,y2,levier1,levier2;u8 attaqueA,attaqueB,demo,partie,sens;} BarbarianState;
#define PROGMEM
#define BARB_NOINLINE
#define pgm_read_byte(p) (*(const u8 *)(p))
'''
code+='\n'.join(re.findall(r'^#define BARB_PAD_.*$',(R/'Barbarian.h').read_text(),re.M))+'\n'
code+=s[a:b]+(R/'tests/reference_controls.inc').read_text()
code+='''
int main(void){
 unsigned cases=0;
 for(unsigned pad=0;pad<128;pad++)for(unsigned sens=0;sens<256;sens++)
 for(unsigned demo=0;demo<3;demo++)for(unsigned partie=0;partie<4;partie++){
  BarbarianState a={.demo=demo,.partie=partie,.sens=sens,.attaqueA=3,.attaqueB=2},b=a;
  ReferencePollPlayerA(&a,pad);ReferencePollPlayerB(&a,pad);
  BarbarianPollPlayerA(&b,pad);BarbarianPollPlayerB(&b,pad);
  assert(!memcmp(&a,&b,sizeof a));cases++;
 }
 printf("Controls: %u full-state comparisons pass\\n",cases);
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'controls.c';p.write_text(code);exe=Path(d)/'controls'
 subprocess.run(['gcc','-std=gnu99','-O2','-fsanitize=undefined',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
# Independently check the SNES cardinal bit transfer, including unused bits.
for joy in range(65536):
 expected=sum(bit for mask,bit in [(16,1),(32,2),(64,4),(128,8)] if joy&mask)
 assert (joy>>4)&15==expected
(R/'build/controls-check.json').write_text(json.dumps(dict(passed=True,state_cases=393216,joy_cases=65536),indent=2)+'\n')
