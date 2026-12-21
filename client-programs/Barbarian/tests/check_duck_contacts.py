"""Original ducking immunity plus preserved lower attacks and transition contacts."""
from pathlib import Path
import hashlib,json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_contact_legacy.py')};exec((R/'tests/check_contact_legacy.py').read_text().split("code=r'''")[0],ns)
facts=json.loads((R/'data/amiga-duck-contacts.json').read_text())
assert hashlib.sha256((R/'build/amiga-other/original-tables.json').read_bytes()).hexdigest()==facts['source_sha256']
for target in facts['targets']:
 if target['name'] not in ('crouch_entry','crouch_rise'):
  assert all(not target['reactions'][n] for n in ['5','7','8','12'])
 else:
  decap=target['reactions']['5'];assert decap and all(r['points']==125 and r['health_mode']==1 for r in decap)

code=r'''
#include <assert.h>
static unsigned count;
static const u8 targets[][3]={{27,10,58},{50,24,10},{50,10,11},{50,25,12},{50,25,91},{50,10,57}};
static const u8 high[][3]={{46,7,16},{56,4,16},{58,6,16},{60,7,15}};
static const u8 low[][3]={{48,6,18},{50,7,20},{52,5,20},{54,5,20}};
static void check(BarbarianState *base,u8 v,int immune,int active){
 BarbarianState actual=*base,expected=*base,old=*base;u8 want=0;
 if(!immune&&active){
  want=LegacyContact(&old,v);expected.positionSANG=old.positionSANG;
  expected.infoAdegatF=old.infoAdegatF;expected.infoAdegatT=old.infoAdegatT;expected.infoAdegatG=old.infoAdegatG;
  expected.infoBdegatF=old.infoBdegatF;expected.infoBdegatT=old.infoBdegatT;expected.infoBdegatG=old.infoBdegatG;
 }
 u8 got=BarbarianContact(&actual,v);assert(got==want);assert(memcmp(&actual,&expected,sizeof actual)==0);
#ifdef BARB_CONTACT_FIXTURES
 fwrite(base,1,sizeof *base,stdout);fwrite(&expected,1,sizeof expected,stdout);fwrite(&want,1,1,stdout);fwrite(&v,1,1,stdout);
#endif
 count++;
}
static BarbarianState init(int target,int v,int m,int move,int offset,int height,int gap,int active){
 BarbarianState g={0};int right=v==m,ox=15,x=ox+(right?-gap:gap);
 g.sens=m?9:6;g.xA=v?ox:x;g.xB=v?x:ox;
 int state=targets[target][0]+(targets[target][0]==27?3*m:m);
 g.joueurA=v?move+m:state;g.joueurB=v?state:move+m;
 g.spriteA=v?0:targets[target][1];g.spriteB=v?targets[target][1]:0;
 g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
 BarbarianBodyX(&g,0,m?0:15);BarbarianBodyX(&g,1,m?15:0);
 int weapon=ox+(active?(right?4-offset:offset):(right?4:0));
 if(v){g.xAttA=weapon;g.yAttA=height;}else{g.xAttB=weapon;g.yAttB=height;}
 g.vieA=g.vieB=1;g.scoreA=g.scoreB=12345;g.positionSANG=37;
 g.infoAdegatF=g.infoAdegatT=g.infoAdegatG=g.infoBdegatF=g.infoBdegatT=g.infoBdegatG=127;
 return g;
}
int main(void){
 for(int t=0;t<6;t++)for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int move=0;move<4;move++)for(int gap=-2;gap<10;gap++)for(int active=0;active<2;active++){
  BarbarianState g=init(t,v,m,high[move][0],high[move][1],high[move][2],gap,active);check(&g,v,1,active);
 }
 for(int t=0;t<6;t++)for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int move=0;move<4;move++)for(int gap=4;gap<10;gap++)for(int active=0;active<2;active++){
  BarbarianState g=init(t,v,m,low[move][0],low[move][1],low[move][2],gap,active);check(&g,v,0,active);
 }
 /* Entry/rise keep their neck/decap contacts; fatality is tested through the
  * full reaction handlers in the native matrix. */
 for(int transition=0;transition<2;transition++)for(int v=0;v<2;v++)for(int m=0;m<2;m++)for(int move=0;move<2;move++)for(int gap=1;gap<7;gap++)for(int active=0;active<2;active++){
  int h=move?2:0;BarbarianState g=init(0,v,m,high[h][0],high[h][1],high[h][2],gap,active);
  if(v){g.spriteB=9;g.joueurB=(transition?28:26)+3*m;}else{g.spriteA=9;g.joueurA=(transition?28:26)+3*m;}
  check(&g,v,0,active);
 }
#ifndef BARB_CONTACT_FIXTURES
 printf("PASS: %u duck immunity, lower-attack, transition and bounded-write cases\n",count);
#endif
}
'''
O=R/'build/amiga-duck-contacts';(O/'duck.c').write_text(ns['ns']['prefix']+ns['legacy']+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'duck.c'),'-o',str(O/'duck')],check=True);subprocess.run([str(O/'duck')],check=True)
