"""Independent guard/decapitation ranges normalized to the original probe.

The source probe shows headbutt gap0 at the same body origin; port gap4 is
that origin. Original next-state zero means sound only before health/score.
"""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
facts=json.loads((R/'data/amiga-decap-distance.json').read_text());assert facts['cases']==280 and facts['sound_only_cases']==64
shapes=[(80,38,40,6,3,0),(75,38,40,17,10,0),(81,39,41,17,17,0),(63,42,44,17,3,0),(24,43,45,18,10,1),(64,28,31,17,3,2),(65,46,47,17,3,0)]
limits=[]
for selector,*_ in shapes:
 rows=[r for r in facts['profiles'] if r['victim_selector']==selector]
 fatal=max([max(r['allowed_distances'])+4 for r in rows if r['next_state']==9],default=0)
 ordinary=max([max(r['allowed_distances'])+4 for r in rows if r['next_state']==14],default=0)
 sound=max([max(r['allowed_distances'])+4 for r in rows if r['next_state']==0],default=0)
 limits.append((fatal,ordinary,sound))
code=r'''
#include <assert.h>
static const u8 targets[][6]={TARGETS};
static const u8 limits[][3]={LIMITS};
int main(void){unsigned n=0;
 for(u8 t=0;t<7;t++)for(u8 v=0;v<2;v++)for(u8 m=0;m<2;m++)for(int gap=-1;gap<=9;gap++)for(u8 active=0;active<2;active++){
  BarbarianState g={0};u8 right=v==m;int ox=15,x=ox+(right?-gap:gap);u8 own=targets[t][m+1];
  g.sens=m?9:6;g.xA=v?ox:x;g.xB=v?x:ox;g.joueurA=v?58+m:own;g.joueurB=v?own:58+m;
  g.spriteA=v?0:targets[t][3];g.spriteB=v?targets[t][3]:0;g.protegeDA=v?0:targets[t][5];g.protegeDB=v?targets[t][5]:0;
  BarbarianBodyX(&g,0,m?0:15);BarbarianBodyX(&g,1,m?15:0);
  g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
  int weapon=ox+(active?(right?-2:6):(right?4:0));
  if(v){g.xAttA=weapon;g.yAttA=16;}else{g.xAttB=weapon;g.yAttB=16;}
  g.positionSANG=37;g.infoAdegatT=g.infoBdegatT=127;
  g.vieA=g.vieB=1;g.scoreA=12345;g.scoreB=54321;
  BarbarianState before=g,expected=g;u8 want=0;
  if(active&&gap>0){
   if(gap<=limits[t][0]||gap<=limits[t][1]){
    want=68+2*m;expected.positionSANG=16;
    if(v)expected.infoBdegatT=-128;else expected.infoAdegatT=-128;
   }else if(gap<=limits[t][2])want=own;
  }
  u8 got=BarbarianContact(&g,v);assert(got==want);assert(!memcmp(&g,&expected,sizeof g));
#ifdef BARB_CONTACT_FIXTURES
  fwrite(&before,1,sizeof before,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&v,1,1,stdout);
#endif
  n++;
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u source-derived decap contacts, both actors/facings, active/neutral, near/far, complete state\n",n);
#endif
}
'''.replace('TARGETS',','.join('{'+','.join(map(str,x))+'}' for x in shapes)).replace('LIMITS',','.join('{'+','.join(map(str,x))+'}' for x in limits))
O=R/'build/amiga-decap-fix';O.mkdir(parents=True,exist_ok=True);p=O/'contacts.c';p.write_text(ns['prefix']+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(p),'-o',str(O/'contacts')],check=True);subprocess.run([str(O/'contacts')],check=True)
