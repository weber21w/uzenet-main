"""Independent original-disk roll phase/displacement/contact facts."""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
f=json.loads((R/'data/amiga-rom-rolls.json').read_text())
code=r'''
#include <assert.h>
int main(void){unsigned count=0;
 const int poses[2][5]={FORWARDPOSE,BACKPOSE},moves[2][5]={FORWARDMOVE,BACKMOVE};
 for(int b=0;b<2;b++)for(int m=0;m<2;m++)for(int back=0;back<2;back++){
  BarbarianState g;memset(&g,0,sizeof g);g.partie=2;g.jeu=1;g.sens=m?9:6;
  int right=b==m,far=right?32:5,start=right?16:21;
  g.xA=b?far:start;g.xB=b?start:far;g.xFA=g.xTA=g.xMA=g.xGA=g.xA+4;g.xFB=g.xTB=g.xMB=g.xGB=g.xB;
  g.vieA=g.vieB=12;g.reftemps=g.reftempsB=100;g.levier1=g.levier2=5;
  g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
  s8 *state=b?&g.joueurB:&g.joueurA,*busy=b?&g.Boccupe:&g.Aoccupe;
  *state=back?36+m:32+2*m;*busy=1;int expected=start;
  for(int t=0;t<=35;t++){
   g.temps=100+t;g.GOTOU=b?24:26;event_count=0;if(b)AfterB(&g);else AfterA(&g);
   if(t<35&&t%7==0)expected+=moves[back][t/7]*(right?1:-1);
   int x=b?g.xB:g.xA,pose=b?g.spriteB:g.spriteA;
   if(x!=expected){fprintf(stderr,"x b%d m%d back%d t%d %d!=%d\n",b,m,back,t,x,expected);return 1;}
   assert(pose==(t==35?0:poses[back][t/7]));assert(*busy==(t<35));
   if(t==35)assert(*state==m);
   if(t<35){int pulse=!back&&(t==7||t==14||t==21);
    assert((b?g.xAttB:g.xAttA)==x+(pulse?(right?5:-1):(right?0:4)));
   }
   unsigned sound=0;for(unsigned i=0;i<event_count;i++)sound+=events[i].sample==BARB_SFX_ROLL;
   assert(sound==(t==14));count++;
  }
 }
 printf("PASS: %u original roll phase/displacement/pulse/sound states, both actors/facings\n",count);
}
'''
for key,value in {'FORWARDPOSE':f['forward']['port_poses'],'BACKPOSE':f['backward']['port_poses'],'FORWARDMOVE':f['forward']['world_dx'],'BACKMOVE':f['backward']['world_dx']}.items():code=code.replace(key,'{'+','.join(map(str,value))+'}')
out=R/'build/amiga-roll-fix';out.mkdir(exist_ok=True);(out/'rolls.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'rolls.c'),'-o',str(out/'rolls')],check=True)
subprocess.run([str(out/'rolls')],check=True)
