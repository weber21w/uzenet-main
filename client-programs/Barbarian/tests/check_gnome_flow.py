"""Compare the compact walking gates with the preserved pre-change full pass."""
from pathlib import Path
import argparse,re,subprocess,tempfile,json
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,default=R/'build/restore-cues-20261106/before/Barbarian.c');a=p.parse_args()
header=(R/'Barbarian.h').read_text();state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',header,re.S)[0]
def function(text,name):
    m=re.search(r'(?m)^static (?:BARB_NOINLINE )?[^\n;{}]*\b'+name+r'\([^;\n]*\)\{',text);assert m,name
    at=text.index('{',m.start())+1;end=at;depth=1
    while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[m.start():end]+'\n'
s=(R/'Barbarian.c').read_text();old=a.baseline.read_text()
code='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef int32_t s32;
#define BARB_NOINLINE __attribute__((noinline))
#define PROGMEM
#define pgm_read_byte(p) (*(const u8*)(p))
'''+state+'\n'
for n in ('BarbarianIsDeadOrDecap','BarbarianIsDecapHead'):code+=function(s,n)
code+='#include "barbarian_head.inc"\n'
code+=function(old,'BarbarianPostDisplayLogic').replace('BarbarianPostDisplayLogic','Original')
code+=function(s,'BarbarianPostDisplayLogic').replace('BarbarianPostDisplayLogic','Current')
code+='''
static uint32_t rng=0x456ab8;
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static unsigned cases;
static void check(BarbarianState g){BarbarianState a=g,b=g;Original(&a);Current(&b);if(memcmp(&a,&b,sizeof a)){fprintf(stderr,"gnome flow differs at %u\\n",cases);assert(0);}cases++;}
int main(void){
 for(int gate=0;gate<=101;gate++)for(int gn=0;gn<=2;gn++)for(int age=-4;age<=36;age++){
  BarbarianState g={0};g.temps=100+age;g.reftemps=100;g.reftempsB=100;g.GOTOU=gate;g.gnome=gn;g.chronometre=45;g.xGNOME=12;check(g);
 }
 for(unsigned n=0;n<500000;n++){
  BarbarianState g;
  unsigned char *b=(unsigned char*)&g;for(unsigned k=0;k<sizeof g;k++)b[k]=rnd();
  g.GOTOU=n%3?0:rnd()%102;g.gnome=n%2;g.temps=(s16)rnd();g.reftemps=g.temps-(rnd()%500);g.reftempsB=g.temps-(rnd()%500);check(g);
 }
 printf("PASS: %u complete post-display state comparisons\\n",cases);
}
'''
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'check.c';f.write_text(code);exe=Path(d)/'check'
    subprocess.run(['gcc','-O2','-fsigned-char','-I'+str(R),str(f),'-o',str(exe)],check=True)
    result=subprocess.check_output([str(exe)],text=True);print(result,end='')
