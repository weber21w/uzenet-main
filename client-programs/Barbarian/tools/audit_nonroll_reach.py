"""Audit ordinary standing-target contacts without changing production rules.

Raw actor distance is intentionally reported separately from rendered distance.
"""
from pathlib import Path
import argparse,csv,hashlib,json,subprocess,sys
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--check-relative',action='store_true');p.add_argument('--output',type=Path,required=True);a=p.parse_args();O=a.output.resolve();O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
attacks=[('neck',46,14,67,12),('middle',48,14,23,4),('knee',50,14,12,3),('web_first',52,7,5,1),('web_second',52,21,7,2),('kick',54,7,28,6),('headbutt',56,7,34,8),('decapitation',58,28,26,5),('front',60,14,32,7)]
code=r'''
int main(void){
 const int attack[][2]={ROWS};
 for(int n=0;n<9;n++)for(int b=0;b<2;b++)for(int m=0;m<2;m++){
  BarbarianState seed={0};seed.partie=2;seed.jeu=1;seed.sens=m?9:6;
  seed.xA=seed.xB=20;seed.reftemps=seed.reftempsB=100;seed.vieA=seed.vieB=12;
  seed.yFA=seed.yFB=15;seed.yTA=seed.yTB=16;seed.yMA=seed.yMB=18;seed.yGA=seed.yGB=20;
  if(b){seed.joueurB=attack[n][0]+m;seed.Boccupe=1;}else{seed.joueurA=attack[n][0]+m;seed.Aoccupe=1;}
  for(int t=0;t<=attack[n][1];t++){
   seed.temps=100+t;seed.GOTOU=b?24:26;event_count=0;if(b)AfterB(&seed);else AfterA(&seed);
  }
  int right=b==m,v=!b,offset=(b?seed.xAttB-seed.xB:seed.xAttA-seed.xA),height=b?seed.yAttB:seed.yAttA;
  for(int gap=-2;gap<=8;gap++){
   BarbarianState g={0};g.sens=m?9:6;g.xA=b?20+(right?gap:-gap):20;g.xB=b?20:20+(right?gap:-gap);
   g.spriteA=g.spriteB=0;g.joueurA=b?m:attack[n][0]+m;g.joueurB=b?attack[n][0]+m:m;
   g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
   BarbarianBodyX(&g,0,m?0:15);BarbarianBodyX(&g,1,m?15:0);
   if(b){g.xAttB=g.xB+offset;g.yAttB=height;}else{g.xAttA=g.xA+offset;g.yAttA=height;}
   u8 result=BarbarianContact(&g,v);
   printf("%d,%d,%d,%d,%d,%d,%d\n",n,b,right,gap,offset,height,result);
  }
 }
}
'''.replace('ROWS',','.join('{%d,%d}'%(x[1],x[2]) for x in attacks))
(O/'reach.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'reach.c'),'-o',str(O/'reach')],check=True)
text=subprocess.check_output([str(O/'reach')],text=True);profiles=json.loads((R/'build/amiga-other/original-tables.json').read_text())['profiles'];rows=[]
for line in text.splitlines():
 n,b,right,gap,offset,height,result=map(int,line.split(','));name,state,age,selector,profile=attacks[n];ref=next(r for r in profiles[str(profile)] if r['victim_selector']==0)
 hit=gap>=0 and gap in ref['allowed_distances'];rows.append(dict(attack=name,attacker=b,right=bool(right),gap=gap,port_weapon_offset=offset,port_height=height,port_reaction=result,port_hit=bool(result),original_hit=hit,match=hit==bool(result)))
with (O/'reach.csv').open('w') as f:
 w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
summary=[]
for name,*_ in attacks:
 cases=[r for r in rows if r['attack']==name];ranges={}
 for r in cases:
  key=f"actor{r['attacker']}-{'right' if r['right'] else 'left'}";ranges.setdefault(key,dict(original=[],port=[]))
  if r['port_hit']:ranges[key]['port'].append(r['gap'])
  if r['original_hit']:ranges[key]['original'].append(r['gap'])
 summary.append(dict(attack=name,cases=len(cases),raw_distance_differences=sum(not r['match'] for r in cases),ranges=ranges));print(name,ranges)
relative=[]
head=next(v for v in summary if v['attack']=='headbutt')['ranges']
for item in summary:
 for key,ranges in item['ranges'].items():
  want=max(ranges['original'])-max(head[key]['original']);got=max(ranges['port'])-max(head[key]['port'])
  relative.append(dict(attack=item['attack'],orientation=key,original_extra_cells=want,port_extra_cells=got,match=want==got))
report=dict(production_sha256={e:r['sha256'] for e,r in json.loads((R/'default/editions/editions.json').read_text()).items()},cases=len(rows),raw_distance_differences=sum(not r['match'] for r in rows),normalization_verified=False,relative_reach_differences=sum(not r['match'] for r in relative),relative=relative,summary=summary,rows=rows)
(O/'results.json').write_text(json.dumps(report,indent=2)+'\n')
print('Relative reach versus headbutt:',len(relative),'comparisons,',report['relative_reach_differences'],'differences')
if a.check_relative:assert report['relative_reach_differences']==0
