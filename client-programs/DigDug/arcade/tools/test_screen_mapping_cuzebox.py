#!/usr/bin/env python3
"""Check and time linked AVR tile mapping against the independent TILEADDR table."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from cuzebox_session import launch

root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
parser.add_argument('--baseline',type=Path)
parser.add_argument('--emulator',type=Path,default=root/'../../../cuzebox-ex/cuzebox')
args=parser.parse_args()
source=(root/'arcade/reference/digdug-decomp/src/video.rs').read_text()
table=source.split('pub const TILEADDR',1)[1].split('= [',1)[1].split('];',1)[0]
addresses=[0x8000+int(v) for v in re.findall(r'\d+',table)]
assert len(addresses)==1008 and len(set(addresses))==1008
expected={address:cell for cell,address in enumerate(addresses)}
# Six row boundaries for every native column, plus out-of-range addresses.
probes=[0x8000+block*32+row for block in range(32) for row in (0,1,2,29,30,31)]
probes += [0,0x7fff,0x8400,0xffff]

def check(elf):
    rows=[]
    with launch(args.emulator,elf.with_suffix('.uze'),elf) as s:
        for address in probes:
            before=s.run_to('ArcadeScreenCell')
            native=before['regs'][24]|before['regs'][25]<<8
            # Invoke the real function with a probe argument, then restore its
            # natural return value so the intercepted caller continues normally.
            s.command(f'WRITE_REG R24 {address&255}')
            s.command(f'WRITE_REG R25 {address>>8}')
            after=s.step_out()
            actual=after['regs'][24]|after['regs'][25]<<8
            assert actual==expected.get(address,65535),(str(elf),hex(address),actual)
            restore=expected.get(native,65535)
            s.command(f'WRITE_REG R24 {restore&255}')
            s.command(f'WRITE_REG R25 {restore>>8}')
            rows.append(dict(address=address,cell=actual,cycles=(after['cycle']-before['cycle'])&0xffffffff))
    return dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),checks=rows)

result=check(args.elf)
result['emulator_sha256']=hashlib.sha256(args.emulator.read_bytes()).hexdigest()
result['reference_table_sha256']=hashlib.sha256(table.encode()).hexdigest()
if args.baseline:
    result['baseline']=check(args.baseline)
    interior=[n for n,address in enumerate(probes) if 0x8040<=address<0x83c0]
    # Video interrupts may inflate an individual measurement. Minimum is the
    # uninterrupted function cost, with entry breakpoint through RET included.
    old=min(result['baseline']['checks'][n]['cycles'] for n in interior)
    new=min(result['checks'][n]['cycles'] for n in interior)
    result['interior_min_cycles']=new
    result['baseline_interior_min_cycles']=old
    result['interior_cycles_saved']=old-new
    assert new<old,(old,new)
result['passed']=True
(args.elf.parent/'cuex-screen-mapping.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'AVR screen mapping: PASS ({len(probes)} boundary/invalid addresses)')
if args.baseline:print(f'Interior mapping: {old} -> {new} cycles ({old-new} saved)')
