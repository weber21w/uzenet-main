"""Verify compact air initialization against its independent modular formula."""
import argparse,hashlib,json,struct
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();d=MechanicsAVR(folder);cases=0;worst=0
for slot in(0,1):
    for age in range(256):
        # Exhaust every age in each real trajectory; enumerate arbitrary ABI
        # bytes at the zero/minimum/maximum boundary ages as well.
        directions=(0,1,2,3,127,128,255)if age in(0,3,4,255)else(0,1,2)
        for direction in directions:
            for face in((0,1,2,255)if age in(0,3,4,255)else(0,1)):
                for strength in((0,1,2,255)if age in(0,3,4,255)else(0,1,2)):
                    d.fresh();initial_vy=(1344 if direction==1 else 1392 if direction==2 else 1368)
                    initial_vx=(597 if direction==1 else-682 if direction==2 else 0)
                    ax=-3 if direction==1 else 3 if direction==2 else 0;n=max(4,age)-4
                    height=(n*initial_vy-30*n*(n-1))&65535;vy=(initial_vy-60*n)&65535
                    vx=initial_vx+ax*n;boost=170 if strength==0 else 256 if strength==1 else 341
                    vx+=-boost if vx<0 else boost
                    if face:vx=-vx
                    expected=struct.pack('<HHHHB',height,vy,vx&65535,4096,0)
                    d.call('AirInit',d.sym['game']+83+slot*9,age,direction,face,strength)
                    assert d.get('game',9,83+slot*9)==expected,(slot,age,direction,face,strength)
                    cases+=1;worst=max(worst,d.cycles)
    print(slot,'all byte ages and trajectory boundaries matched',flush=True)
report=dict(passed=True,cases=cases,all_byte_ages=True,both_slots=True,arbitrary_ABI_boundary_bytes=True,
    independent_closed_form=True,callee_ABI=True,maximum_function_cycles=worst,hardware_tested=False,
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'compact-air-init-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
