#!/usr/bin/env python3
"""Extract and check the original instruction timings used by timed OAM work."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import sys
from disassemble import decode
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());native=ROOT/'src/timed_oam.S'
    sites={}
    for pc,cycles in re.findall(r'\bWORK\s+(0x[0-9a-f]+),([0-9]+)',native.read_text()):
        sites.setdefault(int(pc,16),set()).add(int(cycles))
    pc=0x9085;records=[]
    while pc<0x90a8:
        name,mode,raw,operand,target=decode(rom.prg,pc);cycles={MPU.cycletime[raw[0]]}
        if mode=='r':cycles.add(min(cycles)+1+int(((pc+2)^target)&0xff00!=0))
        # The only indexed load has a page-aligned base; all X=0..255
        # addresses stay in the same page, so it never earns an extra cycle.
        if name=='LDA' and mode=='wx':assert operand==0x300 and MPU.cycletime[raw[0]]==4
        assert sites.pop(pc)==cycles,(hex(pc),cycles)
        records.append(dict(source_pc=pc,prg_offset=pc-0x8000,rom_file_offset=16+pc-0x8000,
            bytes=raw.hex(),mnemonic=name,address_mode=mode,source_cycle_choices=sorted(cycles)))
        pc+=len(raw)
    assert pc==0x90a8 and not sites
    raw=rom.prg[0x1085:0x10a8];d=ROOT/'data/source-timing'
    write_if_changed(d/'oam-code.bin',raw)
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,source_start=0x9085,source_end_exclusive=0x90a8,
        rom_file_offset=0x1095,bytes=len(raw),source_bytes_sha256=sha256(raw).hexdigest(),instructions=records,
        native_source_sha256=sha256(native.read_bytes()).hexdigest(),tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        decode_tool_sha256=sha256((ROOT/'tools/disassemble.py').read_bytes()).hexdigest(),
        timing_table_sha256=sha256(Path(sys.modules[MPU.__module__].__file__).read_bytes()).hexdigest(),
        payload_uses_existing_original_prg=True,extra_runtime_data_file_required=False,
        whole_game_source_clock_qualified=False)
    write_if_changed(d/'oam.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: ROM-derived OAM timing, {len(records)} instructions / {len(raw)} source bytes',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');main(p.parse_args())
