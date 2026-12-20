#!/usr/bin/env python3
"""Count original work passes in already AVR-compared natural-loop inputs."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    from check_mainloop import FUNCTIONS
    from mainloop_oracle import reference
    from mainloop_vectors import cases
    directory=ROOT/'data/tests';native=directory/'mainloop-control/report.json'
    report=json.loads(native.read_text());assert report['passed']
    for p,h in report['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
    rom=Rom.read(source_rom());rows=[r for r in cases(rom) if r[0].startswith('demo-repeated-loop-')];results=[]
    for label,kind,actor,argument,before,video,pads,seed in rows:
        instances=[]
        class Counted(MPU):
            def __init__(self,**kwargs):
                super().__init__(**kwargs);self.work_passes=0;instances.append(self)
            def step(self):
                if self.pc==0x9a52:self.work_passes+=1
                return super().step()
        after,_,_,samples,_,_,_,_=reference(Counted,rom,FUNCTIONS[kind],actor,argument,before,video,pads,extra_waits=(0xdd7e,),apu_seed=seed)
        result=dict(name=label,source_work_passes=instances[0].work_passes,pad_samples=samples,source_return_flag=after[0x9c])
        assert result['source_work_passes']==4 and result['pad_samples']==32 and result['source_return_flag']==128
        assert any(r['name']==label and r['pad_samples']==samples for r in report['results'])
        results.append(result);print(label,result['source_work_passes'],'original work passes',flush=True)
    assert len(results)==3
    paths=('tools/audit_mainloop_repeats.py','tools/mainloop_vectors.py','tools/mainloop_oracle.py','tools/check_mainloop.py')
    out=dict(passed=True,scope='Original natural-loop pass counts for already AVR-compared repeated-loop cases; no full NMI/audio scheduling.',rom_sha256=rom.digest,sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths},results=results,native_comparison_report_sha256=sha256(native.read_bytes()).hexdigest())
    write_if_changed(directory/'mainloop-loop-audit.json',json.dumps(out,indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');main(p.parse_args())
