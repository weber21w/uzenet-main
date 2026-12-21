"""Relative ordinary reach versus headbutt, at the standing separation boundary."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
profiles=json.loads((R/'build/amiga-other/original-tables.json').read_text())['profiles']
attacks=[(46,12,7,16),(48,4,6,18),(50,3,7,20),(52,1,5,20),(52,2,5,20),(54,6,5,20),(56,8,4,16),(58,5,6,16),(60,7,7,15)]
rows=[]
for state,profile,offset,height in attacks:
 r=next(v for v in profiles[str(profile)] if v['victim_selector']==0)
 # The common offset cancels when comparing each maximum to headbutt.
 rows.append((state,offset,height,max(r['allowed_distances'])+4))
code=r'''
#include <assert.h>
static const u8 attacks[][4]={ROWS};
int main(void){unsigned count=0;
 for(int t=0;t<9;t++)for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int pose=0;pose<4;pose++)for(int gap=4;gap<=9;gap++)for(int active=0;active<2;active++){
  int right=v==m,ox=15,x=ox+(right?-gap:gap);BarbarianState base={0};
  base.sens=m?9:6;base.xA=v?ox:x;base.xB=v?x:ox;
  base.joueurA=v?attacks[t][0]+m:m;base.joueurB=v?m:attacks[t][0]+m;
  base.spriteA=v?0:pose;base.spriteB=v?pose:0;
  BarbarianBodyX(&base,0,m?0:15);BarbarianBodyX(&base,1,m?15:0);
  base.yFA=base.yFB=15;base.yTA=base.yTB=16;base.yMA=base.yMB=18;base.yGA=base.yGB=20;
  int weapon=active?ox+(right?4-attacks[t][1]:attacks[t][1]):ox+(right?4:0);
  if(v){base.xAttA=weapon;base.yAttA=attacks[t][2];}else{base.xAttB=weapon;base.yAttB=attacks[t][2];}
  base.positionSANG=37;base.vieA=base.vieB=12;base.scoreA=base.scoreB=12345;
  BarbarianState expected=base,actual=base;u8 want=0;
  if(active&&gap<=attacks[t][3]){
   int fall=t==3||t==4||t==5||t==6||t==8;want=(fall?72:68)+2*m;
   expected.positionSANG=attacks[t][2];
   if(t==0||t==7){if(v)expected.infoBdegatT++;else expected.infoAdegatT++;}
   if(t==2||t==5){if(v)expected.infoBdegatG++;else expected.infoAdegatG++;}
   if(t==8){if(v)expected.infoBdegatF++;else expected.infoAdegatF++;}
  }
  u8 got=BarbarianContact(&actual,v);
  if(got!=want){fprintf(stderr,"t%d v%d m%d gap%d active%d got%u want%u\n",t,v,m,gap,active,got,want);abort();}
  assert(memcmp(&actual,&expected,sizeof actual)==0);
#ifdef BARB_CONTACT_FIXTURES
  u8 arg=v;fwrite(&base,1,sizeof base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&arg,1,1,stdout);
#endif
  count++;
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u standing strike boundary/pulse/write cases, all idle pictures and actors/facings\n",count);
#endif
}
'''.replace('ROWS',','.join('{'+','.join(map(str,r))+'}' for r in rows))
O=R/'build/amiga-nonroll-reach';(O/'strikes.c').write_text(ns['prefix']+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'strikes.c'),'-o',str(O/'strikes')],check=True);subprocess.run([str(O/'strikes')],check=True)
