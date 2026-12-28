#!/usr/bin/env python3
"""Check native monster score pixels, retained coordinates and clearing in AVR."""
import argparse,hashlib,json,sys
from pathlib import Path
from cuzebox_session import launch
from native_scene_oracle import current_descriptors
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from validate_graphics_contract import array_values
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf');p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox');a=p.parse_args()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();path=ROOT/'arcade/generated/monster-popup-rom.json';oracle=json.loads(path.read_text());assert oracle['passed'] and len(oracle['rows'])==7
assert oracle['sprite_rom_sha256']==hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))).hexdigest()
palette=array_values(ROOT/'data/graphics/graphics.inc','game_palette');master=(ROOT/'assets/arcade/136007.113').read_bytes();clut=(ROOT/'assets/arcade/136007.111').read_bytes()
def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
def prom(v):return (33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
colours={pen:min(range(15),key=lambda n:sum((x-y)**2 for x,y in zip(rgb(palette[n]),prom(master[16+(clut[40+pen]&15)])))) for pen in (1,2,3)}
result=dict(elf_sha256=sha(a.elf),uze_sha256=sha(a.elf.with_suffix('.uze')),emulator_sha256=sha(a.emulator),native_oracle_sha256=sha(path));build=a.elf.resolve().parent
with launch(a.emulator,a.elf.with_suffix('.uze'),a.elf) as s:
 s.mark_stack();s.boot_to_title();s.command('SET_INPUT 0 0 1200');s.write('arcade_requested_round',[1]);s.frames(16);s.run_to('ArcadeFrame')
 s.write('arcade_intro',[0]);g=[0]*54;g[1]=128;g[2]=g[3]=2;g[5]=128;g[6]=0x32;g[7]=1;g[19]=1;s.write('arcade_game_state',g)
 s.write('arcade_life',[0,0,2,0]);s.write('arcade_progress',[128,0,104,16]);s.write('arcade_rocks',[96,255,0]*6)
 enemies=[0]*88
 for n in range(8):enemies[n*11+2]=128;enemies[n*11+8]=0x32
 s.write('arcade_enemies',enemies);s.write('arcade_fruit',[3,0,0,0,4]);captures=[];tiles={};cases=[]
 def draw(cache):
  if 'arcade_popup' in s.symbols:s.write('arcade_popup',cache)
  s.step_out();descriptors=current_descriptors(s);count=len(descriptors)//4;pixels={}
  for n in range(count):
   x,y,tile,flags=descriptors[n*4:n*4+4];y+=256 if flags&8 else 0;assert flags&192==64 and not flags&3
   if tile not in tiles:tiles[tile]=fast_to_standard(bytes(s.read('FLASH',s.symbols['bonus_sprite_tiles']+tile*32,32)),EXT_TO_STD)
   for py in range(8):
    for px in range(8):
     colour=(tiles[tile][py*4+px//2]>>(4*(px&1)))&15
     if colour!=15:pixels[x+px,y+py]=colour
  assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
  return pixels
 def expected(row,cache):
  result={}
  for x,y,pen in row['pixels']:
   part=0 if x<row['positions'][2]-17 else 2
   if cache[part+1]>1:result[x+cache[part]-row['positions'][part],y+cache[part+1]-row['positions'][part+1]]=colours[pen]
  return result
 def capture(label):
  s.run_to('ProcessSprites');s.step_out();assert s.memory('free_tile_index')[0]<=56
  dest=build/f'world-cuex-monster-popup-{label}.json';s.snapshot(dest);captures.append(dest.name)
 for i,row in enumerate(oracle['rows']):
  if i:s.run_to('ArcadeFrame')
  cache=row['positions']+[row['code']];s.write_sram(s.symbols['arcade_game_state']-0x800000+1,[min(224,max(8,cache[1]))])
  actual=draw(cache);assert actual==expected(row,cache),('native monster popup pixels differ',row['points'],len(actual),len(expected(row,cache)))
  cases.append(dict(points=row['points'],pixels=len(actual)));capture(row['points'])
  if not i:
   before=s.memory('arcade_popup',5);s.frames(30);assert s.memory('arcade_popup',5)==before,'Pause changed score-word state'
 row=oracle['rows'][0];s.run_to('ArcadeFrame');cache=[105,1,121,128,row['code']]
 assert draw(cache)==expected(row,cache),'shared trailing word must retain old fruit coordinates during delay';capture('shared-tail')
 s.run_to('ArcadeFrame');assert draw([0,0,0,0,row['code']])=={};capture('hidden')
 s.run_to('ArcadeFrame');s.write('arcade_popup',[49,71,65,71,row['code']]);s.write('arcade_life',[0,101,2,0]);g=s.memory('arcade_game_state',54);g[19]=0;g[13:17]=[0]*4;s.write('arcade_game_state',g);s.step_out()
 assert s.memory('arcade_popup',4)==[0]*4 and not s.memory('arcade_fruit',5)[4]&68;capture('death-clear')
 s.write('arcade_requested_round',[1]);s.frames(16);assert s.memory('arcade_popup',5)==[0]*5,'New game retained old score-word state'
 result.update(s.stack_usage(),pause_fields=30,restart_clears=True,passed=True,cases=cases,shared_tail_during_delay=True,hidden_and_death_clear=True,pixel_captures=captures,producer_overruns=0,sound_underruns=0)
(build/'cuex-monster-popup.json').write_text(json.dumps(result,indent=2)+'\n');print(f'AVR monster popup: PASS (7 native values, shared tail/delay, hidden/death clear, {len(captures)} captures)')
