"""Guard headbutt immunity and middle-guard leg reactions, with frozen controls."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_contact_legacy.py')};exec((R/'tests/check_contact_legacy.py').read_text().split("\ncode=r'''")[0],ns)
facts=json.loads((R/'data/amiga-guard-contacts.json').read_text())
profiles={p:[r for t in facts['targets'] for r in t['reactions'][p]] for p in facts['targets'][0]['reactions']}
assert all(not [r for r in profiles['8'] if r['victim_selector']==s] for s in [75,81,63,64,65])
assert not [r for r in profiles['6'] if r['victim_selector']==24]
assert any(r['victim_selector']==24 and r['next_state']==14 and r['points']==100 for r in profiles['3'])
overhead=json.loads((R/'data/amiga-guard-overhead.json').read_text())
for target in overhead['targets']:
 if target['selector'] in (75,81):
  assert len(target['reactions'])==1 and target['reactions'][0]['allowed_distances']==[1,2,3,3]
  assert target['reactions'][0]['next_state']==target['reactions'][0]['points']==target['reactions'][0]['health_mode']==0
 elif target['selector'] in (63,64,65):assert target['reactions']==[]
ordinary=json.loads((R/'data/amiga-ordinary-guard.json').read_text())['profiles']
selectors=[80,75,81,63,24,64,65]
maxima=[]
for name in ['neck','middle','knee','web_first','web_second','kick']:
 maxima.append([max((max(r['allowed_distances'])+4 for r in ordinary[name] if r['victim_selector']==v),default=0) for v in selectors])

code=r'''
#include <assert.h>
static const u8 guards[][5]={{38,40,6,80,0},{38,40,17,75,0},{39,41,17,81,0},{42,44,17,63,0},{43,45,18,24,1},{28,31,17,64,2},{46,47,17,65,0}};
static const u8 maxima[6][7]={MAXIMA};
static const u8 moves[][3]={{46,7,16},{48,6,18},{50,7,20},{52,5,20},{52,5,20},{54,5,20},{56,4,16},{58,6,16},{60,7,15}};
int main(void){unsigned count=0;
 for(int t=0;t<7;t++)for(int n=0;n<9;n++)for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int gap=-1;gap<=9;gap++)for(int active=0;active<2;active++){
  int right=v==m,ox=15,x=ox+(right?-gap:gap);BarbarianState base={0};
  base.sens=m?9:6;base.xA=v?ox:x;base.xB=v?x:ox;base.joueurA=v?moves[n][0]+m:guards[t][m];base.joueurB=v?guards[t][m]:moves[n][0]+m;
  base.spriteA=v?0:guards[t][2];base.spriteB=v?guards[t][2]:0;base.protegeDA=v?0:guards[t][4];base.protegeDB=v?guards[t][4]:0;
  if(n==3||n==4){if(v)base.spriteA=n==4?29:27;else base.spriteB=n==4?29:27;}
  BarbarianBodyX(&base,0,m?0:15);BarbarianBodyX(&base,1,m?15:0);
  base.yFA=base.yFB=15;base.yTA=base.yTB=16;base.yMA=base.yMB=18;base.yGA=base.yGB=20;
  int weapon=ox+(active?(right?4-moves[n][1]:moves[n][1]):(right?4:0));
  if(v){base.xAttA=weapon;base.yAttA=moves[n][2];}else{base.xAttB=weapon;base.yAttB=moves[n][2];}
  base.vieA=base.vieB=1;base.scoreA=base.scoreB=12345;base.positionSANG=37;
  base.infoAdegatF=base.infoAdegatT=base.infoAdegatG=base.infoBdegatF=base.infoBdegatT=base.infoBdegatG=127;
  BarbarianState old=base,actual=base,expected=base;u8 want=LegacyContact(&old,v);
  int immune=!active || (n==6&&guards[t][2]==17) || (t==4&&n==5);
  if(n==8 && guards[t][2]==17 && (t!=1&&t!=2 || gap<5 || gap>7))immune=1;
  if(n==8 && (t==0||t==4) && gap==7)immune=1;
  if(immune){want=0;old=base;}
  else if(n==8&&t==1){want=guards[t][m];old=base;}
  else if(t==4&&n==2&&want==76)want=68+2*m;
  if(n<6){
   old=base;want=0;
   if(active&&gap>0&&gap<=maxima[n][t]){
    want=n>=3?72+2*m:n==1&&t==4?76:68+2*m;
    old.positionSANG=moves[n][2];
    if(n==0){if(v)old.infoBdegatT=-128;else old.infoAdegatT=-128;}
    if((n==2&&t!=4)||n==5){if(v)old.infoBdegatG=-128;else old.infoAdegatG=-128;}
   }
  }
  if(n==7 && active && gap>0){
   int limit=t==0?5:t==4?7:6;
   if(guards[t][2]==17 && t!=2 && (gap==6||gap==7)){want=guards[t][m];old=base;}
   else if(gap>limit){want=0;old=base;}
   else{want=68+2*m;old=base;old.positionSANG=16;if(v)old.infoBdegatT=-128;else old.infoAdegatT=-128;}
  }
  expected.positionSANG=old.positionSANG;
  expected.infoAdegatF=old.infoAdegatF;expected.infoAdegatT=old.infoAdegatT;expected.infoAdegatG=old.infoAdegatG;
  expected.infoBdegatF=old.infoBdegatF;expected.infoBdegatT=old.infoBdegatT;expected.infoBdegatG=old.infoBdegatG;
  assert(BarbarianContact(&actual,v)==want);assert(memcmp(&actual,&expected,sizeof actual)==0);
#ifdef BARB_CONTACT_FIXTURES
  u8 arg=v;fwrite(&base,1,sizeof base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&arg,1,1,stdout);
#endif
  count++;
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u guard contact cases, role/facing, ranges, pulses, counters and complete state writes\n",count);
#endif
}
'''
code=code.replace('MAXIMA',','.join('{'+','.join(map(str,row))+'}' for row in maxima))
O=R/'build/amiga-guard-contacts';(O/'guard.c').write_text(ns['ns']['prefix']+ns['legacy']+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'guard.c'),'-o',str(O/'guard')],check=True);subprocess.run([str(O/'guard')],check=True)
