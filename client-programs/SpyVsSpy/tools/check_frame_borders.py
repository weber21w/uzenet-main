#!/usr/bin/env python3
"""Check removed192-line border bands against every original room draw.

All197 active rooms across8 levels are drawn for both viewports by the original
ROM. Removed nametable rows must retain the setup's fixed border patterns.
This checks room art boundaries, not all overlays/ending screens or TAS pacing.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT,Rom,source_rom,write_if_changed
from room_assets import extract_room_data
from runtime_reference import call


def main(a):
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());rooms=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])
    removed=(1,14,27,28);results=[];failures=[]
    sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in ('tools/check_frame_borders.py','tools/rom.py','tools/room_assets.py','tools/runtime_reference.py','tools/check_graphics.py','tools/check_ppu.py')}
    for level in range(8):
        initial=bytearray(2048);initial[0]=0x90;initial[1]=0x1e;initial[0x7af]=2;initial[0x7b0]=level;initial[0xe2]=1
        cpu,video,*_=call(MPU,rom,0x9a00,0x9a13,initial,bytes(2084),bytes(3))
        for room in rooms['levels'][level]['active_cells']:
            for actor in (0,32):
                state=bytearray(cpu);state[0xbb]=actor;state[0x22+actor:0x25+actor]=bytes((room['x'],room['y'],room['floor']))
                after,view,*_=call(MPU,rom,0xca89,0x7000,state,video,bytes(3))
                changed=[(row,x,video[row*32+x],view[row*32+x]) for row in removed for x in range(32) if video[row*32+x]!=view[row*32+x]]
                if changed:failures.append(dict(level=level,cell=room['index'],actor=actor,changes=changed))
                results.append(dict(level=level,cell=room['index'],actor=actor,border_sha256=sha256(b''.join(view[row*32:row*32+32] for row in removed)).hexdigest()))
        print('Original border rows checked, level',level,'views',len(results),flush=True)
    report=dict(passed=not failures,scope=__doc__,sources=sources,rom_sha256=rom.digest,removed_source_tile_rows=list(removed),room_views=len(results),results=results,failures=failures)
    write_if_changed(ROOT/'data/tests/frame192-borders/report.json',json.dumps(report,indent=2)+'\n')
    assert not failures,failures[:2]


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');main(p.parse_args())
