"""Compare compact head deadlines with the frozen ordered source branches."""
from pathlib import Path
import re,subprocess,json
R=Path(__file__).resolve().parents[1];O=R/'build/head-football';O.mkdir(exist_ok=True)
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',
               (R/'Barbarian.h').read_text(),re.S)[0]
code='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;typedef int32_t s32;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
'''+state+'\n#include "barbarian_head.inc"\nstatic void Original(BarbarianState *g){\n'+(R/'tests/reference/head-football.inc').read_text()+'''
}
int main(void){
    unsigned cases=0;
    for(int clock=-32768;clock<=32767;clock++)for(int gate=0;gate<3;gate++)for(int enabled=0;enabled<3;enabled++){
        BarbarianState a,b;memset(&a,0x5a,sizeof a);
        a.temps=clock;a.reftempsB=0;a.GOTOU=gate;a.football=enabled;a.xSPRt=144;b=a;
        Original(&a);BarbarianHeadFootball(&b);assert(!memcmp(&a,&b,sizeof a));cases++;
    }
    for(int ref=-30000;ref<30000;ref+=257)for(int age=-4;age<=90;age++){
        BarbarianState a={0},b;a.temps=ref+age;a.reftempsB=ref;a.football=1;a.xSPRt=300;b=a;
        Original(&a);BarbarianHeadFootball(&b);assert(!memcmp(&a,&b,sizeof a));cases++;
    }
    printf("%u\\n",cases);
}
'''
(O/'check.c').write_text(code)
subprocess.run(['gcc','-O2','-I'+str(R),str(O/'check.c'),'-o',str(O/'check')],check=True)
cases=int(subprocess.check_output([str(O/'check')],text=True))
report=dict(passed=True,cases=cases,all_signed_clocks=True,all_state_bytes=True,ordered_source_deadlines=True)
(R/'build/head-football-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
