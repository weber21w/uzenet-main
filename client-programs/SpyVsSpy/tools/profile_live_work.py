#!/usr/bin/env python3
"""Measure native work, composition and hot instructions without altering ROM."""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def main(a):
    elf=Path(a.elf).resolve();uze=elf.with_suffix('.uze')
    rows=[p for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3]
    symbols={p[2]:int(p[0],16) for p in rows};code=sorted((int(p[0],16)//2,p[2]) for p in rows if p[1] in ('t','T') and not p[2].startswith('__'))
    starts=[p[0] for p in code];directory=ROOT/('data/tests/live-work-profile' if elf.stem=='SpyLiveWorld' else 'data/tests/live-fast-profile');reports=[]
    with WorkEmulator(a.emulator,uze,directory/'emulator',filename='SpyVsSpy.uze') as emu:
        def stop(n):emu.command('RUN_TO '+str(symbols[n]//2));emu.wait();return emu.command('READ_REGS')['cycle']
        stop('main');emu.command('SD_RESET');stop('spy_live_resume')
        for i in range(3):
            emu.command('PROFILE CLEAR');emu.command('PROFILE ON');before=emu.command('READ_REGS')['cycle'];work=stop('spy_live_present')
            emu.command('PROFILE OFF');totals=Counter();hits=Counter()
            for start in range(0,32768,32):
                r=emu.command(f'READ_PROFILE {start} 32')
                for v in r['samples']:
                    if v['hits']:
                        index=bisect_right(starts,v['pc'])-1;name=code[index][1] if index>=0 else '<vectors>'
                        totals[name]+=v['cycles'];hits[name]+=v['hits']
            picture=stop('spy_live_published');resume=stop('spy_live_resume')
            report=dict(index=i,work_avr_cycles=work-before,composition_to_publication=picture-work,visible_and_restore=resume-picture,
                native_cycles_by_symbol=totals.most_common(20),native_instructions_by_symbol=hits.most_common(20))
            reports.append(report);print(json.dumps(report),flush=True)
    write_if_changed(directory/'report.json',json.dumps(dict(elf_sha256=sha256(elf.read_bytes()).hexdigest(),tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),reports=reports),indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--emulator',required=True);p.add_argument('--elf',default=str(ROOT/'default/SpyLiveWorld.elf'));main(p.parse_args())
