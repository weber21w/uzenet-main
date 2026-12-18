#!/usr/bin/env python3
"""Replay captured original CD06 state and actual ordered APU requests.

Each actual APUSTATUS value is supplied to the AVR/6502 routine comparison.
This verifies sequencing under observed device samples, not APU synthesis,
frame/length counters, full source-work timing or user-provided movies.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from check_audio import FUNCTIONS,SOURCES
from audio_oracle import reference,run
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/reference-audio';report=json.loads((directory/'report.json').read_text())
    digest=lambda p:sha256(p.read_bytes()).hexdigest()
    rom=Rom.read(source_rom());assert report['passed'] and report['rom_sha256']==rom.digest
    for p,k in (('audio.bin','capture_sha256'),('capture.lua','script_sha256')):assert digest(directory/p)==report[k]
    assert digest(ROOT/'tools/reference_audio.lua')==report['hook_sha256']
    assert digest(ROOT/'tools/capture_audio.py')==report['generator_sha256']
    raw=(directory/'audio.bin').read_bytes();assert raw[:8]==b'SPYAUD01'
    start=8;inputs=[];status=Counter();events=0
    while start<len(raw):
        frame,cycles,a,x,y,seed,count=struct.unpack_from('<IIBBBBH',raw,start)
        before=raw[start+14:start+2062];actual=raw[start+2062:start+4110]
        trace=raw[start+4110:start+4110+4*count];start+=4110+4*count
        assert len(trace)==count*4 and before[12]==actual[12]
        expected=reference(MPU,rom,FUNCTIONS[0],0,0,before,bytes(2084),bytes(3),apu_seed=seed)
        assert expected[0][:0x160]+expected[0][0x200:]==actual[:0x160]+actual[0x200:],(
            len(inputs),'Captured audio CPU effects',[(hex(i),v,actual[i]) for i,v in enumerate(expected[0]) if not 0x160<=i<0x200 and v!=actual[i]][:16])
        assert expected[1]==bytes(2084) and expected[2:4]==(0,0)
        assert expected[5]==(0,0,0) and expected[7][1]==0
        assert bytes(v for event in expected[6] for v in event)==trace,(len(inputs),'Captured ordered I/O')
        inputs.append((f'capture-{len(inputs)}-frame-{frame}',0,0,0,before,bytes(2084),bytes(3),seed))
        status[seed]+=1;events+=count
    assert start==len(raw) and len(inputs)==report['counts']['written'] and events==report['counts']['requests']
    print('PASS: independent original audio ticks',len(inputs),'ordered requests',events,'status samples',dict(status),flush=True)
    run(args,'audio-captures',SOURCES,FUNCTIONS,inputs,
        ('tools/check_audio.py','tools/check_audio_captures.py','tools/audio_vectors.py','tools/audio_assets.py',
         'tools/reference_audio.lua','tools/capture_audio.py','tests/ending_fixture.S',
         'tests/menu_call_fixture.S','tests/ending_io_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))
    p=ROOT/'data/tests/audio-captures'/('quick-report.json' if args.match or args.limit else 'report.json')
    r=json.loads(p.read_text());r.update(captured_audio_ticks=len(inputs),captured_source_requests=events,
        captured_status_values=dict(status),capture_report_sha256=digest(directory/'report.json'),source_scope=__doc__)
    write_if_changed(p,json.dumps(r,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    main(p.parse_args())
