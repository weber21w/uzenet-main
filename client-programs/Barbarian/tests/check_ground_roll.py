"""Independent standing/idle roll rule and contact state-write bounds."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
f=json.loads((R/'data/amiga-ground-roll.json').read_text())
code=r'''
#include <assert.h>
int main(void){unsigned n=0;const int reach[]={REACH};
 for(int victim=0;victim<2;victim++)for(int mirror=0;mirror<2;mirror++)for(int pose=0;pose<4;pose++)for(int phase=0;phase<3;phase++)for(int gap=-2;gap<8;gap++)for(int active=0;active<2;active++){
  BarbarianState g;memset(&g,0,sizeof g);int ownright=victim==mirror,dir=ownright?-1:1,ox=15,x=ox+dir*gap;
  g.sens=mirror?9:6;g.xA=victim?ox:x;g.xB=victim?x:ox;g.joueurA=victim?32+2*mirror:mirror;g.joueurB=victim?mirror:32+2*mirror;
  g.spriteA=victim?12+phase:pose;g.spriteB=victim?pose:12+phase;
  g.xAttA=victim?ox+(active?(ownright?-1:5):(ownright?4:0)):x;g.xAttB=victim?x:ox+(active?(ownright?-1:5):(ownright?4:0));
  g.yGA=g.yGB=20;g.positionSANG=37;g.vieA=g.vieB=1;g.scoreA=g.scoreB=12345;
  BarbarianState expected=g;int trip=active&&gap>=0&&gap<=reach[phase];if(trip)expected.positionSANG=20;
  int got=BarbarianContact(&g,victim),want=trip?72+2*mirror:0;
  assert(got==want);assert(memcmp(&g,&expected,sizeof g)==0);n++;
 }
 printf("PASS: %u standing/idle roll range and bounded-state-write cases\n",n);
}
'''.replace('REACH',','.join(map(str,f['max_forward_gaps'])))
O=R/'build/amiga-ground-roll';(O/'ground.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'ground.c'),'-o',str(O/'ground')],check=True);subprocess.run([str(O/'ground')],check=True)
