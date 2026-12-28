#!/usr/bin/env python3
"""Execute all 256 HUD pixels from the actual assembly, with mixed5/6-cycle timing."""
import random,re,tempfile
from pathlib import Path
from test_renderer_pixels import VideoCpu
from avr_cycle_sim import Program
from mode13_sprite_atlas import EXTENDED_TO_STANDARD
root=Path(__file__).resolve().parents[1];body='render_hud_line:\n    ldi XH'+(root/'kernel_local/hud_renderer.s').read_text().split('    ldi XH',1)[1]
for alias,n in (('XL',26),('XH',27),('YL',28),('YH',29),('ZL',30),('ZH',31)):body=re.sub(r'\b'+alias+r'\b','r'+str(n),body)
rng=random.Random(101)
with tempfile.TemporaryDirectory() as folder:
 for palette_address in (0x800,0x100):
  p=Path(folder)/'hud.s';p.write_text(body);program=Program(p,{'tile_table_hi':0x40,'palette':palette_address})
  for page in (0x13,0x25,0x55):
   for row in range(8):
    cpu=VideoCpu(program);cpu.output=[];cpu.sram[0x40]=page;cpu.r[22]=row;cpu.set_word(28,palette_address+248)
    palette=[EXTENDED_TO_STANDARD[i]&15 for i in range(225)]+[0];cpu.sram[palette_address:palette_address+226]=bytes(palette)
    expected=[]
    for tile in range(32):
     cpu.sram[palette_address+248+tile*2:palette_address+250+tile*2]=(page*256+tile*32).to_bytes(2,'little');at=page*256+tile*32+row*4;data=bytes(rng.randrange(225) for _ in range(4));cpu.flash[at:at+4]=data
     for v in data:pair=EXTENDED_TO_STANDARD[v];expected.extend((pair&15,pair>>4))
    cpu.pc=program.labels['render_hud_line']
    while len(cpu.output)<256:cpu.step()
    assert [v for _,v in cpu.output]==expected,(page,row)
    assert all(b[0]-a[0] in (5,6) for a,b in zip(cpu.output,cpu.output[1:])),(page,row)
    assert all(cpu.output[(tile+1)*8][0]-cpu.output[tile*8][0]==44 for tile in range(31))
print('HUD assembly: PASS (48 full 256-pixel rows, exact palette pixels, mixed5/6 cadence,44 cycles/tile)')
