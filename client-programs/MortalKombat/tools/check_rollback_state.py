"""Exercise production AVR snapshot, CRC, corrected replay and frozen blitting."""
import hashlib,json,shutil,socket,subprocess,time,struct,zlib
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'rollback-state-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
# Private harness: replace the presented breakpoint with ICALL / RJMP -2.
fixture=bytearray((O/'MORTALK1.UZE').read_bytes());fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0]
struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(RUN/'MORTALK1.UZE').unlink();(RUN/'MORTALK1.UZE').write_bytes(fixture)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_fighter',[6,2]);write('mk_front_state',[4]);run('mk_presented');api.fixture_roster()
 from avr_call_fixture import AvrCalls
 import zlib,statistics
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 rom=(O/'MK.bin').read_bytes();ranges=[]
 for i in range(rom[sym['net_state_count']]):
  off=sym['net_state']+3*i;ranges.append((int.from_bytes(rom[off:off+2],'little'),rom[off+2]))
 size=sum(n for a,n in ranges);assert size<=512
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a&4095:(a&4095)+n] for a,n in ranges)
 def snap(slot,restore):return calls.call('GameRollbackState',{24:slot,22:restore})
 # Verify the assembly CRC and every state byte, all eight ring slots.
 timing=[]
 for slot in range(8):
  for a,n in ranges:api.command(f'WRITE_MEM SRAM {a&4095} '+' '.join(str((a+k+slot*31)&255) for k in range(n)))
  expected=state();crc=calls.call('GameNetworkState',{24:0});assert int.from_bytes(bytes(crc['regs'][22:26]),'little')==zlib.crc32(expected)
  timing.append(snap(slot,0)['elapsed_cycles']);calls.call('GameNetworkState',{24:1});assert state()==bytes(size)
  timing.append(snap(slot,1)['elapsed_cycles']);assert state()==expected
  assert api.memory('SPIRAM',63*65536+slot*512,size)==expected
 # Replay four corrected ticks after divergent predictions, all seven fighters.
 write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);simcycles=[];corrections=0
 pads=[128,0,32,128|2,0,16|256,0,64,512,1024,32|2,0,128|1,0,256,0]
 for f in range(7):
  calls.call('GameNetworkState',{24:1});write('mk_fighter',[f,(f+1)%7]);write('mk_roster',[f,(f+1)%7]);write('mk_x',[44,68]);write('mk_timer',[99]);write('oldmotion',[255,255])
  for block in range(16):
   snap(0,0)
   def advance(wrong=False):
    for t in range(4):
     p=pads[(block*4+t)%len(pads)];q=0 if wrong else pads[(block*4+t+5)%len(pads)]
     write('mk_net_keys',list(p.to_bytes(2,'little')+q.to_bytes(2,'little')))
     simcycles.append(calls.call('Simulation')['elapsed_cycles'])
   advance();expected=state();snap(0,1);advance(True);snap(0,1);advance();assert state()==expected,('replay differs',f,block);corrections+=1
 # Correct a predicted blocked knee into a hit, including its delayed voice.
 knee_cues=json.loads((O/'audio-cues.json').read_text())['knee_clip_ids'];knee_replays=[]
 for f in range(7):
  calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);write('mk_game_mode',[1]);write('mk_timer',[99])
  contact=api.memory('SPIRAM',json.loads((O/'assets.json').read_text())['contact_windows']['address']+f*30+27,1)[0]
  write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[20,40]);write('damage_fraction',[60,60]);write('mk_action',[2,0]);write('mk_strike_kind',[9,0]);write('mk_action_tick',[contact,0]);write('attack_facing',[0,1]);write('mk_net_sound',[255,255])
  def knee_hit():
   calls.call('CombatContacts');assert read('mk_net_sound',2)==b'\xff\xff';calls.call('SkillPose',{24:1});calls.call('Simulation')
  snap(0,0);effects=num('audio_effects',2);knee_hit();expected=state();voice=read('mk_net_sound',2);assert voice==bytes([255,knee_cues[f]|128])
  snap(0,1);write('mk_stance',[0,3]);write('mk_net_sound',[255,255]);calls.call('CombatContacts');assert read('mk_net_sound',2)==bytes([255,136])
  snap(0,1);write('mk_net_sound',[255,255]);knee_hit();assert state()==expected and read('mk_net_sound',2)==voice and num('audio_effects',2)==effects,('knee replay',f)
  knee_replays.append(f)
 # True sweeps use their later contact age and distinct chip/full damage.
 sweep_replays=[]
 for f,rule in enumerate(json.loads((O/'sweep-rules.json').read_text())['records']):
  calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[30,60]);write('damage_fraction',[60,60]);write('mk_action',[6,0]);write('mk_action_tick',[rule['start'],0]);write('attack_facing',[0,1]);write('mk_net_sound',[255,255])
  snap(0,0);effects=num('audio_effects',2);calls.call('CombatContacts');expected=state();voice=read('mk_net_sound',2);assert read('mk_damage',4)==bytes([0,0,1,0]) and read('mk_pending_damage',4)==bytes([0,0,14,0]) and voice==bytes([255,255]) and read('mk_skill_step',2)==bytes([0,4])
  snap(0,1);write('mk_stance',[0,3]);write('mk_net_sound',[255,255]);calls.call('CombatContacts');assert read('mk_damage',4)==bytes([0,0,1,0]) and read('mk_pending_damage',4)==bytes([0,0,3,0])
  snap(0,1);write('mk_net_sound',[255,255]);calls.call('CombatContacts');assert state()==expected and read('mk_net_sound',2)==voice and num('audio_effects',2)==effects,('sweep replay',f)
  sweep_replays.append(f)
 # Sweep impact events must survive corrected replay on both player lanes.
 sweep_impacts=[];cues=json.loads((O/'audio-cues.json').read_text());ref=json.loads((O/'sweep-recovery-reference.json').read_text())['cases']
 for f,c in enumerate(ref):
  event=next(r['field']-c['contact'] for r in c['events'] if r['field']>=c['contact'])
  for owner in (0,1):
   calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[20,80]);write('mk_action',[4 if i==owner else 0 for i in range(2)]);write('mk_skill_step',[4 if i==owner else 0 for i in range(2)]);write('mk_skill_tick',[event if i==owner else 0 for i in range(2)]);write('mk_net_sound',[255,255]);snap(0,0);effects=num('audio_effects',2);calls.call('Simulation');expected=state();voice=read('mk_net_sound',2);assert voice[owner]==(cues['sweep_impact_clip_ids'][f]|128) and voice[1-owner]==255
   snap(0,1);write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==expected and read('mk_net_sound',2)==voice and num('audio_effects',2)==effects
   write('mk_net_sound',[255,255]);calls.call('Simulation');assert read('mk_net_sound',2)==b'\xff\xff';sweep_impacts.append([f,owner])
 # A saved first-rising-field cursor must reproduce the uppercut voice once.
 upper_replays=[]
 for f in (3,5):
  for owner in (0,1):
   calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[20,80]);write('mk_action',[4 if i==owner else 0 for i in range(2)]);write('mk_skill_step',[1 if i==owner else 0 for i in range(2)]);write('mk_skill_tick',[1 if i==owner else 0 for i in range(2)]);write('mk_net_sound',[255,255])
   snap(0,0);effects=num('audio_effects',2);calls.call('Simulation');expected=state();voice=read('mk_net_sound',2);assert voice[owner]==((59+(f==5))|128) and voice[1-owner]==255
   snap(0,1);write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==expected and read('mk_net_sound',2)==voice and num('audio_effects',2)==effects,('uppercut replay',f,owner)
   write('mk_net_sound',[255,255]);calls.call('Simulation');assert read('mk_net_sound',2)==b'\xff\xff','uppercut replay repeated voice'
   upper_replays.append([f,owner])
 # Exhaustive packed-byte colors/transparency for the streaming ice compositor.
 write('mk_net_active',[0]);rowaddr=sym['row']&65535;source=63*65536+12000;ice=[0]+[4]*6+[14]*8+[15];icecycles=[]
 for start in range(0,256,64):
  values=bytes(range(start,start+64));old=bytes((i*37+91)&255 for i in values)
  api.command(f'WRITE_MEM SPIRAM {source} '+' '.join(map(str,values)));write('row',old)
  result=calls.call('WalkSpiFrozen',{24:63,22:12000&255,23:12000>>8,20:rowaddr&255,21:rowaddr>>8,18:64});icecycles.append(result['elapsed_cycles'])
  expected=bytes(((ice[b>>4]<<4) if b>>4 else d&240)|(ice[b&15] if b&15 else d&15) for b,d in zip(values,old))
  assert read('row',64)==expected,('ice pixels',start)
  write('row',old)
  calls.call('WalkSpiMask',{24:63,22:12000&255,23:12000>>8,20:rowaddr&255,21:rowaddr>>8,18:64})
  expected=bytes(d & ((0 if b>>4 else 240)|(0 if b&15 else 15)) for b,d in zip(values,old))
  assert read('row',64)==expected,('red banner pixels',start)
 report['red_banner_byte_patterns']=256
 report.update(passed=True,snapshot_bytes=size,snapshot_slots=8,corrected_four_tick_windows=corrections,corrected_knee_voice_replays=knee_replays,corrected_sweep_contact_replays=sweep_replays,corrected_sweep_impact_replays=sweep_impacts,corrected_uppercut_voice_replays=upper_replays,crc_matches_zlib=True,ice_byte_patterns=256,snapshot_max_cycles=max(timing),simulation_max_cycles=max(simcycles),simulation_median_cycles=statistics.median(simcycles),ice_cycles_per_64_bytes=icecycles)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'rollback-state-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
