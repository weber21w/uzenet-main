"""Original-ROM point awards through actual compact contact/reaction passes."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
rows=json.loads((R/'data/amiga-rom-gameplay.json').read_text())['points'];points=[x['points'] for x in rows]
code=r'''
#include <assert.h>
static const int points[]={POINTS},ages[]={14,14,14,21,7,7,28,14},heights[]={16,18,20,20,20,16,16,15};
static void setup(BarbarianState *g,int victim,int mirror,int attack,int health,int guarded){
 memset(g,0,sizeof *g);g->partie=2;g->jeu=1;g->sens=mirror?9:6;
 int attacker=!victim,right=attacker==mirror,other=20+(right?4:-4);
 g->xA=attacker?other:20;g->xB=attacker?20:other;
 g->yFA=g->yFB=15;g->yTA=g->yTB=16;g->yMA=g->yMB=18;g->yGA=g->yGB=20;
 BarbarianBodyX(g,0,mirror?0:15);BarbarianBodyX(g,1,mirror?15:0);
 g->vieA=g->vieB=health;g->decapiteA=g->decapiteB=!guarded;
 g->joueurA=g->joueurB=guarded?43+2*mirror:mirror;
 if(attacker){g->joueurB=attack+mirror;g->Boccupe=1;}else{g->joueurA=attack+mirror;g->Aoccupe=1;}
 g->xAttA=g->xA+(mirror?4:0);g->xAttB=g->xB+(mirror?0:4);g->yAttA=g->yAttB=14;
 g->reftemps=g->reftempsB=100;g->randSeed=1234;g->distance=4;g->xSPRt=400;
}
int main(void){
 unsigned n=0;
 for(int victim=0;victim<2;victim++)for(int mirror=0;mirror<2;mirror++)for(int a=0;a<8;a++)for(int health=1;health<=12;health+=11){
  BarbarianState g;setup(&g,victim,mirror,46+2*a,health,0);event_count=0;
  if(victim){g.temps=100+ages[a];g.yAttA=heights[a];g.GOTOU=26;AfterA(&g);AfterB(&g);}
  else{g.temps=99+ages[a];g.yAttB=heights[a];g.xAttB=g.xB+(mirror?7:-3);g.GOTOU=0;AfterPre(&g);AfterA(&g);}
  int score=victim?g.scoreA:g.scoreB,other=victim?g.scoreB:g.scoreA;
  if(score!=points[a]||other){fprintf(stderr,"score victim%d mirror%d attack%d hp%d got%d expected%d other%d\n",victim,mirror,46+2*a,health,score,points[a],other);return 1;}
  assert((victim?g.vieB:g.vieA)==(a==6?health:health-1));n++;
 }
 for(int v=0;v<2;v++)for(int m=0;m<2;m++){
  BarbarianState g;setup(&g,v,m,58,12,1);event_count=0;
  if(v){g.temps=128;g.yAttA=16;g.GOTOU=26;AfterA(&g);AfterB(&g);}
  else{g.temps=127;g.yAttB=16;g.xAttB=g.xB+(m?7:-3);g.GOTOU=0;AfterPre(&g);AfterA(&g);}
  assert((v?g.scoreA:g.scoreB)==125);assert((v?g.vieB:g.vieA)==11);n++;
 }
 printf("PASS: %u contact/reaction score cases, both actors/facings, lethal/nonlethal and protected decapitation\n",n);
}
'''.replace('POINTS',','.join(map(str,points)))
out=R/'build/amiga-gameplay-fix';(out/'scores.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'scores.c'),'-o',str(out/'scores')],check=True)
subprocess.run([str(out/'scores')],check=True)
