"""Verify diagonal hit/block pause, chip, and camera-independent travel stop."""
import hashlib,json,re,socket,struct,subprocess,time,zlib,statistics
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from avr_call_fixture import AvrCalls
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'air-kick-hold-test';D.mkdir(exist_ok=True)
reference=json.loads((O/'air-kick-window-reference.json').read_text())
for case in reference['cases']:
 if case['direction']:
  holds=case['entries'][0]['contact_holds'];assert max(h['wait'] for h in holds)==7 and len({h['y'] for h in holds})==1
motion=json.loads((O/'air-kick-motion-reference.json').read_text())
contacts=json.loads((O/'air-kick-contact-reference.json').read_text())
windows=[]
for name in ['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion']:
 cases=[c for c in contacts['cases'] if c['fighter']==name];assert len(cases)==12
 first=int(statistics.median(c['first_contact'] for c in cases));last=int(statistics.median(c['last_entry'] for c in cases))
 assert all(abs(c['first_contact']-first)<=1 and abs(c['last_entry']-last)<=1 for c in cases)
 for c in cases:
  trace=c['entries'][-1]['miss_check_trace'];assert {x['remaining'] for x in trace}==set(range(17))
 windows.append((first,last))
assert len(motion['cases'])==42 and motion['source_sha256']==reference['source_sha256']
for case in motion['cases']:
 holds=[r for r in case['trace'] if r['return_pc']==0xbdda]
 if case['mode']=='miss':assert not holds and case['damage']==0
 else:
  assert holds and max(r['wait'] for r in holds)==7
  assert case['damage']==(6 if case['mode']=='block' else 23)
  assert all(r['vx']==r['vy']==0 for r in holds)
  assert all(r['vx']==0 for r in case['trace'][holds[0]['field']:])
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes();fixture=bytearray(rom)
assert rom[512+sym['mk_air_kick_windows']:512+sym['mk_air_kick_windows']+14]==bytes(v for pair in windows for v in pair)
fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture)
copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=0\n')
header=(O/'movement_assets.h').read_text();base=int(re.search(r'MK_MOVEMENT_TABLE (\d+)',header)[1]);offsets=json.loads(re.search(r'mk_movement_offsets[^=]*=(.*);',header)[1].replace('{','[').replace('}',']'));pack=(O/'MK.DAT').read_bytes()
startup=startup_info()
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,count=2):return api.memory('SRAM',sym[n]&4095,count)
 def world_x():return (read('mk_x')[0]+read('mk_camera',1)[0])*16+read('position_fraction')[0]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster()
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 assets=json.loads((O/'assets.json').read_text());lookups=[];hit_lookups=0
 for f in range(7):
  for tick,pid in enumerate(assets['combat_sequences'][f][2]):
   result=calls.call('HitPose',{24:f,22:tick});assert int.from_bytes(bytes(result['regs'][24:26]),'little')==pid,(f,tick,'reaction cache')
   hit_lookups+=1
  for player in (0,1):
   write('mk_fighter',[f,f]);write('mk_action',[9,9]);write('jump_dx',[24,232]);write('movement_current',list(struct.pack('<HBB',0x4321,1,20))*2)
   for tick in (*range(20),63,255):
    write('mk_action_tick',[tick,tick]);pid=assets['directional_kick_startup_sequences'][f][min(tick,15)] or 0x4321
    result=calls.call('SkillPose',{24:player});assert int.from_bytes(bytes(result['regs'][24:26]),'little')==pid,(f,player,tick,'startup lookup')
    assert read('mk_action_tick')[player]==(tick+1)&255
    lookups.append([f,player,tick])
 for f in range(7):
  for action in (4,5):
   at=base+offsets[f][action]*4
   index=next(i for i in range(1,20) if 0<(pack[at+i*4+3]&127)<30 and (pack[at+i*4+3]&127)!=(pack[at+(i+1)*4+3]&127))
   duration=pack[at+index*4+2]
   for facing,blocked in ((0,False),(1,False),(0,True),(1,True)):
    calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
    write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[64,40] if facing else [40,64]);write('attack_facing',[facing,1-facing])
    write('damage_fraction',[60,60])
    write('mk_stance',[4,2 if blocked else 0]);write('mk_guard_stun',[0,100 if blocked else 0]);write('jump_dx',[24 if (facing==(action==5)) else 232,0]);write('jump_action',[action,0]);write('mk_movement_step',[index,0]);write('mk_movement_tick',[duration-1,0]);write('mk_action',[9,0]);write('mk_action_tick',[windows[f][0],0])
    origin=world_x()
    calls.call('Simulation');height=read('mk_jump_height')[0]
    assert read('mk_contact_hold')[0]==7 and read('mk_action')[1]==(0 if blocked else 4),(f,action,facing,blocked,'contact')
    assert int.from_bytes(read('mk_damage',4)[2:],'little')==1,'first native HP only at contact'
    assert read('damage_fraction')[1]==40 and int.from_bytes(read('mk_pending_damage',4)[2:],'little')==(5 if blocked else 22),'native damage queue'
    assert world_x()==origin,'contact drift'
    assert read('mk_movement_step')[0]==index
    before=read('mk_skill_tick')[1]
    for expected in range(6,-1,-1):
     calls.call('Simulation');assert read('mk_contact_hold')[0]==expected and read('mk_jump_height')[0]==height and read('mk_movement_step')[0]==index
     assert world_x()==origin,'hold drift'
    if not blocked:assert read('mk_skill_tick')[1]>before,'victim recovery was frozen'
    assert read('mk_movement_tick')[0]==128,'fall advanced during impact pause'
    calls.call('Simulation');assert read('mk_jump_height')[0]==height,'fall did not restart at rest'
    calls.call('Simulation');assert read('mk_jump_height')[0]==height,'nonzero initial fall velocity'
    calls.call('Simulation');assert read('mk_jump_height')[0]<height,'fall failed to accelerate'
    ground_fields=0
    for _ in range(100):
     assert world_x()==origin,'post-contact drift'
     if read('mk_stance')[0]!=4:break
     if read('mk_jump_height')[0]==0:
      ground_fields+=1
      assert read('mk_action')[0]==9,'landing recovered too early'
     calls.call('Simulation')
    else:raise AssertionError('kick failed to land')
    assert ground_fields==3,(f,action,facing,blocked,'landing hold',ground_fields)
    for _ in range(30):
     if read('mk_pending_damage',4)[2:]==bytes(2):break
     calls.call('Simulation')
    assert int.from_bytes(read('mk_damage',4)[2:],'little')==(5 if blocked else 19) and read('damage_fraction')[1]==(60 if blocked else 80),'native queued total'
    report['cases'].append([f,action,facing,blocked])
 exceptions=[]
 for f in range(7):
  for mode in ('vertical','miss'):
   calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
   write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[40,100 if mode=='miss' else 64]);write('attack_facing',[0,1])
   write('mk_stance',[4,2 if mode=='block' else 0]);write('mk_guard_stun',[0,10 if mode=='block' else 0]);write('jump_dx',[0 if mode=='vertical' else 24,0]);write('jump_action',[4,0]);write('mk_movement_step',[1,0]);write('mk_action',[9,0]);write('mk_action_tick',[7,0])
   calls.call('Simulation');assert read('mk_contact_hold')[0]==0,(f,mode,'unexpected hold')
   assert read('mk_action')[1]==(3 if mode=='vertical' else 0),(f,mode,'reaction')
   if mode=='block':assert int.from_bytes(read('mk_blocks',4)[2:],'little')==1
   exceptions.append([f,mode])
 # Use raw native 16.16 heights, not the production drop lookup, as the oracle.
 curves=[];max_error=0
 for case in motion['cases']:
  if case['mode']=='miss':continue
  holds=[r for r in case['trace'] if r['return_pc']==0xbdda]
  assert len(holds) in (8,9)
  fall=[r for r in case['trace'][holds[-1]['field']+1:] if r['return_pc']==0xc53c]
  assert [r['jump_counter'] for r in fall]==list(range(len(fall)))
  assert all(r['vy']==r['jump_counter']*0x9000 for r in fall)
  def scaled(r):return max(0,((104-r['y'])*65536-r['yf'])*4//(7*65536))
  f=motion['cases'].index(case)//6
  calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
  write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[16,96]);write('mk_stance',[4,0]);write('mk_action',[9,0]);write('mk_hit_latched',[1,0]);write('jump_dx',[24,0]);write('mk_movement_tick',[128,0]);write('movement_current',list(struct.pack('<HBB',745,1,scaled(holds[0])))+[0,0,0,0])
  for row in fall:
   calls.call('Simulation');error=abs(read('mk_jump_height')[0]-scaled(row));max_error=max(max_error,error)
   assert error<=1,(case['fighter'],case['direction'],case['mode'],row['jump_counter'],'native fall',read('mk_jump_height')[0],scaled(row))
  curves.append([case['fighter'],case['direction'],case['mode']])
 # An interrupted contact fall must not leak its cursor into a fresh jump.
 calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
 write('mk_fighter',[2,2]);write('mk_roster',[2,2]);write('mk_x',[40,64]);write('attack_facing',[0,1]);write('mk_stance',[4,0]);write('mk_action',[9,5]);write('mk_action_tick',[8,19]);write('mk_strike_kind',[0,4]);write('mk_hit_latched',[1,0]);write('mk_contact_hold',[5,0]);write('mk_movement_tick',[128,0]);write('movement_current',list(struct.pack('<HBB',747,1,10))+[0,0,0,0])
 calls.call('Simulation');assert read('mk_action')[0]==4 and read('mk_contact_hold')[0]==0 and read('mk_stance')[0]==0,'interrupted fall'
 write('mk_action',[0,0]);write('mk_hit_latched',[0,0]);write('mk_launch_height',[0,0]);write('launch_velocity',[0,0]);write('mk_net_keys',[16,0,0,0])
 calls.call('Simulation');assert read('mk_stance')[0]==4 and read('mk_movement_tick')[0]<128,'stale contact cursor on new jump'
 # Force the result gate while the winner is still in its contact fall.
 calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
 write('mk_fighter',[2,2]);write('mk_roster',[2,2]);write('mk_x',[16,96]);write('mk_stance',[4,0]);write('mk_action',[9,0]);write('mk_hit_latched',[1,0]);write('jump_dx',[24,0]);write('mk_contact_hold',[8,0]);write('mk_movement_tick',[128,0]);write('movement_current',list(struct.pack('<HBB',747,1,45))+[0,0,0,0]);write('mk_round_state',[1]);write('mk_round_winner',[0]);write('mk_round_tick',[30,0]);write('mk_damage',[0,0,100,0]);write('mk_ending_done',[0,1])
 for _ in range(80):
  calls.call('Simulation')
  if read('mk_round_state',1)[0]==2:
   assert read('mk_stance')[0]==read('mk_jump_height')[0]==0,'airborne victory after contact'
   break
 else:raise AssertionError('contact-fall winner failed to land')
 # Held Up starts a new jump only after the three grounded recovery fields.
 calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
 write('mk_fighter',[2,2]);write('mk_roster',[2,2]);write('mk_x',[16,96]);write('mk_stance',[4,0]);write('mk_action',[9,0]);write('mk_hit_latched',[1,0]);write('jump_dx',[24,0]);write('mk_contact_hold',[2,0]);write('mk_movement_tick',[128,0]);write('movement_current',list(struct.pack('<HBB',747,1,0))+[0,0,0,0]);write('mk_net_keys',[16,0,0,0])
 for _ in range(3):
  calls.call('Simulation');assert read('mk_movement_tick')[0]&128 and read('mk_jump_height')[0]==0,'landing Up lock'
 calls.call('Simulation');assert read('mk_stance')[0]==4 and read('mk_movement_tick')[0]<128,'held Up failed to jump after landing'
 boundaries=[]
 for f,(first,last) in enumerate(windows):
  for direction in (4,5):
   for facing in (0,1):
    for age in (first-1,first,last,last+1):
     calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
     write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[64,40] if facing else [40,64]);write('attack_facing',[facing,1-facing]);write('mk_stance',[4,0]);write('jump_dx',[24 if facing==(direction==5) else 232,0]);write('jump_action',[direction,0]);write('mk_movement_step',[1,0]);write('mk_action',[9,0]);write('mk_action_tick',[age,0])
     calls.call('Simulation');assert bool(read('mk_hit_latched')[0])==(first<=age<=last),(f,direction,facing,age,'kick window')
     boundaries.append([f,direction,facing,age])
  calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
  write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[40,64]);write('mk_stance',[4,0]);write('jump_dx',[24,0]);write('jump_action',[4,0]);write('mk_action',[9,0]);write('mk_action_tick',[last,0])
  calls.call('Simulation');assert read('mk_jump_height')[0]==read('mk_hit_latched')[0]==0,'grounded kick contact'
 report.update(passed=True,native_contact_wait_ticks=7,port_contact_counter=8,simulation_hz=60,native_hold_fields=[8,9],victim_continues=True,non_hold_cases=exceptions,hit_and_block_stop_horizontal_travel=True,blocked_diagonal_native_damage=6,native_fall_curves=curves,max_scaled_height_error=max_error,interrupt_then_jump=True,contact_fall_victory_grounded=True,landing_recovery_fields=3,landing_up_lock=True,window_boundaries=boundaries,grounded_kick_exclusions=7,contact_windows=windows,startup_pose_lookups=lookups,reaction_pose_lookups=hit_lookups)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'air-kick-hold-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
