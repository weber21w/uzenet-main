#!/usr/bin/env python3
"""Admit independently translated native game routines into the exact source core.

Fallback sites stay resident and retain every source address. A native routine
may run only under its explicit source-clock and data-domain guards.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT,Rom,source_rom,write_if_changed
from generate_timed_mode13 import generate as base_generate,ENTRIES as BASE_ENTRIES,TABLES,graph,targets
ENTRIES={**BASE_ENTRIES,0x917a:"native_oam_loop",0x9425:"native_attribute_loop"}


def generate(MPU):
    base=base_generate(MPU);text=base.read_text();rom=Rom.read(source_rom());nodes=graph(rom)
    start=0x917a;end=0x91b8;pc=start;rows=[];cycles=0
    while pc<=end:
        row=nodes[pc];rows.append(dict(pc=pc,bytes=row[2].hex(),cycles=MPU.cycletime[row[2][0]]));cycles+=MPU.cycletime[row[2][0]];pc+=len(row[2])
    assert cycles==105 and pc==0x91bb and len(rows)==35
    marker=next(line for line in text.splitlines() if line.startswith('.Lcw_917a:'))
    hook='''
    call spy_native_oam_917a
    tst r24
    breq .Lnative_oam_scalar
    rjmp .Lcw_917a
.Lnative_oam_scalar:'''
    assert text.count(marker)==1;text=text.replace(marker,marker+hook)
    marker=next(line for line in text.splitlines() if line.startswith('.Lcw_9425:'))
    text=text.replace(marker,marker+'''
    call spy_native_ppu_9425
    tst r24
    breq .Lnative_ppu_scalar
    rjmp .Lcw_9425
.Lnative_ppu_scalar:''')
    text+='\nWORLD_PUBLIC spy_timed_native_oam_loop_917a,.Lcw_917a\nWORLD_PUBLIC spy_timed_native_attribute_loop_9425,.Lcw_9425\n'
    d=ROOT/'data/native/timed-native';write_if_changed(d/'world.S',text)
    meta=dict(passed_static_checks=True,rom_sha256=rom.digest,generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),base_assembly_sha256=sha256(base.read_bytes()).hexdigest(),base_manifest_sha256=sha256(base.with_name('manifest.json').read_bytes()).hexdigest(),native_assembly_sha256=sha256((ROOT/'src/native_oam_routine.S').read_bytes()).hexdigest(),native_ppu_sha256=sha256((ROOT/'src/native_ppu_routine.S').read_bytes()).hexdigest(),output_sha256=sha256((d/'world.S').read_bytes()).hexdigest(),routine=dict(start=start,end=end,source_instructions=rows,base_cycles=105,maximum_cycles=108,conditional_fallback=True),execution_verified=False)
    write_if_changed(d/'manifest.json',json.dumps(meta,indent=2)+'\n');return d/'world.S'

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generate(MPU)
