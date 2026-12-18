"""Capture all 49 winner/victim native fatality combinations, with provenance."""
import json,subprocess,sys
from pathlib import Path
from pack_fatal_pair import pack_pair
R=Path(__file__).resolve().parents[1]
names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
paths=[[6],[],[7],[7,7],[5],[5,7],[5,7,7]]
for i,name in enumerate(names):
 for j,victim in enumerate(names):
  tag=f'fatal-pair-{i}-{j}';out=R/'build'/tag
  if (out/'clip.json').exists():continue
  if (out/'capture.json').exists():pack_pair(out);continue
  events=json.loads((R/f'build/fatal-{name}-inputs.json').read_text())
  # P2 starts on Sub-Zero; one left reaches Kano, then use P1's known path.
  if j!=2:
   for k,d in enumerate([6]+paths[j]):events.append(dict(start=1310+k*10,end=1312+k*10,buttons=[d],port=1))
  ip=R/f'build/{tag}-inputs.json';ip.write_text(json.dumps(events))
  trigger=max(e['start'] for e in events);start=(trigger+7)//4*4
  subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start',str(start),'--end',str(start+400),'--every','4','--output',tag,'--inputs',str(ip),'--patches',str(R/f'build/fatal-{name}-patches.json'),'--vdp'],check=True)
  pack_pair(out)
