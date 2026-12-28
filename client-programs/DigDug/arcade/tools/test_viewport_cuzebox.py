#!/usr/bin/env python3
"""Check the linked renderer's first/last world rows and scanline budget."""
import argparse, hashlib, json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=root/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--height',type=int,default=200)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
rows=[]
with launch(root/'../../../cuzebox-ex/cuzebox',a.elf.with_suffix('.uze'),a.elf) as s:
    s.boot_to_title()
    s.write('arcade_requested_round',[1]);s.frames(20)
    for camera in (0,1,7,8,73,79,80):
        s.run_to('ProcessSprites');s.write('arcade_render_scene',[0]);s.write('arcade_camera_y',[camera]);s.step_out()
        first=s.run_to('render_tile_line')
        vram=s.symbols['vram']&65535
        pointer=lambda r:r['regs'][28]+256*r['regs'][29]
        assert first['regs'][10]==a.height,(camera,first['regs'][10])
        assert first['regs'][22]==camera%8
        assert pointer(first)==vram+camera//8*28
        end=s.run_to('frame_end')
        last=camera+a.height-1
        assert end['regs'][10]==0
        assert end['regs'][22]==last%8
        assert pointer(end)==vram+last//8*28,(camera,pointer(end),last)
        assert last<288
        rows.append(dict(camera=camera,first_world_y=camera,last_world_y=last,
                         render_cycles=(end['cycle']-first['cycle'])&0xffffffff))
    assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
a.output.write_text(json.dumps(dict(elf_sha256=hashlib.sha256(a.elf.read_bytes()).hexdigest(),
    viewport_height=a.height,rows=rows,producer_overruns=0,sound_underruns=0),indent=2)+'\n')
print(f'Viewport: PASS ({a.height} scanlines, seven coarse/fine camera positions, exact first/last world rows, no overruns/underruns)')
