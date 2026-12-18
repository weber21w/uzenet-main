#!/usr/bin/env python3
"""Replay independently captured complete original 9A52 work iterations.

Captures exclude NMI/video-tick and direct device spans. Canonical CPU and
physical NT/palette effects are independently captured; four video-register
metadata bytes are compared only between the host oracle and AVR fixture.
This is not full scheduling, production gameplay, or a user gameplay movie.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from check_mainloop import FUNCTIONS,SOURCES
from mainloop_oracle import reference,run
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/reference-mainloop';report=json.loads((directory/'report.json').read_text())
    digest=lambda p:sha256(p.read_bytes()).hexdigest()
    assert report['passed'] and report['rom_sha256']==Rom.read(source_rom()).digest
    for name,key in (('mainloop.bin','capture_sha256'),('capture.lua','script_sha256')):
        assert digest(directory/name)==report[key]
    assert digest(ROOT/'tools/reference_mainloop.lua')==report['hook_sha256']
    assert digest(ROOT/'tools/capture_mainloop.py')==report['generator_sha256']
    rom=Rom.read(source_rom());raw=(directory/'mainloop.bin').read_bytes();assert raw[:8]==b'SPYLOP01'
    inputs=[];frames=Counter();start=8
    while start<len(raw):
        frame,cycles,a,x,y,continuation,count=struct.unpack_from('<IIBBBBH',raw,start)
        before=raw[start+14:start+2062];video=raw[start+2062:start+4142]
        after=raw[start+4142:start+6190];actual_video=raw[start+6190:start+8270]
        pads=raw[start+8270:start+8270+3*count];start+=8270+3*count
        assert count>0 and len(pads)==count*3
        assert before[12]==after[12] and continuation in (0,1)
        video+=bytes([before[1],0,0,0])
        expected=reference(MPU,rom,FUNCTIONS[1],0,0,before,video,pads,extra_waits=(0xdd7e,),apu_seed=0)
        assert expected[0][:0x160]+expected[0][0x200:]==after[:0x160]+after[0x200:],(
            len(inputs),'Captured source CPU effects',[(hex(i),v,after[i]) for i,v in enumerate(expected[0]) if not 0x160<=i<0x200 and v!=after[i]][:16])
        assert expected[1][:2080]==actual_video,(len(inputs),'Captured NT/palette effects')
        assert expected[2]==0 and expected[3]==count and expected[4]==continuation
        assert expected[5]==(0,0,0) and not expected[6] and expected[7][1]==0
        inputs.append((f'capture-{len(inputs)}-frame-{frame}',1,0,0,before,video,pads,0));frames[frame]+=1
    assert start==len(raw) and len(inputs)==report['counts']['written']
    print('PASS: independent original complete iterations',len(inputs),'frames',dict(frames),flush=True)
    args.extra_waits=(0xdd7e,)
    run(args,'mainloop-captures',SOURCES,FUNCTIONS,inputs,
        ('tools/check_mainloop.py','tools/check_mainloop_captures.py','tools/mainloop_vectors.py',
         'tools/time_expiry_oracle.py','tools/reference_mainloop.lua','tools/capture_mainloop.py',
         'tests/menu_call_fixture.S','tests/ending_io_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))
    p=ROOT/'data/tests/mainloop-captures'/('quick-report.json' if args.match or args.limit else 'report.json')
    r=json.loads(p.read_text());r.update(captured_iterations=len(inputs),captured_frames=dict(frames),
        capture_report_sha256=digest(directory/'report.json'),source_scope=__doc__)
    write_if_changed(p,json.dumps(r,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
