#!/usr/bin/env python3
"""Check the native round-clear coordinate gates in the linked AVR game."""
import argparse,hashlib,json
from pathlib import Path
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf');p.add_argument('--emulator',type=Path,default=ROOT/'../../../cuzebox-ex/cuzebox');a=p.parse_args()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();path=ROOT/'arcade/generated/round-clear-rom.json';oracle=json.loads(path.read_text());assert oracle['passed'] and len(oracle['rows'])==8
assert oracle['cpu0_sha256']==hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest()
result=dict(elf_sha256=sha(a.elf),uze_sha256=sha(a.elf.with_suffix('.uze')),emulator_sha256=sha(a.emulator),native_oracle_sha256=sha(path))
with launch(a.emulator,a.elf.with_suffix('.uze'),a.elf) as s:
 s.mark_stack();s.boot_to_title();s.command('SET_INPUT 0 0 1200');s.write('arcade_requested_round',[1]);s.frames(16)
 def setup(row):
  s.run_to('ArcadeFrame');s.write('arcade_intro',[0]);g=[0]*54;g[1]=128;g[2]=g[3]=8;g[7]=1;s.write('arcade_game_state',g)
  s.write('arcade_life',[0,0,2,0]);s.write('arcade_progress',[0,0,104,16]);s.write('arcade_sound_ram',[0]*155);s.write('arcade_inflate',[0]*8)
  s.write('arcade_rocks',([4,0x88,0] if row['decoy'] else [96,255,0])+[96,255,0]*5)
  enemies=[0]*88
  for n in range(8):enemies[n*11+2]=192;enemies[n*11+8]=0x32
  s.write('arcade_enemies',enemies);s.write('arcade_fruit',[0,0,0,0,68 if row['decoy'] else 0]);s.write('arcade_rock_popup',[73,row['rock_y'],63]);s.write('arcade_popup',[105,row['shared_y'],121,128 if row['decoy'] else 0,57])
 cases=[]
 for row in oracle['rows']:
  setup(row)
  if row==oracle['rows'][0]:
   g=s.memory('arcade_game_state',54);g[19]=1;s.write('arcade_game_state',g);before=s.memory('arcade_popup',5)+s.memory('arcade_rock_popup',3);s.frames(30)
   assert s.memory('arcade_popup',5)+s.memory('arcade_rock_popup',3)==before and not s.memory('arcade_progress',4)[0]&32
   s.run_to('ArcadeFrame');g[19]=0;s.write('arcade_game_state',g)
  s.run_to('ArcadeRoundClear');assert s.memory('arcade_rock_popup',3)[1]==row['rock_y'] and s.memory('arcade_popup',5)[1]==row['shared_y'];s.step_out()
  clear=bool(s.memory('arcade_progress',4)[0]&32)
  if clear!=row['clear']:raise RuntimeError(('native round-clear gate differs',row,clear))
  assert s.memory('arcade_life',4)[2]==2+clear
  enemies=s.memory('arcade_enemies',88);assert all(enemies[n*11+2]==(128 if clear else 192) for n in range(8))
  cases.append(dict(row,passed=True))
 # Two rocks can finish shattering out of order. The second clears the shared
 # rock words while the first is still hidden with timer3.
 setup(dict(rock_y=0,shared_y=0,decoy=0));s.write('arcade_rocks',[164,0x88,4,148,0x88,0]+[96,255,0]*4);s.write('arcade_rock_popup',[0]*3);s.write('arcade_popup',[0]*5)
 enemies=s.memory('arcade_enemies',88)
 for n in range(8):enemies[n*11+2]=128
 enemies[0]=128;enemies[2]=0;enemies[3]=49;enemies[4]=160;s.write('arcade_enemies',enemies);gates=[]
 for _ in range(12):
  s.run_to('ArcadeRoundClear');cache=s.memory('arcade_rock_popup',3);rocks=s.memory('arcade_rocks',18);s.step_out();clear=bool(s.memory('arcade_progress',4)[0]&32);gates.append(dict(y=cache[1],timer=rocks[2],clear=clear))
  if clear:break
 assert [v['y'] for v in gates]==[0,160,160,160,0] and [v['timer'] for v in gates]==[4,3,3,3,3] and [v['clear'] for v in gates]==[False]*4+[True],gates
 assert s.memory('arcade_overruns')==[0] and s.memory('namco_underruns')==[0]
 result.update(s.stack_usage(),passed=True,cases=cases,pause_fields=30,overlapping_rock_gates=gates,producer_overruns=0,sound_underruns=0)
(a.elf.resolve().parent/'cuex-round-clear.json').write_text(json.dumps(result,indent=2)+'\n');print('AVR round-clear gates: PASS (8 native coordinate/decoy cases; 30 pause fields; two-rock expiry and actor/reserve effects)')
