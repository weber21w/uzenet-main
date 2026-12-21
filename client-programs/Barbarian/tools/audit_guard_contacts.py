"""Audit ordinary strikes against guard phases without changing production rules.

Raw actor distance is intentionally reported separately from rendered distance.
"""
from pathlib import Path
import argparse,csv,hashlib,json,subprocess,sys
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();O=a.output.resolve();O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R/'tests'));ns={'__file__':str(R/'tests/check_logic.py')};exec((R/'tests/check_logic.py').read_text().split("driver = r'''")[0],ns)
attacks=[('neck',46,14,67,12),('middle',48,14,23,4),('knee',50,14,12,3),('web_first',52,7,5,1),('web_second',52,21,7,2),('kick',54,7,28,6),('headbutt',56,7,34,8),('decapitation',58,28,26,5),('front',60,14,32,7)]
code=r'''
int main(void){
 const int attack[][2]={ROWS};
 const int guard[][4]={{38,6,80,0},{38,17,75,0},{39,17,81,0},{42,17,63,0},{43,18,24,1},{28,17,64,2}};
 for(int n=0;n<9;n++)for(int b=0;b<2;b++)for(int m=0;m<2;m++){
  BarbarianState seed={0};seed.partie=2;seed.jeu=1;seed.sens=m?9:6;
  seed.xA=seed.xB=20;seed.reftemps=seed.reftempsB=100;seed.vieA=seed.vieB=12;
  seed.yFA=seed.yFB=15;seed.yTA=seed.yTB=16;seed.yMA=seed.yMB=18;seed.yGA=seed.yGB=20;
  if(b){seed.joueurB=attack[n][0]+m;seed.Boccupe=1;}else{seed.joueurA=attack[n][0]+m;seed.Aoccupe=1;}
  for(int t=0;t<=attack[n][1];t++){
   seed.temps=100+t;seed.GOTOU=b?24:26;event_count=0;if(b)AfterB(&seed);else AfterA(&seed);
  }
  int right=b==m,v=!b,offset=(b?seed.xAttB-seed.xB:seed.xAttA-seed.xA),height=b?seed.yAttB:seed.yAttA;
  for(int t=0;t<6;t++)for(int gap=1;gap<=8;gap++){
   BarbarianState g={0};g.sens=m?9:6;g.xA=b?20+(right?gap:-gap):20;g.xB=b?20:20+(right?gap:-gap);
   g.spriteA=b?guard[t][1]:0;g.spriteB=b?0:guard[t][1];
   int own=guard[t][0]+(guard[t][0]==28?3*m:2*m);
   g.joueurA=b?own:attack[n][0]+m;g.joueurB=b?attack[n][0]+m:own;
   if(b)g.protegeDA=guard[t][3];else g.protegeDB=guard[t][3];
   g.yFA=g.yFB=15;g.yTA=g.yTB=16;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
   BarbarianBodyX(&g,0,m?0:15);BarbarianBodyX(&g,1,m?15:0);
   if(b){g.xAttB=g.xB+offset;g.yAttB=height;}else{g.xAttA=g.xA+offset;g.yAttA=height;}
   u8 result=BarbarianContact(&g,v);
   printf("%d,%d,%d,%d,%d,%d,%d,%d,%d\n",n,b,right,t,guard[t][2],gap,offset,height,result);
  }
 }
}
'''.replace('ROWS',','.join('{%d,%d}'%(x[1],x[2]) for x in attacks))
(O/'reach.c').write_text(ns['prefix']+'\n'.join(ns['wrappers'])+code);subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I',str(R),str(O/'reach.c'),'-o',str(O/'reach')],check=True)
text=subprocess.check_output([str(O/'reach')],text=True);profiles=json.loads((R/'build/amiga-other/original-tables.json').read_text())['profiles'];rows=[]
for line in text.splitlines():
 n,b,right,t,selector,gap,offset,height,result=map(int,line.split(','));name,state,age,attacker_selector,profile=attacks[n]
 original=[r for r in profiles[str(profile)] if r['victim_selector']==selector]
 rows.append(dict(attack=name,attacker=b,right=bool(right),guard=t,selector=selector,gap=gap,port_reaction=result,original_reactions=original))
report=dict(cases=len(rows),rows=rows)
(O/'results.json').write_text(json.dumps(report,indent=2)+'\n')
for t in range(6):
 print('GUARD',t)
 for name,*_ in attacks:
  rs=[r for r in rows if r['guard']==t and r['attack']==name and r['attacker']==0 and r['right']]
  print(name,'port',[(r['gap'],r['port_reaction']) for r in rs if r['port_reaction']], 'original',[(r['allowed_distances'],r['next_state'],r['points'],r['health_mode']) for r in rs[0]['original_reactions']])
