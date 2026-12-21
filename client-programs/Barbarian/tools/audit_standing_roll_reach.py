"""Compare grounded-target roll reach with the executed original oracle; no game edits."""
from pathlib import Path
import argparse,csv,json,subprocess,sys
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--check',action='store_true');p.add_argument('--target',choices=['standing','crouch','high_guard','middle_guard','middle_prep','middle_exit','neck_windup','kick_active'],default='standing');args=p.parse_args();O=args.output.resolve();O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
code=r'''
int main(void){
 for(int a=0;a<2;a++)for(int m=0;m<2;m++)for(int phase=7;phase<=21;phase+=7)for(int gap=0;gap<=6;gap++){
  BarbarianState g;memset(&g,0,sizeof g);int right=a==m,dir=right?1:-1,v=!a;
  int ax=15-(a?0:dir*(phase==14?2:4)),vx=15+dir*gap;
  g.partie=2;g.jeu=1;g.sens=m?9:6;g.xA=a?vx:ax;g.xB=a?ax:vx;
  g.vieA=g.vieB=12;g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
  BarbarianBodyX(&g,0,m?0:15);BarbarianBodyX(&g,1,m?15:0);
  g.spriteA=a?TARGETPOSE:0;g.spriteB=a?phase/7+11:TARGETPOSE;
  g.joueurA=a?TARGETSTATE:32+2*m;g.joueurB=a?32+2*m:TARGETSTATE;g.Aoccupe=g.Boccupe=1;
  g.yAttA=a?14:20;g.yAttB=a?20:14;g.xAttB=ax+(right?5:-1);g.reftemps=g.reftempsB=100;
  g.temps=100+phase;event_count=0;
  if(v){g.GOTOU=26;AfterA(&g);AfterB(&g);}else{g.temps--;g.GOTOU=0;AfterPre(&g);AfterA(&g);}
  int state=v?g.joueurB:g.joueurA,trip=state==73+2*m;
  printf("%d,%d,%d,%d,%d,%d,%d\n",a,right,phase,gap,trip,v?g.vieB:g.vieA,v?g.scoreA:g.scoreB);
 }
}
'''
targets={'standing':('m',0,0),'crouch':('27+3*m',10,58),'high_guard':('39+2*m',17,81),'middle_guard':('43+2*m',18,24),'middle_prep':('42+2*m',17,63),'middle_exit':('28+3*m',17,64),'neck_windup':('46+m',17,65),'kick_active':('54+m',31,28)}
state,pose,selector=targets[args.target]
code=code.replace('TARGETSTATE',state).replace('TARGETPOSE',str(pose))
if args.target in ('neck_windup','kick_active'):
 age=3 if args.target=='neck_windup' else 10
 code=code.replace('g.temps=100+phase;event_count=0;',f'g.temps=100+phase;if(v)g.reftempsB=g.temps-{age+1};else g.reftemps=g.temps-{age+1};event_count=0;')
if args.target=='middle_exit':code=code.replace('g.vieA=g.vieB=12;', 'g.vieA=g.vieB=12;if(a)g.protegeDA=2;else g.protegeDB=2;')
profiles=json.loads((R/'build/amiga-roll-fix/original-roll-profiles.json').read_text())
(O/'reach.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'reach.c'),'-o',str(O/'reach')],check=True)
r=subprocess.run([str(O/'reach')],capture_output=True,text=True,check=True);original=json.loads((R/'build/amiga-roll-air/original-matrix/results.json').read_text());lookup={(x['attacker'],int(x['right']),x['selector'],x['gap']):x for x in original if x['victim_selector']==0}
rows=[]
for line in r.stdout.splitlines():
 a,right,phase,gap,trip,hp,score=map(int,line.split(','));ref=lookup.get((a,right,phase//7+35,gap));orig=int(ref['victim_state']==26) if ref else 0
 if args.target!='standing':
  orig=int(any(x['victim_selector']==selector and x['raw_reaction'][4]==26 and gap in x['raw_reaction'][:4] for x in profiles[str(phase//7+8)]))
 rows.append(dict(attacker=a,right=right,roll_phase=phase,gap=gap,original_trip=orig,port_trip=trip,port_health=hp,port_score=score,match=orig==trip))
with (O/'reach.csv').open('w') as f:
 w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
report=dict(target=args.target,original_selector=selector,cases=len(rows),differences=sum(not r['match'] for r in rows),rows=rows);(O/'results.json').write_text(json.dumps(report,indent=2)+'\n')
print(args.target,'roll reach comparison:',len(rows),'cases,',report['differences'],'differences')

if args.check:assert report["differences"]==0, report["differences"]
