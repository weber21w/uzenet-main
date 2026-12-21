"""Capture production host attack phases and summarize original RAM traces.

This audits two independent implementations; it does not assert equivalence to
an SDL/remake reference. See docs/amiga-attack-timing.md for interpretation.
"""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
out=R/'build/amiga-attacks';out.mkdir(parents=True,exist_ok=True)
driver=r'''
int main(void){
 for(int state=46;state<=62;state+=2){
  BarbarianState g={0};g.joueurA=state;g.joueurB=0;g.Aoccupe=1;
  g.xA=5;g.xB=35;g.distance=30;g.sens=6;g.partie=2;
  g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
  g.vieA=g.vieB=12;
  for(int t=0;t<85;t++){
   g.temps=t;g.GOTOU=26;event_count=0;AfterA(&g);
   printf("%d,%d,%d,%d,%d,%d,%d\n",state,t,g.joueurA,g.spriteA,g.xA,g.xAttA,g.Aoccupe);
   if(g.joueurA!=state)break;
  }
 }
 const int states[]={46,48,50,52,54,56,58,60,4};
 const int sticks[]={8,6,2,1,9,3,4,7,6};
 for(unsigned i=0;i<9;i++){
  BarbarianState g={0};g.xA=5;g.xB=35;g.distance=30;g.sens=6;g.partie=2;
  g.yTA=16;g.yGA=20;g.yMA=18;g.vieA=g.vieB=12;
  for(int t=0;t<180;t++){
   g.temps=t;g.GOTOU=g.Aoccupe?26:0;g.levier1=sticks[i];g.attaqueA=i<8;event_count=0;
   AfterA(&g);
   fprintf(stderr,"%d,%d,%d,%d,%d,%d\n",states[i],t,g.joueurA,g.spriteA,g.reftemps,g.Aoccupe);
  }
 }
}
'''
(out/'port-phases.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+driver)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'port-phases.c'),'-o',str(out/'port-phases')],check=True)
host=subprocess.run([str(out/'port-phases')],text=True,capture_output=True,check=True)
port_output=host.stdout
(out/'port-held.csv').write_text('attack,tick,state,pose,reference,busy\n'+host.stderr)
(out/'port-phases.csv').write_text('initial_state,tick,state,pose,x,attack_x,busy\n'+port_output)
results={}
for p in sorted(out.glob('*/trace.json')):
 trace=json.loads(p.read_text());rows=[]
 for row in trace['frames']:
  b=(p.parent/row['ram']).read_bytes();assert len(b)==0x4000
  row['actors']=[dict(pose=b[a+12],previous_pose=b[a+13],script_index=b[a+14],state=b[a+15],x=int.from_bytes(b[a+8:a+10],'big')) for a in [0x178,0xcc8]]
  rows.append(row)
 assert all(b['cia_a_tod']-a['cia_a_tod']==1 for a,b in zip(rows,rows[1:]))
 transitions=[]
 for row in rows:
  actor=row['actors'][0]
  if not transitions or actor!=transitions[-1]['actor']:
   transitions.append(dict(field=row['index'],actor=actor))
 results[p.parent.name]=dict(keys=trace['keys'],fields=len(rows)-1,transitions=transitions)
(out/'attack-summary.json').write_text(json.dumps(results,indent=2)+'\n')
for name,r in results.items():
 print(name,[(x['field'],x['actor']['pose'],x['actor']['script_index'],hex(x['actor']['state'])) for x in r['transitions']])
print('PORT')
for state in range(46,63,2):
 rows=[list(map(int,line.split(','))) for line in port_output.splitlines()]
 rows=[x for x in rows if x[0]==state];last=None;changes=[]
 for x in rows:
  key=(x[2],x[3],x[6])
  if key!=last:changes.append((x[1],*key));last=key
 print(state,changes)
