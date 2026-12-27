#!/usr/bin/env python3
"""Pixel-check every native flame stage/direction in the real linked compositor."""
import hashlib,json,sys
from pathlib import Path
from cuzebox_session import launch
from native_flame_reference import pixels
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_mode13_blitter import EXT_TO_STD
elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf';rows=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
 for left in (False,True):
  for length,timer in ((1,4),(2,3),(3,2)):
   for dx,dy in ((0,0),(2,0),(0,2),(2,2)):
    s.run_to('ProcessSprites');g=[0]*54;g[0]=113;g[1]=128;g[5]=128;g[6]=0x32;g[7]=1;g[19]=1
    enemies=([0,0,128,0,0,0,0,0,0x32,0,0])*8;enemies[44:55]=[1,64,4 if left else 0,113+dx,128+dy,0,0,timer,0x24,6 if left else 2,0]
    for name,data in [('arcade_game_state',g),('arcade_enemies',enemies),('arcade_intro',[0]),('arcade_life',[0,0,2,128]),('arcade_fruit',[0]*5),('arcade_popup',[0]*5),('arcade_rock_popup',[0]*3),('arcade_rocks',[96,255,0]*6),('arcade_render_scene',[1]),('arcade_camera_y',[48]),('arcade_next_camera_y',[48])]:s.write(name,data)
    terrain=s.memory('vram',1008);terrain[56:]=[140]*952;s.write('vram',terrain);s.step_out()
    used=s.memory('free_tile_index')[0];restore=s.memory('ram_tiles_restore',used*3);ram=s.memory('ram_tiles',used*32);cells={}
    for n in range(used):
     at=restore[n*3]+256*restore[n*3+1]-(s.symbols['vram']&65535);cells[at]=ram[n*32:(n+1)*32]
    def actual(x,y):
     data=cells.get(y//8*28+x//8)
     return 0 if data is None else (EXT_TO_STD[data[(y&7)*4+(x&7)//2]]>>(4*(x&1)))&15
    for part in range(length):
     code=(44 if length==1 else 45 if length==2 else 47)+part;expected=pixels(root,code,left)
     x0=96+dx+(-1 if left else 1)*(part+1)*16;y0=144+dy
     for y in range(16):
      for x in range(16):assert actual(x0+x,y0+y)==(0 if expected[y][x]==15 else expected[y][x]),(left,length,dx,dy,part,x,y)
    path=elf.parent/f'world-cuex-flame-{int(left)}-{length}-{dx}-{dy}.json';s.snapshot(path)
    # Complete real scanout with the frozen fixture; no IRQ/timing bypass.
    s.frames(2)
    if dx==dy==0:
     s.command('SCREENSHOT_SETTINGS PRESET WIDTH256');s.command('SCREENSHOT_CAPTURE');s.command(f'SCREENSHOT /tmp/dd110-flame-{int(left)}-{length}.png')
    assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
    rows.append(dict(left=left,length=length,dx=dx,dy=dy,ram_tiles=used,matched_native_pixels=length*256,capture=path.name))
 result=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),uze_sha256=hashlib.sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),cases=len(rows),rows=rows,matched_native_pixels=sum(r['matched_native_pixels'] for r in rows),producer_overruns=0,sound_underruns=0,scope='Native ROM/PROM pixel oracle; normal IRQs and admission guards remain enabled. All1/2/3-piece stages, both directions and aligned/fractional offsets.',**s.stack_usage())
 (elf.parent/'cuex-flames.json').write_text(json.dumps(result,indent=2)+'\n')
print('Linked flames: PASS (24 stage/direction/offset scenes,12288 exact ROM/PROM pixels, normal scanout/deadline/audio guards)')
