"""Compare original-game captures/tables with current port gameplay probes.

Read-only to production code and ROMs. Outputs under build/amiga-other.
"""
from pathlib import Path
import json,subprocess,sys
R=Path(__file__).resolve().parents[1];out=R/'build/amiga-other';out.mkdir(exist_ok=True)
sys.path.insert(0,str(R/'tests'))
ns={'__file__':str(R/'tests/check_logic.py')}
exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
driver=r'''
static void init(BarbarianState *g){
 memset(g,0,sizeof *g);g->xA=12;g->xB=30;g->distance=18;g->sens=6;g->partie=2;
 g->yFA=g->yFB=15;g->yTA=g->yTB=16;g->yMA=g->yMB=18;g->yGA=g->yGB=20;
 g->vieA=g->vieB=12;g->xAttA=12;g->xAttB=34;
 g->xFA=g->xTA=g->xMA=g->xGA=16;g->xFB=g->xTB=g->xMB=g->xGB=30;
}
int main(void){
 const int states[]={24,26,28,32,36,38,42,68,69,72,73,78,80};
 for(unsigned i=0;i<sizeof states/sizeof *states;i++){
  BarbarianState g;init(&g);g.joueurA=states[i];g.Aoccupe=1;
  for(int t=0;t<120;t++){
   g.temps=t;g.GOTOU=26;event_count=0;AfterA(&g);
   printf("state,%d,%d,%d,%d,%d,%d,%d,%d\n",states[i],t,g.joueurA,g.spriteA,g.xA,g.Aoccupe,g.vieA,g.scoreB);
   if(g.joueurA!=states[i])break;
  }
 }
 const int sticks[]={8,2,1,3,9,7,4};
 for(unsigned i=0;i<7;i++){
  BarbarianState g;init(&g);
  for(int t=0;t<112;t++){
   g.temps=t;g.GOTOU=g.Aoccupe?26:0;g.levier1=t<72?sticks[i]:5;g.attaqueA=0;event_count=0;
   AfterA(&g);
   printf("input,%d,%d,%d,%d,%d,%d,%d,%d\n",sticks[i],t,g.joueurA,g.spriteA,g.xA,g.Aoccupe,g.vieA,g.scoreB);
  }
 }
 const int attacks[]={46,48,50,52,54,56,58,60};
 const int age[]={14,14,14,21,7,7,28,14};
 for(unsigned i=0;i<8;i++){
  BarbarianState g;init(&g);g.joueurA=attacks[i];g.Aoccupe=1;g.decapiteB=1;
  for(int t=0;t<=age[i];t++){
   if(t==age[i]){g.xB=g.xA+4;g.xFB=g.xTB=g.xMB=g.xGB=g.xB;g.joueurB=0;g.Boccupe=0;g.decapiteB=1;}
   g.temps=t;g.GOTOU=26;event_count=0;AfterA(&g);AfterB(&g);
   fprintf(stderr,"hittrace %d t%d x%d/%d s%d/%d hp%d score%d weapon%d height%d\n",attacks[i],t,g.xA,g.xB,g.joueurA,g.joueurB,g.vieB,g.scoreA,g.xAttA,g.yAttA);
  }
  printf("hit,%d,%d,%d,%d,%d,%d,%d,%d\n",attacks[i],age[i],g.joueurB,g.spriteB,g.xB,g.Boccupe,g.vieB,g.scoreA);
 }
}
'''
(out/'port-other.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+driver)
subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(out/'port-other.c'),'-o',str(out/'port-other')],check=True)
host=subprocess.run([str(out/'port-other')],text=True,capture_output=True,check=True)
s=host.stdout
(out/'hittrace.txt').write_text(host.stderr)
(out/'port-other.csv').write_text('kind,initial_state_or_stick,tick,state,pose,x,busy,health,opponent_score\n'+s)
for line in s.splitlines():
 if line.startswith('hit,'):print(line)
results={}
for p in sorted(out.glob('*/trace.json')):
 t=json.loads(p.read_text());rows=[]
 for r in t['frames']:
  b=(p.parent/r['ram']).read_bytes();actors=[]
  for a in [0x178,0xcc8]:
   actors.append(dict(state=b[a+15]&127,completed=bool(b[a+15]&128),index=b[a+14],pose=b[a+12],x=int.from_bytes(b[a+8:a+10],'big'),health=int.from_bytes(b[a+36:a+40],'big')))
  rows.append(dict(field=r['index'],cia_a_tod=r['cia_a_tod'],actors=actors))
 assert all(b['cia_a_tod']-a['cia_a_tod']==1 for a,b in zip(rows,rows[1:]))
 changes=[]
 for r in rows:
  actor=r['actors'][0]
  if not changes or actor!=changes[-1]['actor']:changes.append(dict(field=r['field'],actor=actor))
 results[p.parent.name]=dict(keys=t['keys'],fields=len(rows)-1,held_fields=t.get('held_fields'),release_fields=t.get('release_fields'),transitions=changes)
(out/'summary.json').write_text(json.dumps(results,indent=2)+'\n')
for name,r in results.items():print(name,[(x['field'],x['actor']) for x in r['transitions']])
