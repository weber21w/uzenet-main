"""Compare all four shared head arcs against the frozen ordered source."""
from pathlib import Path
import re,subprocess,json
R=Path(__file__).resolve().parents[1];O=R/'build/head-flight';O.mkdir(exist_ok=True)
source=(R/'tests/reference/logic_post_b.inc').read_text()
starts=list(re.finditer(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*temps\s*>\s*reftemps\s*\+\s*125\s*\)',source))
assert len(starts)==4
blocks=[]
for m in starts:
    tail=re.search(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*temps\s*>=\s*reftemps\s*\)\s*\{[^{}]*\}',source[m.start():])
    blocks.append(source[m.start():m.start()+tail.end()])
header=(R/'Barbarian.h').read_text()
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',header,re.S)[0]
code='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;typedef int32_t s32;
#define BARB_NOINLINE
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define BARB_SFX_HEAD1 10
static unsigned sounds;
static void BarbarianMixPlayChannel(s8 c,u8 s,s8 l){assert(c==2&&s==10&&l==0);sounds++;}
'''+state+'''
#include "barbarian_logic_context.h"
#include "barbarian_head_flight.inc"
static void Original(BarbarianState *g,BarbarianLogicContext *ctx,u8 mode){
#define GOTOU ctx->jump
#define temps ctx->time
#define reftemps ctx->refA
#include "barbarian_logic_macros_begin.inc"
'''
code+='\n'.join(f'if(mode=={mode}){{\n{block}\n}}' for mode,block in enumerate(blocks))
code+='''
#include "barbarian_logic_macros_end.inc"
}
static unsigned cases;
static void compare(s16 time,s16 ref,u8 mode,u8 gate,s16 x){
    BarbarianState a,b;memset(&a,0x5a,sizeof a);a.xA=10;a.xB=30;a.xSPRt=x;b=a;
    BarbarianLogicContext c={time,ref,123,gate},d=c;
    sounds=0;Original(&a,&c,mode);unsigned count=sounds;
    sounds=0;BarbarianHeadFlight(&b,&d,mode);
    assert(count==sounds&&!memcmp(&a,&b,sizeof a)&&!memcmp(&c,&d,sizeof c));cases++;
}
int main(void){
    for(int t=-32768;t<=32767;t++)for(int m=0;m<4;m++)for(int gate=0;gate<3;gate++)
        for(int x=272;x<=273;x++)compare(t,0,m,gate,x);
    for(int ref=-32000;ref<32000;ref+=251)for(int age=-5;age<=140;age++)
        for(int m=0;m<4;m++)compare(ref+age,ref,m,0,100);
    printf("%u\\n",cases);
}
'''
(O/'check.c').write_text(code)
subprocess.run(['gcc','-O2','-I'+str(R),str(O/'check.c'),'-o',str(O/'check')],check=True)
cases=int(subprocess.check_output([str(O/'check')],text=True))
report=dict(passed=True,cases=cases,all_signed_clocks=True,all_state_bytes=True,
            ordered_sounds=True,four_source_arcs=True)
(R/'build/head-flight-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
