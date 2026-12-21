"""Original table-derived crouch/guard roll rules and roll-only immunity."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
f=json.loads((R/'data/amiga-guard-roll.json').read_text());rows=','.join('{'+','.join(map(str,[*r['states'],r['picture'],r['guard_flag'],int(r['roll_immune'])]))+'}' for r in f['targets'])
code=r'''
#include <assert.h>
static const u8 target[][5]={ROWS};static unsigned count;
static void init(BarbarianState *g,int v,int m,int t,int phase,int gap,int active){
 memset(g,0,sizeof *g);int right=v==m,ox=15,x=ox+(right?-gap:gap);
 g->sens=m?9:6;g->xA=v?ox:x;g->xB=v?x:ox;
 g->joueurA=v?32+2*m:target[t][m];g->joueurB=v?target[t][m]:32+2*m;
 g->spriteA=v?12+phase:target[t][2];g->spriteB=v?target[t][2]:12+phase;
 g->protegeDA=v?0:target[t][3];g->protegeDB=v?target[t][3]:0;
 g->xAttA=v?ox+(active?(right?-1:5):(right?4:0)):x;g->xAttB=v?x:ox+(active?(right?-1:5):(right?4:0));
 BarbarianBodyX(g,0,m?0:15);BarbarianBodyX(g,1,m?15:0);
 g->yFA=g->yFB=15;g->yTA=g->yTB=16;g->yMA=g->yMB=18;g->yGA=g->yGB=20;
 g->yAttA=v?20:14;g->yAttB=v?14:20;
 g->decapiteA=g->decapiteB=1;
 g->positionSANG=37;g->vieA=g->vieB=1;g->scoreA=g->scoreB=12345;
 g->infoAdegatG=g->infoAdegatT=g->infoBdegatG=g->infoBdegatT=127;
}
static void check(BarbarianState *base,u8 v,u8 want,u8 height,u8 counter){
 BarbarianState expected=*base,actual=*base;
 if(want)expected.positionSANG=height;
 if(counter==1){if(v&1)expected.infoBdegatT++;else expected.infoAdegatT++;}
 if(counter==2){if(v&1)expected.infoBdegatG++;else expected.infoAdegatG++;}
 u8 got=BarbarianContact(&actual,v);if(got!=want){fprintf(stderr,"case%u got%u want%u\n",count,got,want);abort();}assert(memcmp(&actual,&expected,sizeof actual)==0);
#ifdef BARB_CONTACT_FIXTURES
 fwrite(base,1,sizeof *base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&v,1,1,stdout);
#endif
 count++;
}
int main(void){
 for(int mode=0;mode<4;mode++)for(int m=0;m<2;m++)for(int t=0;t<9;t++)for(int phase=0;phase<3;phase++)for(int gap=-2;gap<8;gap++)for(int active=0;active<2;active++){
  int v=mode&1;BarbarianState g;init(&g,v,m,t,phase,gap,active);
  int trip=!target[t][4]&&active&&gap>=0&&gap<=(phase==1);
  check(&g,mode,trip?72+2*m:0,20,0);
 }
 /* Roll immunity must not suppress other attacks or the legacy guard reaction. */
 for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int t=0;t<9;t++)for(int kind=0;kind<2;kind++){
  BarbarianState g;init(&g,v,m,t,0,4,1);int body=(v?g.xB:g.xA)+(v==m?4:0),height=kind?16:20;
  if(v){g.joueurA=(kind?58:54)+m;g.yAttA=height;g.xAttA=(g.xA+(v==m?-1:5));}
  else{g.joueurB=(kind?58:54)+m;g.yAttB=height;g.xAttB=(g.xB+(v==m?-1:5));}
  int parry=0;
  int duckMiss=(kind&&t==1)||(!kind&&t==7);
  check(&g,v,duckMiss?0:parry?76:(kind?68:72)+2*m,height,duckMiss||parry?0:kind?1:2);
  check(&g,v|2,0,0,0);
 }
 /* Ordinary rise sharing picture17 retains legacy behavior; neck windup
  * is now corrected to roll immunity by the attack-phase rules. */
 for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int phase=0;phase<3;phase++)for(int alias=0;alias<2;alias++){
  BarbarianState g;init(&g,v,m,8,phase,4,1);
  if(v){g.protegeDB=alias?2:0;g.joueurB=alias?46+m:28+3*m;}
  else{g.protegeDA=alias?2:0;g.joueurA=alias?46+m:28+3*m;}
  check(&g,v,alias?0:72+2*m,20,0);
  check(&g,v|2,0,0,0);
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u crouch/guard rule, pulse, alias, non-roll scope and write-bound cases\n",count);
#endif
}
'''.replace('ROWS',rows)
O=R/'build/amiga-guard-roll';(O/'guard.c').write_text(ns['prefix']+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'guard.c'),'-o',str(O/'guard')],check=True);subprocess.run([str(O/'guard')],check=True)
