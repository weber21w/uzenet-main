#!/usr/bin/env python3
"""Replace native busy waits with whole-frame yields; retain game operations.

F11D's fixed original delay is evaluated on the host once, then represented as
frames. Runtime has no original instruction clock or busy-loop reproduction.
Pause/ending input polls explicitly yield so latched inputs can change.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT,Rom,source_rom,write_if_changed


def generate(py65_path=None):
    if py65_path:sys.path.insert(0,str(Path(py65_path).resolve()))
    from time_expiry_oracle import delay_trace
    rom=Rom.read(source_rom());d=ROOT/'data/frame-game'
    cycles=5033815
    # This is build-time source verification, not an on-device timing engine.
    observed=delay_trace(rom.prg,(0,0,0))[0];assert observed==cycles
    frames=round(cycles/29780.5);assert frames==169
    path=ROOT/'src/time_expiry.S';text=path.read_text();a=text.index('.Ldelay:\n');text=text[:a]+f'''.Ldelay:
    ldi r17,{frames}
.Lframe_delay:
    call spy_frame_tick
    GUARD
    dec r17
    brne .Lframe_delay
    ZSET 0x8c,r1
    ZSET 0x8d,r1
    ZSET 0x8e,r1
    clr r24
    ret
'''
    write_if_changed(d/'time_expiry.S',text)
    control=(ROOT/'src/gameplay_control.S').read_text()
    for label in ('.Lpoll:', '.Lending_poll:'):
        assert control.count(label)==1
        control=control.replace(label,label+'\n    call spy_frame_tick\n    GUARD')
    write_if_changed(d/'gameplay_control.S',control)
    meta=dict(generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),rom_sha256=rom.digest,delay_source_pc=0xf11d,original_delay_clocks=cycles,delay_frames=frames,frame_alignment_tas_qualified=False,sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in ('src/time_expiry.S','src/gameplay_control.S','tools/time_expiry_oracle.py')},outputs={p.name:sha256(p.read_bytes()).hexdigest() for p in (d/'time_expiry.S',d/'gameplay_control.S')})
    write_if_changed(d/'manifest.json',json.dumps(meta,indent=2)+'\n')
    return {(ROOT/'src/time_expiry.S').resolve():d/'time_expiry.S',(ROOT/'src/gameplay_control.S').resolve():d/'gameplay_control.S'}

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args();generate(a.py65_path)
