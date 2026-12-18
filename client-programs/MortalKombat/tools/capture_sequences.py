"""Capture native round text and match-ending dizzy animations."""
import json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def run(*args):subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),*args,'--vdp'],cwd=ROOT,check=True)
run('--start','1400','--end','2100','--every','4','--output','sequence-start','--inputs','build/combat-kano-inputs.json')
for fighter in ['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']:
    events=json.loads((ROOT/f'build/ending-{fighter}-knockdown-inputs.json').read_text())
    events += [dict(start=3500,end=3540,buttons=[7]),dict(start=3540,end=3570,buttons=[6],port=1),dict(start=3600,end=3602,buttons=[1],port=1)]
    inputs=ROOT/f'build/finish-{fighter}-inputs.json';inputs.write_text(json.dumps(events,indent=2))
    patches=ROOT/f'build/finish-{fighter}-patches.json';patches.write_text(json.dumps([dict(frame=2340,wram_offset=0xcab6,value=1),dict(frame=3590,wram_offset=0xcab6,value=1)],indent=2))
    run('--start','3600','--end','3850','--every','1','--output','finish-'+fighter,'--inputs',str(inputs),'--patches',str(patches))
