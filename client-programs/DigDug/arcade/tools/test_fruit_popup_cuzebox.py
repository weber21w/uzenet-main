#!/usr/bin/env python3
"""Compare every linked fruit popup's pixels/colour with executed native ROM."""
import argparse,hashlib,json,sys
from pathlib import Path
from cuzebox_session import launch
from native_scene_oracle import current_descriptors
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from validate_graphics_contract import array_values
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox')
a=p.parse_args();build=a.elf.resolve().parent;sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
path=ROOT/'arcade/generated/fruit-popup-rom.json';oracle=json.loads(path.read_text());assert oracle['passed'] and len(oracle['rounds'])==255
assert oracle['sprite_rom_sha256']==hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))).hexdigest()
assert oracle['cpu1_sha256']==hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in (5,6))).hexdigest()
palette=array_values(ROOT/'data/graphics/graphics.inc','game_palette');master=(ROOT/'assets/arcade/136007.113').read_bytes();clut=(ROOT/'assets/arcade/136007.111').read_bytes()
def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
def prom(v):return (33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
colours={pen:min(range(15),key=lambda n:sum((x-y)**2 for x,y in zip(rgb(palette[n]),prom(master[16+(clut[pen]&15)])))) for pen in (1,2,3)}
result=dict(elf_sha256=sha(a.elf),uze_sha256=sha(a.elf.with_suffix('.uze')),emulator_sha256=sha(a.emulator),native_oracle_sha256=sha(path))
with launch(a.emulator,a.elf.with_suffix('.uze'),a.elf) as s:
 s.mark_stack();s.boot_to_title();s.command('SET_INPUT 0 0 1200');s.write('arcade_requested_round',[1]);s.frames(16);s.run_to('ArcadeFrame')
 s.write('arcade_intro',[0]);g=[0]*54;g[1]=128;g[2]=g[3]=2;g[5]=128;g[6]=0x32;g[7]=1;g[19]=1;g[28]=50
 s.write('arcade_game_state',g);s.write('arcade_life',[0,0,2,0]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
 enemies=[0]*88
 for n in range(8):enemies[n*11+2]=128;enemies[n*11+8]=0x32
 s.write('arcade_enemies',enemies);s.write('arcade_fruit',[3,0,0,68,64])
 tiles={};captures=[];seen=set();pixel_count=0;max_sprites=0
 def pixels():
  descriptors=current_descriptors(s);count=len(descriptors)//4;out={}
  for n in range(count):
   x,y,index,flags=descriptors[n*4:n*4+4];y+=256 if flags&8 else 0
   assert not flags&3,'unexpected popup flip'
   bank='bonus_sprite_tiles' if flags&192==64 else 'sprite_tiles'
   key=(bank,index)
   if key not in tiles:tiles[key]=fast_to_standard(bytes(s.read('FLASH',s.symbols[bank]+index*32,32)),EXT_TO_STD)
   tile=tiles[key]
   for py in range(8):
    for px in range(8):
     colour=(tile[py*4+px//2]>>(4*(px&1)))&15
     if colour!=15:
      assert (x+px,y+py) not in out,'overlapping opaque popup pixels'
      out[x+px,y+py]=colour
  return count,out
 def capture(label):
  s.run_to('ProcessSprites');s.step_out();assert s.memory('free_tile_index')[0]<=56
  path=build/f'world-cuex-fruit-popup-{label}.json';s.snapshot(path);captures.append(path.name)
 for row in oracle['rounds']:
  if row['round']!=1:s.run_to('ArcadeFrame')
  s.write_sram(s.symbols['arcade_game_state']-0x800000+7,[row['round']]);s.step_out()
  count,actual=pixels();expected={(x,y):colours[pen] for x,y,pen in row['pixels']}
  assert actual==expected,('native fruit popup pixels differ',row['round'],row['points'],len(actual),len(expected),len(set(actual)^set(expected)))
  assert count<=4;max_sprites=max(max_sprites,count);pixel_count+=len(actual)
  if row['points'] not in seen:capture(row['points']);seen.add(row['points'])
  assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
 s.run_to('ArcadeFrame');s.write('arcade_fruit',[3,0,0,0,0]);s.step_out();assert pixels()==(0,{})
 capture('hidden');result.update(s.stack_usage(),passed=True,rounds_checked=255,unique_values=sorted(seen),compared_opaque_pixels=pixel_count,max_source_sprites=max_sprites,pixel_captures=captures,producer_overruns=0,sound_underruns=0)
(build/'cuex-fruit-popup.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'AVR native fruit popup: PASS (255 rounds, {len(seen)} values, {pixel_count} opaque pixels/colours, hidden state, {len(captures)} compositor captures)')
