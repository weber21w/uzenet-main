"""Source-derived ordinary guard ranges, reaction classes and bounded writes."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
facts=json.loads((R/'data/amiga-ordinary-guard.json').read_text());assert facts['cases']==1960
shapes=[(80,38,40,6,3,0),(75,38,40,17,10,0),(81,39,41,17,17,0),(63,42,44,17,3,0),(24,43,45,18,10,1),(64,28,31,17,3,2),(65,46,47,17,3,0)]
attacks=[('neck',46,7,16,17),('middle',48,6,18,19),('knee',50,7,20,23),('web_first',52,5,20,27),('web_second',52,5,20,29),('kick',54,5,20,25),('headbutt',56,4,16,31)]
rows=[]
for name,*_ in attacks:
 row=[]
 for selector,*_ in shapes:
  ref=next((v for v in facts['profiles'][name] if v['victim_selector']==selector),None)
  row.append((4+max(ref['allowed_distances']),ref['next_state']) if ref else (0,255))
 rows.append(row)
code=r'''
#include <assert.h>
static const u8 targets[][6]={TARGETS};
static const u8 attacks[][4]={ATTACKS};
static const u8 expected[][7][2]={EXPECTED};
int main(void){unsigned n=0;
 for(u8 a=0;a<7;a++)for(u8 t=0;t<7;t++)for(u8 v=0;v<2;v++)for(u8 m=0;m<2;m++)for(int gap=-1;gap<=9;gap++)for(u8 active=0;active<2;active++){
  BarbarianState g={0};u8 right=v==m;int ox=15,x=ox+(right?-gap:gap);u8 own=targets[t][m+1];
  g.sens=m?9:6;g.xA=v?ox:x;g.xB=v?x:ox;g.joueurA=v?attacks[a][0]+m:own;g.joueurB=v?own:attacks[a][0]+m;
  g.spriteA=v?attacks[a][3]:targets[t][3];g.spriteB=v?targets[t][3]:attacks[a][3];
  g.protegeDA=v?0:targets[t][5];g.protegeDB=v?targets[t][5]:0;
  BarbarianBodyX(&g,0,m?0:15);BarbarianBodyX(&g,1,m?15:0);
  g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
  int weapon=ox+(active?(right?4-attacks[a][1]:attacks[a][1]):(right?4:0));
  if(v){g.xAttA=weapon;g.yAttA=attacks[a][2];}else{g.xAttB=weapon;g.yAttB=attacks[a][2];}
  g.positionSANG=37;g.infoAdegatT=g.infoBdegatT=g.infoAdegatG=g.infoBdegatG=127;
  g.vieA=g.vieB=1;g.scoreA=12345;g.scoreB=54321;
  BarbarianState before=g,want_state=g;u8 want=0;
  if(active&&gap>0&&gap<=expected[a][t][0]){
   int state=expected[a][t][1];
   want=state==0?76:state==26?72+2*m:68+2*m;
   want_state.positionSANG=attacks[a][2];
   if(a==0){if(v)want_state.infoBdegatT=-128;else want_state.infoAdegatT=-128;}
   if((a==2&&t!=4)||a==5){if(v)want_state.infoBdegatG=-128;else want_state.infoAdegatG=-128;}
  }
  u8 got=BarbarianContact(&g,v);
  if(got!=want||memcmp(&g,&want_state,sizeof g)){fprintf(stderr,"range a%d t%d v%d m%d gap%d active%d got%d want%d\n",a,t,v,m,gap,active,got,want);abort();}
#ifdef BARB_CONTACT_FIXTURES
  fwrite(&before,1,sizeof before,stdout);fwrite(&want_state,1,sizeof want_state,stdout);fwrite(&want,1,1,stdout);fwrite(&v,1,1,stdout);
#endif
  n++;
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u ordinary guard contact cases, original ranges/reactions, active/neutral and complete state\n",n);
#endif
}
'''.replace('TARGETS',','.join('{'+','.join(map(str,x))+'}' for x in shapes)).replace('ATTACKS',','.join('{'+','.join(map(str,x[1:]))+'}' for x in attacks)).replace('EXPECTED',','.join('{'+','.join('{'+','.join(map(str,x))+'}' for x in row)+'}' for row in rows))
O=R/'build/amiga-ordinary-guard';O.mkdir(parents=True,exist_ok=True);p=O/'contacts.c';p.write_text(ns['prefix']+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(p),'-o',str(O/'contacts')],check=True);subprocess.run([str(O/'contacts')],check=True)
