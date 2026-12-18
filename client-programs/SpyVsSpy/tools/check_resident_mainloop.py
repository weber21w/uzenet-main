#!/usr/bin/env python3
"""Verify and measure complete translated work loops with 2 KiB resident RAM.

Original reference and callbacks match the existing banked-state oracle.
Only data access, explicit snapshot transfer and OAM publication are replaced.
This is not an integrated raster, production source-time scheduler or gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from check_mainloop import FUNCTIONS,SOURCES as BANKED_SOURCES
from mainloop_oracle import reference,run
from mainloop_vectors import cases
from resident_fixture import prepare
from rom import ROOT,Rom,source_rom,write_if_changed


def captures(MPU,rom):
    directory=ROOT/'data/reference-mainloop';report=json.loads((directory/'report.json').read_text())
    h=lambda p:sha256(p.read_bytes()).hexdigest()
    assert report['passed'] and report['rom_sha256']==rom.digest
    for name,key in (('mainloop.bin','capture_sha256'),('capture.lua','script_sha256')):assert h(directory/name)==report[key]
    assert h(ROOT/'tools/reference_mainloop.lua')==report['hook_sha256']
    assert h(ROOT/'tools/capture_mainloop.py')==report['generator_sha256']
    raw=(directory/'mainloop.bin').read_bytes();assert raw[:8]==b'SPYLOP01';start=8;rows=[]
    while start<len(raw):
        frame,cycles,a,x,y,continuation,count=struct.unpack_from('<IIBBBBH',raw,start)
        before=raw[start+14:start+2062];video=raw[start+2062:start+4142]
        after=raw[start+4142:start+6190];actual_video=raw[start+6190:start+8270]
        pads=raw[start+8270:start+8270+3*count];start+=8270+3*count
        assert count>0 and len(pads)==count*3 and before[12]==after[12]
        video+=bytes([before[1],0,0,0])
        expected=reference(MPU,rom,FUNCTIONS[1],0,0,before,video,pads,extra_waits=(0xdd7e,),apu_seed=0)
        assert expected[0][:0x160]+expected[0][0x200:]==after[:0x160]+after[0x200:]
        assert expected[1][:2080]==actual_video and expected[2]==0 and expected[3]==count and expected[4]==continuation
        assert expected[5]==(0,0,0) and not expected[6] and expected[7][1]==0
        rows.append((f'capture-{len(rows)}-frame-{frame}',1,0,0,before,video,pads,0))
    assert start==len(raw) and len(rows)==report['counts']['written']
    return rows


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/resident-mainloop';generated=prepare(directory)
    sources=('src/resident_ppu.S',*( 'src/resident_state.S' if s=='src/source_data.S' else 'src/resident_oam.S' if s=='src/oam_publish.S' else generated[2] if s=='tests/mainloop_fixture.S' else s for s in BANKED_SOURCES if s!='src/state_cache.S'))
    rom=Rom.read(source_rom());rows=cases(rom)
    if not args.generated_only:rows+=captures(MPU,rom)
    args.extra_waits=(0xdd7e,)
    extra=('tools/check_resident_mainloop.py','tools/resident_fixture.py','src/resident_state.h','src/resident_state_abi.h',*generated[:2],
           'tools/check_mainloop.py','tools/mainloop_vectors.py','tools/time_expiry_oracle.py',
           'tests/mainloop_fixture.S','tests/menu_call_fixture.S','tests/ending_io_fixture.S',
           'tools/reference_mainloop.lua','tools/capture_mainloop.py','data/reference-mainloop/report.json','data/reference-mainloop/mainloop.bin','data/reference-mainloop/capture.lua')
    run(args,'resident-mainloop',sources,FUNCTIONS,rows,extra,
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8','-include','../src/resident_state_abi.h'),
        state_layout=dict(source_base=0x100,source_bytes=2048,backend='Full internal source RAM; explicit external snapshots; native internal OAM publication'),measure_cycles=True)
    path=directory/('quick-report.json' if args.match or args.limit else 'report.json');report=json.loads(path.read_text())
    report.update(resident_state_scope=__doc__,generated_cases=sum(not r['name'].startswith('capture-') for r in report['results']),captured_iterations=sum(r['name'].startswith('capture-') for r in report['results']))
    write_if_changed(path,json.dumps(report,indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);p.add_argument('--match');p.add_argument('--generated-only',action='store_true');main(p.parse_args())
