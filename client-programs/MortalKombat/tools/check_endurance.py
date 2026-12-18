"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'endurance-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
reference=json.loads((O/'physics-reference.json').read_text());assets=json.loads((O/'assets.json').read_text())
for src,name in [(R/'default/cuzebox-sfa2.exe','cuzebox.exe'),(O/'MORTALK1.UZE','MORTALK1.UZE')]:copy_fixture(src,D/name)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest());api=proc=None
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 cache=None;command=api.command
 def cmd(c):
  global cache
  if not c.startswith(('READ_','GET_')):cache=None
  return command(c)
 api.command=cmd
 def read(n,size=1):
  global cache
  if cache is None:cache=api.memory('SRAM',0,4096)
  a=sym[n]&4095;return (cache+cache)[a:a+size]
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def step():
  arena=num('mk_stage')
  run('mk_simulated');assert num('mk_stage')==arena,'Endurance handoff must retain its arena';assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
 def clear():
  for i in range(2):api.command(f'CLEAR_INPUT {i}')
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[0]);run('mk_battle_presented');write('mk_ladder_match',[7]);write('mk_fighter',[1,0]);run('mk_presented');api.fight_ready(sym);api.fixture_roster();step()
 def reset(f=0,x=16):
  write('mk_throw_owner',[0]);write('mk_throw_tick',[0]);write('shot_fraction',[0,0])
  clear();api.frames(6);step()
  for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','mk_guard_stun','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction','sample','subframe','mk_skill_step','mk_skill_tick','mk_hit_latched']:write(n,[0,0])
  for n in ['mk_damage','mk_pending_damage','previous','motion_history']:write(n,[0]*4)
  write('mk_hits',[0]*4);write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_endurance_entering',[0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 reference=json.loads((O/'endurance-reference.json').read_text());pairs=reference['opponents']
 fatal=(O/'FATAL.DAT').read_bytes();pack=json.loads((O/'throw-victim-pack.json').read_text())
 # All four pair records must already be resident before the first KO.
 import re
 header=(O/'throw_victim_assets.h').read_text()
 base=2468678;disk=int(re.search(r'MK_THROW_VICTIM_DISK (\d+)',header)[1]);stride=pack['record_stride']
 for slot in range(4):
  foe=pairs[1][slot//2];pair=1*7+foe if slot&1 else foe*7+1
  assert api.memory('SPIRAM',base+slot*stride,stride)==fatal[disk+pair*stride:disk+(pair+1)*stride],('resident endurance cache',slot)
 cases=[]
 for player in range(7):
  for match in (7,8,9):
   reset(player);write('mk_game_mode',[0]);write('mk_ladder_match',[match]);write('mk_endurance_leg',[0])
   first,second=pairs[player][(match-7)*2:(match-7)*2+2]
   write('mk_fighter',[player,first]);write('mk_roster',[player,first]);write('mk_round_wins',[1,0]);write('mk_round_number',[2])
   write('mk_damage',[37,0,100,0]);write('damage_fraction',[17,60]);write('mk_timer',[42]);write('clock_fraction',[13]);write('mk_x',[16,96]);step()
   assert num('mk_round_state')==9 and num('mk_endurance_leg')==0 and list(read('mk_round_wins',2))==[1,0],('first KO score/finish',player,match)
   write('mk_ending_done',[1,1]);step()
   assert num('mk_round_state')==10 and num('mk_round_tick',2)==0
   write('mk_round_tick',[38,0]);step();assert num('mk_round_state')==10
   step()
   assert num('mk_round_state')==0 and num('mk_endurance_leg')==1
   assert num('mk_endurance_entering')==1 and read('mk_stance',2)[1]==4
   assert int.from_bytes(read('jump_dx',2)[1:],'little',signed=True)==-18
   assert list(read('mk_fighter',2))==[player,second] and list(read('mk_roster',2))==[player,second]
   assert list(read('mk_damage',4))==[37,0,0,0] and num('damage_fraction')==17
   assert num('mk_timer')==42 and num('mk_round_number')==2 and list(read('mk_round_wins',2))==[1,0]
   assert num('victim_art_loaded')==player*7+second
   if player==0 and match==7:
    origin=int.from_bytes(read('mk_entrance_x',2),'little',signed=True)+num('mk_camera')*16;peak=0
    assert int.from_bytes(read('mk_entrance_x',2),'little',signed=True)>112*16,'entry starts offscreen'
    for _ in range(70):
     peak=max(peak,read('mk_jump_height',2)[1])
     if read('mk_movement_done',2)[1]:break
     step()
    assert read('mk_movement_done',2)[1] and peak==45,('entry arc',peak)
    end=(read('mk_x',2)[1]+num('mk_camera'))*16+read('position_fraction',2)[1]
    assert origin-end==720,('entry travel',origin,end)
    write('mk_game_mode',[1]);step();assert num('mk_endurance_entering')==0
    write('mk_game_mode',[0])
   # The second KO is the one that earns the existing deciding-round FINISH.
   write('mk_damage',[37,0,100,0]);step();assert num('mk_round_state')==5,('second KO finish',player,match)
   # A non-deciding round restarts with the original opponent and full health.
   write('mk_round_state',[2]);write('mk_round_tick',[119,0]);write('mk_round_wins',[1,0]);write('mk_round_winner',[0]);write('mk_flawless',[0]);write('mk_ending_done',[1,1]);write('spiram_adpcm_sfx_active',[0,0]);write('queued_name',[255]);write('mk_sfx',[255]);step()
   assert num('mk_round_state')==3 and num('mk_endurance_leg')==0 and read('mk_fighter',2)[1]==first
   assert list(read('mk_damage',4))==[0,0,0,0]
   cases.append([player,match,first,second])
 # Exercise both native viewport edges, including negative actor coordinates.
 entrances=[]
 for left in (False,True):
  reset(0);write('mk_game_mode',[0]);write('mk_ladder_match',[7]);write('mk_endurance_leg',[0]);write('mk_x',[96 if left else 16,48]);write('mk_round_state',[10]);write('mk_round_tick',[39,0]);step()
  entry=int.from_bytes(read('mk_entrance_x',2),'little',signed=True)
  assert entry<0 if left else entry>112*16,('offscreen spawn',left,entry)
  write('mk_game_mode',[1]);origin=entry+num('mk_camera')*16
  for _ in range(72):
   if read('mk_movement_done',2)[1]:break
   step()
  end=(read('mk_x',2)[1]+num('mk_camera'))*16+read('position_fraction',2)[1]
  assert end-origin==(720 if left else -720),('offscreen travel',left,origin,end)
  step();assert not num('mk_endurance_entering')
  entrances.append([left,entry,end-origin])
 # Bonus roster matches keep boss graphics in the same SPI bank. Even a
 # morphed Shang must retain fallback throw artwork through handoffs/restarts.
 for boss in (7,8,9):
  reset(0);write('mk_game_mode',[0]);write('mk_ladder_match',[7]);write('mk_roster',[boss,1]);write('mk_morph',[1,0]);write('mk_fighter',[3,1]);write('victim_art_loaded',[255]);write('mk_endurance_leg',[0]);write('mk_damage',[37,0,100,0]);write('mk_round_state',[10]);write('mk_round_tick',[39,0]);write('mk_ending_done',[1,1]);step()
  assert num('victim_art_loaded')==255 and read('mk_fighter',2)[1]==pairs[boss%7][1]
  write('mk_round_state',[2]);write('mk_round_tick',[119,0]);write('mk_round_wins',[1,0]);write('mk_round_winner',[0]);write('mk_flawless',[0]);write('mk_ending_done',[1,1]);write('spiram_adpcm_sfx_active',[0,0]);write('queued_name',[255]);write('mk_sfx',[255]);step()
  assert num('victim_art_loaded')==255 and read('mk_fighter',2)[1]==pairs[boss%7][0]
 report.update(passed=True,cases=cases,offscreen_entrances=entrances,bonus_cache_isolation=True,resident_throw_records=4,first_ko_no_score=True,hidden_wait_ticks=40,inward_entry_q4=18,health_fraction_and_timer_carried=True,second_ko_finish=True,round_restarts_pair=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'endurance-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

