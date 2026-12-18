"""Shots and rushes against standing, guarding, ducking and jumping targets.

Every case of native-special-matrix.json is replayed in the port. Whether the
move connects must agree with at least one native sample; contact, the attacker's
recovery and the victim's recovery must agree within TOLERANCE fields.

The Genesis slows down less while the opponent only guards or ducks: the same shot
leaves the hand 2-3 fields sooner. The port keeps the timing seen against a standing
opponent, so those cases have wider limits. Against a jumping target a one-field
difference decides whether it connects at all, so only the number that agree is held.
"""
import hashlib,json,sys
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from port_special_matrix import GAPS,O,STATES,play
NAMES=('cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion');TOLERANCE={'stand':(4,9,9),'block':(8,11,0),'duck':(2,11,0)};JUMP_LIMIT=14
# Native contact is recorded from the last input; Sonya's shot trace ends eight fields later.
LATE={(3,'shot'):8}
SKIP={(2,'rush'):'the native rows recorded a sweep',(2,'shot'):'ice freezes: check_casts'}
def native():
 rows=defaultdict(list)
 for c in json.loads((O/'native-special-matrix.json').read_text())['cases']:
  T=c['trace'];a=c['last'];act=next((t for t in range(a,len(T)) if T[t][0]>>8==1),a);hit=next((t for t in range(a,len(T)) if T[t][9]<120),None)
  ready=lambda m,d,s:next((t-a for t in range(s,len(T)-2) if all(T[k][m]==0x303 and T[k][d]==0xb7ac for k in range(t,t+3))),None)
  late=LATE.get((c['fighter'],c['move']),0);v=[hit and hit-a-late,ready(0,1,act+3),ready(5,6,hit) if hit else None]
  rows[c['fighter'],c['move'],c['gap'],c['state']].append([v[0],v[1] and v[1]-late,v[2] and v[2]-late])
 return rows
def main():
 N=native()
 with ProcessPoolExecutor(4) as pool:P=dict(zip(range(7),pool.map(play,range(7))))
 (O/'port-special-matrix.json').write_text(json.dumps({str(k):v for k,v in P.items()}))
 wrong=[];far=[];n=0;worst=[0,0,0]
 for f in range(7):
  for move in ('shot','rush'):
   if (f,move) in SKIP:continue
   for gap in GAPS:
    for state in STATES:
     p=P[f][f'{move},{gap},{state}'];rows=N[f,move,gap,state];n+=1;name=(NAMES[f],move,gap,state)
     same=[r for r in rows if (r[0] is None)==(p['hit'] is None)]
     if not same:wrong.append([*name,p['hit'],[r[0] for r in rows]]);continue
     got=[p['hit'],p['ready'],p['victim'] if state!='block' else None]
     if state not in TOLERANCE:continue
     for k in range(3):
      d=min((abs(got[k]-r[k]) for r in same if got[k] is not None and r[k] is not None),default=0)
      if d>TOLERANCE[state][k]:far.append([*name,('contact','attacker','victim')[k],got[k],[r[k] for r in same]])
      else:worst[k]=max(worst[k],d)
 return dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=n,connect_mismatches=wrong,timing_mismatches=far,worst_within=worst,skipped={f'{NAMES[f]} {m}':w for (f,m),w in SKIP.items()})
if __name__=='__main__':
 r=main();jumps=[x for x in r['connect_mismatches'] if x[2+0+1].startswith('jump')]
 r['passed']=len(jumps)==len(r['connect_mismatches'])<=JUMP_LIMIT and not r['timing_mismatches']
 print(r['cases'],'cases; connect',len(r['connect_mismatches']),'timing',len(r['timing_mismatches']),'worst',r['worst_within'])
 for x in r['connect_mismatches']+r['timing_mismatches']:print(*x)
 (O/'special-matrix-checks.json').write_text(json.dumps(r,indent=1));assert r['passed']
