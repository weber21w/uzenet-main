"""Compare SPI-backed startup and round stores with every source state byte."""
from pathlib import Path
import re,subprocess,tempfile,json
R=Path(__file__).resolve().parents[1]
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',
                (R/'Barbarian.h').read_text(),re.S)[0]
state=state.replace('typedef struct{','typedef struct __attribute__((packed)){',1)
def function(text,name):
 start=text.index('static void '+name);a=text.index('{',start);depth=1;b=a+1
 while depth:
  if text[b]=='{':depth+=1
  if text[b]=='}':depth-=1
  b+=1
 return text[start:b]
original=function((R/'Barbarian.c').read_text(),'BarbarianSetOriginalDefaults').replace('BarbarianSetOriginalDefaults','OriginalDefaults')
compact=function((R/'default/sfa/game.inc').read_text(),'BarbarianSetOriginalDefaults')
prefix='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;typedef int32_t s32;typedef uint8_t u8;
'''+state+'''
static void BarbarianMemClear(u8 *p,u16 n){memset(p,0,n);}
#define BARB_SPIVRAM_SPRITES 0
#define BARB_SPR_DATA_SIZE 0
#define BARB_RUNTIME_BASE 0
#include "data/spi-timelines.inc"
static u8 barbLineBuf[80];
#define BARB_BLADE_BLOOD 1
static u8 bladeLevel[2];
static const u8 spi[]={@BYTES@};
static void BarbarianSpiReadBytes(unsigned a,u8*p,u8 n){assert(a+n<=sizeof spi);memcpy(p,spi+a,n);}
#include "data/runtime-init.inc"
'''
manifest=json.loads((R/'data/spi-timelines.json').read_text())
prefix=prefix.replace('@BYTES@',','.join(map(str,(R/'data/BARB-SPR.DAT').read_bytes()[manifest['pose_bytes']:])) )
reset=(R/'data/source-round-reset.inc').read_text().replace('BarbarianResetRound','OriginalResetRound')
driver='''
int main(void){
 for(unsigned seed=0;seed<256;seed++){
  BarbarianState a,b;memset(&a,seed,sizeof a);b=a;
  bladeLevel[0]=2;bladeLevel[1]=3;
  OriginalDefaults(&a);BarbarianSetOriginalDefaults(&b);assert(!(bladeLevel[0]|bladeLevel[1]));
  assert(!memcmp(&a,&b,sizeof a));
 }
 for(unsigned cells=0;cells<65536;cells++){
  BarbarianState a,b;memset(&a,cells^93,sizeof a);a.xA=cells;a.xB=cells>>8;b=a;
  bladeLevel[0]=3;bladeLevel[1]=2;
  OriginalResetRound(&a);BarbarianResetRound(&b);assert(!memcmp(&a,&b,sizeof a));assert(!(bladeLevel[0]|bladeLevel[1]));
 }
 puts("Startup and 65536 round resets match the source");
}
'''
with tempfile.TemporaryDirectory() as d:
 c=Path(d)/'startup.c';c.write_text(prefix+reset+original+compact+driver);exe=Path(d)/'startup'
 subprocess.run(['gcc','-std=gnu99','-O2','-fsanitize=undefined','-I'+str(R),str(c),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
(R/'build/startup-defaults-check.json').write_text(json.dumps(dict(passed=True,cases=256,reset_cases=65536),indent=2)+'\n')
