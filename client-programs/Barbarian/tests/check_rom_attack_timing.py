"""Check production phases against the independently extracted original scripts.

All four actor/facing combinations, exact attack-check pulses, no residual
movement, duration and sound entry; legacy collision outcomes remain separate.
"""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
plan=json.loads((R/'data/amiga-rom-attack-timing.json').read_text())['rows'][:8]
init=[]
for r in plan:
 poses=r['poses']+[0]*(7-len(r['poses']))
 attack=sum((1<<i) for i,p in enumerate(r['attack_profiles']) if p)
 miss=sum(1<<x['phase'] for x in r['sound_commands'] if x['index']==1)
 init.append('{'+','.join(map(str,[r['port_state'],r['duration'],attack,*poses,miss]))+'}')
code=r'''
#include <assert.h>
static const int plan[][11]={PLAN};
int main(void){
 unsigned checked=0;
 for(unsigned row=0;row<8;row++)for(int b=0;b<2;b++)for(int mirror=0;mirror<2;mirror++){
  BarbarianState g={0};g.xA=g.xB=20;g.distance=30;g.sens=mirror?9:6;g.partie=2;
  g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;g.vieA=g.vieB=12;
  int state=plan[row][0]+mirror,right=b==mirror,dir=right?1:-1;
  if(b)g.xA=right?35:5;else g.xB=right?35:5;
  if(b){g.joueurB=state;g.Boccupe=1;g.xAttB=right?20:24;}else{g.joueurA=state;g.Aoccupe=1;g.xAttA=right?20:24;}
  for(int t=0;t<=plan[row][1];t++){
   g.temps=t;g.GOTOU=b?24:26;event_count=0;if(b)AfterB(&g);else AfterA(&g);
   int pose=b?g.spriteB:g.spriteA,x=b?g.xB:g.xA,weapon=b?g.xAttB:g.xAttA;
   int busy=b?g.Boccupe:g.Aoccupe;
   if(t<plan[row][1]){
    int expected=plan[row][3+t/7];
    if(pose!=expected){fprintf(stderr,"pose state%d b%d mirror%d t%d got%d expected%d\n",state,b,mirror,t,pose,expected);return 1;}
    assert(busy);
    int pulse=(t%7==0)&&((plan[row][2]>>(t/7))&1);
    if((weapon!=(right?x:x+4))!=pulse){fprintf(stderr,"pulse state%d b%d mirror%d t%d x%d weapon%d expected%d\n",state,b,mirror,t,x,weapon,pulse);return 1;}
    int moves=t<7?2:t<14?3:t<21?4:t<42?5:6;
    assert(x==20+(row==6?dir*moves:0));
   }else assert(!busy);
   int miss=0,swing=0;
   for(unsigned i=0;i<event_count;i++){
    miss+=events[i].sample==BARB_SFX_MISS;
    swing+=events[i].sample==BARB_SFX_NECKSWING;
   }
   assert(miss==((t<plan[row][1]&&t%7==0)?((plan[row][10]>>(t/7))&1):0));
   assert(swing==(row==6&&t==7));
   if(t<plan[row][1]){
    int wantedGrunts=(row==0||row==1||row==2||row==3||row==7)&&t>=7;
    assert(g.songrogne==wantedGrunts);
   }
   checked++;
  }
 }
 printf("PASS: %u original-script phase/pulse states, both actors and both facings\n",checked);
}
'''.replace('PLAN',','.join(init))
out=R/'build/amiga-timing-fix';out.mkdir(exist_ok=True)
(out/'rom-phases.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'rom-phases.c'),'-o',str(out/'rom-phases')],check=True)
subprocess.run([str(out/'rom-phases')],check=True)
