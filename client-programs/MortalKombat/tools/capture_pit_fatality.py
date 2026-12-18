"""Native Pit fall for each victim; attacker remains outside the falling camera."""
import json,subprocess,sys
from pathlib import Path
from pack_fatal_pair import pack_pair
R=Path(__file__).resolve().parents[1];names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion'];paths=[[6],[],[7],[7,7],[5],[5,7],[5,7,7]]
for j,name in enumerate(names):
 out=R/f'build/fatal-pair-pit-{j}'
 if (out/'clip.json').exists():continue
 if (out/'capture.json').exists():pack_pair(out,pit=True);continue
 events=json.loads((R/'build/fatal-johnny-cage-inputs.json').read_text());events=[e for e in events if e['start']<3680]
 if j!=2:
  events += [dict(start=1310+k*10,end=1312+k*10,buttons=[d],port=1) for k,d in enumerate([6]+paths[j])]
 events += [dict(start=3685,end=3700,buttons=[5]),dict(start=3690,end=3694,buttons=[1])]
 patches=json.loads((R/'build/fatal-johnny-cage-patches.json').read_text())+[dict(frame=f,wram_offset=0xaabc,value=3) for f in range(1372,1800,2)]
 ip=out.with_name(out.name+'-inputs.json');ip.write_text(json.dumps(events));pp=out.with_name(out.name+'-patches.json');pp.write_text(json.dumps(patches))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start','3704','--end','4104','--every','4','--output',out.name,'--inputs',str(ip),'--patches',str(pp),'--vdp'],check=True)
 pack_pair(out,pit=True)
