"""Descending-jump roll reactions against the directly executed original routine."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
reference=json.loads((R/'data/amiga-rom-roll-air.json').read_text())
assert reference['original_matrix_cases']==240
rows=reference['cases']
assert len(rows)==60
fixtures=','.join('{'+','.join(str(int(r[k])) for k in ['attacker','right','selector','gap','victim_state','health','score'])+'}' for r in rows)
code=r'''
#include <assert.h>
static const int fixture[][7]={FIXTURES};
static void setup(BarbarianState *g,int a,int right,int selector,int gap,int phase,int hp,int active,int ref){
 memset(g,0,sizeof *g);int victim=!a,mirror=a==right;g->sens=mirror?9:6;g->partie=2;g->jeu=1;
 g->xA=a?15+(right?gap:-gap):15;g->xB=a?15:15+(right?gap:-gap);
 g->yFA=g->yFB=15;g->yTA=g->yTB=16;g->yMA=g->yMB=18;g->yGA=g->yGB=20;
 g->vieA=g->vieB=hp;g->reftemps=g->reftempsB=ref;g->temps=(s16)((u16)ref+phase);
 g->levier1=g->levier2=8;g->Aoccupe=g->Boccupe=1;
 g->joueurA=a?24+mirror:32+2*mirror;g->joueurB=a?32+2*mirror:24+mirror;
 g->spriteA=a?7:selector-24;g->spriteB=a?selector-24:7;
 if(a)g->xAttB=g->xB+(active?(right?5:-1):(right?0:4));
 else g->xAttA=g->xA+(active?(right?5:-1):(right?0:4));
 g->GOTOU=victim?24:26;event_count=0;
}
int main(void){unsigned n=0;
 for(unsigned i=0;i<sizeof fixture/sizeof *fixture;i++)for(int hp=1;hp<=12;hp+=11)for(int wrap=0;wrap<2;wrap++){
  const int *r=fixture[i];int v=!r[0],mirror=r[0]==r[1];BarbarianState g;
  setup(&g,r[0],r[1],r[2],r[3],14,hp,1,wrap?32760:100);
  if(v)AfterB(&g);else AfterA(&g);
  int hurt=r[5]==11,trip=r[4]==26;
  int health=v?g.vieB:g.vieA,state=v?g.joueurB:g.joueurA;
  int expected=hurt?hp-1:hp;
  if(health!=expected||(v?g.scoreA:g.scoreB)!=r[6]){fprintf(stderr,"case%u hp%d wrap%d health%d/%d score%d/%d state%d\n",i,hp,wrap,health,expected,v?g.scoreA:g.scoreB,r[6],state);return 1;}
  if(hurt)assert(state==(hp==1?78+mirror:69+2*mirror));
  else if(trip)assert(state==73+2*mirror);
  else assert(state==24+mirror);
  n++;
 }
 /* No early/apex/landed, inactive-weapon, behind-target or non-roll match. */
 for(int a=0;a<2;a++)for(int right=0;right<2;right++)for(int k=0;k<7;k++){
  BarbarianState g;int v=!a;int phase=k<3?(int[]){0,7,21}[k]:14;
  setup(&g,a,right,36,k==4?-1:1,phase,12,k!=3,100);
  if(k==5){if(a){g.joueurB=36;g.xAttB=g.xB+(right?0:4);}else{g.joueurA=36;g.xAttA=g.xA+(right?0:4);}}
  if(k==6){if(a)g.spriteB=11;else g.spriteA=11;}
  if(v)AfterB(&g);else AfterA(&g);
  assert(g.vieA==12&&g.vieB==12&&!g.scoreA&&!g.scoreB);n++;
 }
 printf("PASS: %u roll/air cases: original oracle, actors/facings, range, lethal/wrap and negative phases\n",n);
}
'''.replace('FIXTURES',fixtures)
out=R/'build/amiga-roll-air';(out/'air.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'air.c'),'-o',str(out/'air')],check=True)
subprocess.run([str(out/'air')],check=True)
