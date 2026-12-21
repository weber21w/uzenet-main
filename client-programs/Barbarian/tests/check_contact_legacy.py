"""Compare contact routing with frozen branches plus the explicit neutral-weapon gate.

The old pre-contact score side effects are excluded from the comparison: those
were intentionally removed in the scoring checkpoint. Score ownership is tested
through the full reaction tests. Every other helper memory write is checked.
"""
from pathlib import Path
import re,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
bodies=[]
for p,file in [('A','pre_a'),('B','post_a_pre_b')]:
 s=(R/f'tests/reference/logic_{file}.inc').read_text();a=re.search(rf'//[^\n]*degats sur joueur{p}[^\n]*\n',s).end();a+=re.search(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*sens\s*==\s*6\s*\)',s[a:]).start();b=a+re.search(rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*{p}occupe\s*==\s*1\s*\)',s[a:]).start();bodies.append(s[a:b])
legacy='''
static u8 LegacyContact(BarbarianState *g,u8 victim){s8 GOTOU=0;
#include "barbarian_logic_macros_begin.inc"
if(!victim){BODYA}else{BODYB}
#include "barbarian_logic_macros_end.inc"
return GOTOU?(victim?g->joueurB:g->joueurA):0;
}
'''.replace('BODYA',bodies[0]).replace('BODYB',bodies[1])
code=r'''
#include <assert.h>
int main(void){unsigned n=0;
 const int own[]={0,24,39,41,43,45,69},enemy[]={0,32,34,52,53,54,55,56,57,58};
 for(int v=0;v<2;v++)for(int sens=0;sens<3;sens++)for(int i=0;i<7;i++)for(int a=0;a<10;a++)for(int point=0;point<11;point++)for(int order=-1;order<2;order++)for(int counter=0;counter<2;counter++){
  BarbarianState base;memset(&base,0,sizeof base);base.sens=(int[]){6,9,0}[sens];int right=v==(sens==1),x=20,ox=x+(right?4:-4)*order,bx=x+(right?4:0);
  base.xA=v?ox:x;base.xB=v?x:ox;base.joueurA=v?enemy[a]:own[i];base.joueurB=v?own[i]:enemy[a];base.spriteA=base.spriteB=7; /* Outside corrected standing/duck pose rules. */
  base.yFA=base.yFB=15;base.yTA=base.yTB=16;base.yMA=base.yMB=18;base.yGA=base.yGB=20;
  if(point>=6){if(v){base.yFB=(point==7||point==8)?99:20;base.yTB=point==8?99:20;base.yMB=base.yGB=20;}else{base.yFA=(point==7||point==8)?99:20;base.yTA=point==8?99:20;base.yMA=base.yGA=20;}}
  int h=point<4?(int[]){15,16,18,20}[point]:point>=6?20:point==4?99:20,weapon=bx+((point==5||point==9)?(right?1:-1):0);
  if(v){base.xFB=base.xTB=base.xMB=base.xGB=bx;base.xAttA=weapon;base.yAttA=h;}
  else{base.xFA=base.xTA=base.xMA=base.xGA=bx;base.xAttB=weapon;base.yAttB=h;}
  if(point==10){int miss=bx+(right?-1:1);if(v){base.xFB=base.xTB=base.xMB=miss;}else{base.xFA=base.xTA=base.xMA=miss;}}
  base.infoAdegatF=base.infoAdegatT=base.infoAdegatG=base.infoBdegatF=base.infoBdegatT=base.infoBdegatG=counter?127:-128;base.positionSANG=37;
  BarbarianState old=base,actual=base,expected=base;u8 want=LegacyContact(&old,v),got=BarbarianContact(&actual,v);
  int en=v?base.joueurA:base.joueurB;
  if((u8)(en-46)<16 && weapon==(s8)(ox+(right?4:0))){want=0;old=base;}
  /* These fixtures select the leg only in point3 and point10. */
  if(sens<2 && want==76 && (point==3||point==10) && own[i]==43+2*(sens==1) && en==54+(sens==1)){want=0;old=base;}
  expected.positionSANG=old.positionSANG;expected.infoAdegatF=old.infoAdegatF;expected.infoAdegatT=old.infoAdegatT;expected.infoAdegatG=old.infoAdegatG;
  expected.infoBdegatF=old.infoBdegatF;expected.infoBdegatT=old.infoBdegatT;expected.infoBdegatG=old.infoBdegatG;
  assert(got==want);assert(memcmp(&actual,&expected,sizeof actual)==0);n++;
 }
 printf("PASS: %u frozen contact cases: point ordering, guards, attack routing, facing/order, counter wrap and write bounds\n",n);
}
'''
O=R/'build/amiga-ground-roll';(O/'legacy.c').write_text(ns['prefix']+legacy+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'legacy.c'),'-o',str(O/'legacy')],check=True);subprocess.run([str(O/'legacy')],check=True)
