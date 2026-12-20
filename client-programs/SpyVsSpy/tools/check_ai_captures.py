#!/usr/bin/env python3
"""Replay observed original ai calls without an intervening NMI in an independent 6502 and native AVR.

This generated script is reference evidence, not a supplied gameplay capture.
It tests pure routine effects without an intervening NMI or video service.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from check_ai import FUNCTIONS,SOURCES
from ai_oracle import reference, run
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=Path(args.captures).resolve()
    report=json.loads((directory/'report.json').read_text())
    binary=(directory/'ai.bin').read_bytes()
    rom=Rom.read(source_rom())
    assert report['rom_sha256']==rom.digest
    assert sha256(binary).hexdigest()==report['ai_capture_sha256']
    assert sha256((directory/'capture.lua').read_bytes()).hexdigest()==report['capture_script_sha256']
    assert sha256((ROOT/'tools/reference_ai.lua').read_bytes()).hexdigest()==report['ai_hook_sha256']
    assert binary[:8]==b'SPYAIC01' and (len(binary)-8)%4113==0
    coverage=json.loads((ROOT/'data/analysis/coverage.json').read_text())
    assert coverage['rom_sha256']==rom.digest
    returns={(row['to'],row['from']+3) for row in coverage['edges'] if row['kind']=='jsr'}
    kinds={row[0]:i for i,row in enumerate(FUNCTIONS)}
    counts=Counter()
    inputs=[]
    video=bytes(2084)
    for index,start in enumerate(range(8,len(binary),4113)):
        pc,actor,argument,y,frame,cycles,target,actual_a,actual_y=struct.unpack_from('<HBBBIIHBB',binary,start)
        assert (pc,target) in returns,(hex(pc),hex(target))
        kind=kinds[pc]
        assert kind<len(FUNCTIONS)
        before=binary[start+17:start+2065]
        actual_after=binary[start+2065:start+4113]
        assert before[12]==actual_after[12], 'NMI-interleaved capture'
        cpus=[]
        def measured_mpu(**kwargs):
            cpu=MPU(**kwargs)
            cpus.append(cpu)
            return cpu
        pads=bytes(actual_after[9:12])
        # F86C has no actor state; its public r22 carries raw Y.
        native_actor=y if pc==0xf86c else actor
        source_arg=argument if pc==0xf86c else y
        after,after_video,waits,samples,value,delays=reference(measured_mpu,rom,FUNCTIONS[kind],native_actor,source_arg,before,video,pads,extra_waits=(0xdd7e,),initial_a=argument)
        assert after[:0x160]+after[0x200:]==actual_after[:0x160]+actual_after[0x200:],(
            index,hex(pc),'Captured source effects',[(hex(a),after[a],actual_after[a]) for a in range(2048)
                if not 0x160<=a<0x200 and after[a]!=actual_after[a]][:12])
        assert len(cpus)==1 and waits==0 and delays==(0,0,0) and after_video==video
        assert cpus[0].a==actual_a,(index,hex(pc),'Captured A return',cpus[0].a,actual_a)
        assert cpus[0].y==actual_y,(index,hex(pc),'Captured Y return')
        canonical=reference(MPU,rom,FUNCTIONS[kind],native_actor,source_arg,before,video,pads,extra_waits=(0xdd7e,))
        assert canonical[0][:0x160]+canonical[0][0x200:]==actual_after[:0x160]+actual_after[0x200:],(index,hex(pc),'Native input ABI state effects')
        if FUNCTIONS[kind][2]=='a':assert canonical[4]==actual_a
        if FUNCTIONS[kind][2]=='y':assert canonical[4]==actual_y
        inputs.append((f'capture-{index}-{pc:04x}-frame-{frame}',kind,native_actor,source_arg,before,video,pads))
        counts[f'{pc:04X}']+=1
    assert len(inputs)==report['ai_captures'] and inputs
    print(f'PASS: {len(inputs)} observed original ai calls without an intervening NMI match independent 6502 execution',flush=True)
    args.extra_waits=(0xdd7e,)
    run(args,'ai-captures',SOURCES,FUNCTIONS,inputs,
        ('tools/check_ai.py','tools/check_ai_captures.py','tools/ai_vectors.py','tools/ai_assets.py',
         'tools/reference_ai.lua',),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))
    path=ROOT/'data/tests/ai-captures'/('quick-report.json' if args.limit or args.match else 'report.json')
    native=json.loads(path.read_text())
    native.update(original_captured_calls_checked=len(inputs),captured_call_counts=dict(sorted(counts.items())),
                  capture_sha256=sha256(binary).hexdigest(),capture_report_sha256=sha256((directory/'report.json').read_bytes()).hexdigest(),
                  source_scope=__doc__)
    write_if_changed(path,json.dumps(native,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--packrom',required=True)
    p.add_argument('--kernel',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--captures',default=str(ROOT/'data/reference-ai'))
    p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
