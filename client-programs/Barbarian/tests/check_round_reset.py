"""Compare modeled round-reset fields with original InitVariables statements."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
header=(ROOT/'Barbarian.h').read_text()
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',header,re.S)[0]
fields={name for name in re.findall(r'\b(?:s8|s16|u16|s32)\s+(\w+)\s*;',state)}
aliases={'PlayerA':'joueurA','PlayerB':'joueurB','Game':'jeu','BloodA':'sangA','BloodB':'sangB',
         'BlooddecapA':'sangdecapA','BlooddecapB':'sangdecapB',
         'ProtectDA':'protegeDA','ProtectDB':'protegeDB','ProtectHA':'protegeHA','ProtectHB':'protegeHB',
         'tempsFinished':'tempsfini','entreeSorceror':'entreesorcier','transitionFinishede':'transitionfinie',
         'soncling':'choixCLING','sontouche':'choixTOUCHE','sonGrowls':'songrogne'}
ignored={'sensimageA','sensimageB','xSPRt2','sonrigole','gnomerigole','Finishedderigoler'}
source=(ROOT/'reference/amiga-remake/barbarian.c').read_text()
body=source[source.index('\nInitVariables:'):source.index('\ndecor:')]
expected=[]
for statement in re.split(r'[:\n]',re.sub(r'\x27[^\n]*','',body)):
    assignment=re.fullmatch(r'\s*(\w+)\s*=\s*(.*?)\s*',statement)
    if not assignment: continue
    target,value=assignment.groups()
    if target in ignored: continue
    if value.startswith('"'): value=str({'"normal"':6,'"debout"':0,'"InProgress"':1}[value])
    target=aliases.get(target,target)
    assert target in fields,target
    def qualify(match):
        field=aliases.get(match[0],match[0]);assert field in fields,field
        return 'g->'+field
    expected.append('g->'+target+'='+re.sub(r'\b[A-Za-z_]\w*\b',qualify,value)+';')
driver='''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef int8_t s8;typedef int16_t s16;typedef uint16_t u16;typedef int32_t s32;
STATE
#include "data/source-round-reset.inc"
static void OriginalReset(BarbarianState *g){ORIGINAL}
int main(void){
 for(int n=0;n<256;n++){
  BarbarianState a,b;memset(&a,n,sizeof a);b=a;
  OriginalReset(&a);BarbarianResetRound(&b);
  if(memcmp(&a,&b,sizeof a)){fprintf(stderr,"Reset mismatch seed=%d\\n",n);return 1;}
  if(b.xA!=1||b.xB!=36||b.lancerintro!=1||b.lancerfin!=1||b.serpentA!=1||b.serpentB!=1)return 2;
 }
 puts("PASS: 256 round reset states match original assignments and retained fields");
}
'''.replace('STATE',state).replace('ORIGINAL','\n'.join(expected)+'\ng->chronoPart=0;')
with tempfile.TemporaryDirectory(prefix='barbarian-reset-') as temp:
    c=Path(temp)/'reset.c';exe=Path(temp)/'reset';c.write_text(driver)
    subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2','-fsigned-char',
                    '-I',str(ROOT),str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
