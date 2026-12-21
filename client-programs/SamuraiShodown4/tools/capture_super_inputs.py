"""Capture original super recognition with real staggered controller chords."""
import json,subprocess
from capture_next_specials import R,P,K,D,F,B
import sys
character=int(sys.argv[1]) if len(sys.argv)>1 else 0
kick="--kick" in sys.argv
if kick:P=K;F=B
from next_special_data import load
out=R/f'build/reference-timing/super-input-chords-{character}-{int(kick)}';out.mkdir(exist_ok=True);cases=[]
for finish in (False,True):
 for spacing in (0,1,2,4,8):
  dirs=[D,D|F,F,D,D|F]+([F] if finish else [])
  inputs={126+n*4+j:d for n,d in enumerate(dirs) for j in range(4)}
  end=126+4*(len(dirs)-1)
  for t in range(end,end+20):inputs[t]=dirs[-1]|sum(b for n,b in enumerate(P) if t>=end+n*spacing)
  cases.append(dict(name=f"{'forward' if finish else 'diagonal'}-{spacing}",strength=2,super=True,profile=44,inputs=inputs))
for mask in (P[0],P[1],P[2],P[0]|P[1],P[0]|P[2],P[1]|P[2]):
 dirs=[D,D|F,F,D,D|F,F]
 inputs={126+n*4+j:d for n,d in enumerate(dirs) for j in range(4)}
 for t in range(146,166):inputs[t]=F|mask
 cases.append(dict(name=f'buttons-{mask}',strength=2,super=True,profile=44,inputs=inputs))
(out/'plan.json').write_text(json.dumps(cases,indent=2));p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(720)))
with (out/'capture.log').open('w') as log:
 subprocess.run([str(R/'build/capture-next-specials.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),str(2400+720*len(cases)),'2400',str(character),'0','--sagat','14',str(p),'999'],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
result=[]
for c in load(out):
 rows=[r for r in c['rows'] if r['a'][6]==16]
 result.append(dict(name=c['name'],supers=sorted(set((r['a'][182],r['a'][119]) for r in rows)),first_tick=rows[0]['t'] if rows else None))
(out/'results.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
