"""Capture native crouch, block, crouch-block and neutral jump for all fighters."""
import argparse,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
a=argparse.ArgumentParser();a.add_argument('--fighter');args=a.parse_args()
for fighter in ([args.fighter] if args.fighter else ['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']):
    events=[e for e in json.loads((ROOT/f'build/combat-{fighter}-inputs.json').read_text()) if e['start']<2050]
    events += [dict(start=2100,end=2140,buttons=[5]),dict(start=2180,end=2220,buttons=[0]),dict(start=2260,end=2300,buttons=[0,5]),dict(start=2340,end=2342,buttons=[4])]
    p=ROOT/f'build/movement-{fighter}-inputs.json';p.write_text(json.dumps(events,indent=2))
    subprocess.run([sys.executable,str(ROOT/'tools/capture_reference.py'),'--start','2096','--end','2410','--every','1','--output','movement-'+fighter,'--inputs',str(p),'--vdp'],check=True,cwd=ROOT)
