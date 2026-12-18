"""Reproducible diagonal kick and late-input Pit captures from the reference ROM."""
import json,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
names=['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']
def capture(folder,start,end,every,events,patches,resume=None):
    output=R/'build'/folder;metadata=output/'capture.json'
    if metadata.exists():
        old=json.loads(metadata.read_text())
        if all(old.get(k)==v for k,v in dict(start=start,end=end,every=every,inputs=events,patches=patches).items()) and all((output/Path(frame['file']).with_suffix('.vdp')).exists() and (output/Path(frame['file']).with_suffix('.wram')).exists() for frame in old['frames']):return
    ip=R/'build'/f'{folder}-inputs.json';pp=R/'build'/f'{folder}-patches.json'
    ip.write_text(json.dumps(events));pp.write_text(json.dumps(patches))
    args=[sys.executable,str(R/'tools/capture_reference.py'),'--start',str(start),'--end',str(end),'--every',str(every),'--output',folder,'--inputs',str(ip),'--patches',str(pp),'--vdp']
    if resume:args+=['--resume',str(resume),'--resume-frame','2280']
    subprocess.run(args,cwd=R,check=True)
for name in names:
    events=[dict(start=2340,end=2342,buttons=[4,7]),dict(start=2352,end=2356,buttons=[8])]
    patches=[dict(frame=2336,wram_offset=a,value=v) for a,v in [(0xcb48,460),(0xcb4a,0),(0xcc48,700),(0xcc4a,0)]]
    capture(f'jump-kick-{name}',2352,2380,2,events,patches,R/f'build/walk-{name}/final.state')
for victim in range(7):
    source=json.loads((R/f'build/fatal-pair-pit-{victim}/capture.json').read_text())
    events=[e for e in source['inputs'] if e['start']<3685]
    # The original 3690 input falls inside the FINISH grace period.
    events += [dict(start=3760,end=3790,buttons=[5]),dict(start=3770,end=3774,buttons=[1])]
    capture(f'pit-corrected-{victim}',3772,4172,4,events,source['patches'])
