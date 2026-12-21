"""Original executable recovery phases and collision exclusion, both actors/facings."""
from pathlib import Path
import subprocess,sys,json
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
for rows in json.loads((R/'build/amiga-other/original-tables.json').read_text())['profiles'].values():
 assert not {r['victim_selector'] for r in rows}&{29,30,76,77,78,79}
code=r'''
#include <assert.h>
int main(void){unsigned count=0;
 for(int b=0;b<2;b++)for(int m=0;m<2;m++)for(int fall=0;fall<2;fall++){
  BarbarianState g;memset(&g,0,sizeof g);g.partie=2;g.jeu=1;g.sens=m?9:6;
  g.xA=b?(b==m?35:5):20;g.xB=b?20:(b==m?35:5);g.xAttA=g.xAttB=40;g.vieA=g.vieB=12;
  g.reftemps=g.reftempsB=100;g.levier1=g.levier2=5;
  s8 *state=b?&g.joueurB:&g.joueurA,*busy=b?&g.Boccupe:&g.Aoccupe,*pose=b?&g.spriteB:&g.spriteA,*x=b?&g.xB:&g.xA;
  *state=(fall?73:69)+2*m;*busy=1;
  /* The entry handler already performed the initial two-cell recoil. */
  int finish=fall?28:21;
  for(int t=0;t<=finish;t++){
   g.temps=100+t;g.GOTOU=b?24:26;event_count=0;if(b)AfterB(&g);else AfterA(&g);
   int phase=t/7,want=t==finish?0:fall?(phase==0?45:phase==1?46:phase==2?47:59):(phase==0?44:phase==1?43:0);
   assert(*pose==want);assert(*busy==(t<finish));
   if(*x!=20+(t>=7?(b==m?-1:1)*(fall?3:2):0)){fprintf(stderr,"b%d m%d fall%d t%d x%d\n",b,m,fall,t,*x);abort();}
   if(t==finish)assert(*state==m);count++;
  }
 }
 /* A live attack must not re-enter damage while a hurt/fall selector is active. */
 for(int b=0;b<2;b++)for(int m=0;m<2;m++)for(int pose=0;pose<=59;pose++){
  if(pose!=0&&(pose<43||(pose>47&&pose!=59)))continue;
  BarbarianState g;memset(&g,0,sizeof g);g.partie=2;g.jeu=1;g.sens=m?9:6;
  g.xA=m?20:16;g.xB=m?16:20;g.xFA=g.xTA=g.xMA=g.xGA=20;g.xFB=g.xTB=g.xMB=g.xGB=20;
  g.yTA=g.yTB=16;g.vieA=g.vieB=12;g.reftemps=g.reftempsB=100;g.temps=b?114:113;
  g.joueurA=b?46+m:69+2*m;g.joueurB=b?69+2*m:46+m;
  g.spriteA=b?0:pose;g.spriteB=b?pose:0;g.Aoccupe=g.Boccupe=1;
  g.xAttA=m?0:40;g.xAttB=m?40:0;g.yAttA=g.yAttB=16;g.levier1=g.levier2=5;
  event_count=0;g.GOTOU=b?26:0;
  if(b)AfterA(&g);else{AfterPre(&g);AfterA(&g);}
  if(b)AfterB(&g);
  if(pose==0){assert((b?g.vieB:g.vieA)==11);assert((b?g.scoreA:g.scoreB)==125);}
  else assert(g.vieA==12&&g.vieB==12&&!g.scoreA&&!g.scoreB);count++;
 }
 printf("PASS: %u original recovery phase/collision cases\n",count);
}
'''
out=R/'build/amiga-gameplay-fix';(out/'recovery.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'recovery.c'),'-o',str(out/'recovery')],check=True)
subprocess.run([str(out/'recovery')],check=True)
