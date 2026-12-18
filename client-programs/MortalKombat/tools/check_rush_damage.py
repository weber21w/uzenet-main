"""Execute native rush hit/chip rules, fractional health, KO and corrected replay."""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from health_queue_reference import effective_damage,effective_units
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'rush-damage-test';D.mkdir(exist_ok=True)
rom=(O/'MORTALK1.UZE').read_bytes();baseline=O/'rush-timing-opt/baseline'
payload_unchanged=rom[61952:]==(baseline/'MORTALK1.UZE').read_bytes()[61952:]
assets=json.loads((O/'assets.json').read_text())
assert payload_unchanged or assets.get('native_torpedo_recoil'),'Unaccounted graphics change'
source=json.loads((O/'native-rush-timing-reference.json').read_text());assert source['source_sha256']==EXPECTED
rules=json.loads((O/'rush-damage-rules.json').read_text());assert rules['reference_sha256']==hashlib.sha256((O/'native-rush-timing-reference.json').read_bytes()).hexdigest()
assert all(not p.get('rom_patches') for p in source['provenance'])
names=json.loads((O/'assets.json').read_text())['fighters'];tested=(0,1,2,4,5,6);native_hit={};native_chip={}
for f in tested:
 for mode,table in (('hit',native_hit),('block',native_chip)):
  cases=source['cases'] if f!=2 else json.loads((O/('native-slide-recovery-reference.json' if mode=='hit' else 'native-slide-block-reference.json')).read_text())['cases']
  values={c['damage'] for c in cases if c['fighter']==names[f] and (f==2 or c['mode']==mode) and not c.get('lethal')}
  assert len(values)==1,(f,mode,values);table[f]=values.pop()
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
binary=(O/'MK.bin').read_bytes()
# The wave reaches only airborne targets: check_sonya_moves replays its trials.
wave=json.loads((O/'native-sonya-wave-reference.json').read_text());assert wave['source_sha256']==EXPECTED
hits={c['damage'] for c in wave['cases'] if c['contact'] is not None and c['initial_hp']==120};assert len(hits)==1
sonya=dict(mk_native_rush_damage=hits.pop(),mk_native_rush_chip=0)
for symbol,table in (('mk_native_rush_damage',native_hit),('mk_native_rush_chip',native_chip)):
 for f,value in table.items():assert binary[sym[symbol]+f]==value,('Actual linked native rule',symbol,f)
 assert binary[sym[symbol]+3]==sonya[symbol],'Sonya square-wave rule'
fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=100\n')
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'))
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster()
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 ranges=[(int.from_bytes(binary[sym['net_state']+n*3:sym['net_state']+n*3+2],'little')&4095,binary[sym['net_state']+n*3+2]) for n in range(binary[sym['net_state_count']])]
 assert sum(n for a,n in ranges)==209
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
 dynamics=json.loads((O/'dynamics-reference.json').read_text())['rows']
 # First field a native rush can connect, and a distance inside its reach.
 CONTACT=(9,13,11,10,11,8,10);REACH=(20,20,20,20,20,30,20)
 def contact(f,owner,facing,stance):
  target=1-owner;effective=facing^(f==6)
  write('mk_x',[(60 if effective else 60-REACH[f]) if i==owner else (60-REACH[f] if effective else 60) for i in range(2)])
  write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('mk_hit_latched',[0,0]);write('mk_skill_step',[0,0]);write('mk_skill_tick',[0,0])
  write('mk_action_tick',[CONTACT[f] if i==owner else 0 for i in range(2)])
  write('mk_stance',[stance if i==target else 0 for i in range(2)]);write('attack_facing',[facing if i==owner else 1-facing for i in range(2)])
  write('teleport_x',b''.join(struct.pack('<h',x*16) for x in read('mk_x',2)));write('mk_net_sound',[255,255])
 def reset(f,owner,facing,stance,morph=False):
  calls.call('GameNetworkState',{24:1})
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_net_keys=[0,0,0,0],mk_game_mode=[1],mk_timer=[99],damage_fraction=[60,60],oldmotion=[255,255]).items():write(n,v)
  write('mk_fighter',[f,f]);write('mk_roster',[8 if morph and i==owner else f for i in range(2)]);write('mk_morph',[int(morph and i==owner) for i in range(2)]);contact(f,owner,facing,stance)
 def health(target):return int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')
 hits=[];blocks=[];kos=[];finish_kos=[];replays=[];repeat_checks=0
 for f in tested:
  for owner in (0,1):
   target=1-owner
   for facing in (0,1):
    for morph in (False,True):
     reset(f,owner,facing,0,morph);calls.call('CombatContacts')
     
     if f==4:
      for _ in range(26):calls.call('Simulation')
     assert effective_damage(read,target)==(native_hit[f]*100+60)//120,('Native full rush damage',f,owner,facing,morph,health(target))
     assert int.from_bytes(read('mk_hits',4)[owner*2:owner*2+2],'little')==1
     hits.append([f,owner,facing,morph])
    for stance in ((3,) if f==2 else (2,3) if f==4 else (2,)): # The other rushes pass over a crouching guard.
     reset(f,owner,facing,stance)
     for n in range(1,9):
      contact(f,owner,facing,stance);calls.call('CombatContacts')
      expected=(native_chip[f]*100*n+60)//120
      assert effective_damage(read,target)==expected and effective_units(read,target)%120==(native_chip[f]*100*n+60)%120,('Fractional rush chip',f,owner,facing,stance,n)
      assert int.from_bytes(read('mk_blocks',4)[target*2:target*2+2],'little')==n and int.from_bytes(read('mk_hits',4)[owner*2:owner*2+2],'little')==0
      assert read('mk_net_sound',2)==bytes(136 if i==target else 255 for i in range(2)),'Block cue on wrong lane'
      assert read('mk_action',2)[target]==0 and not num('mk_round_state')
      write('mk_net_sound',[255,255]);before=state();calls.call('ExtendedContacts');assert state()==before and read('mk_net_sound',2)==b'\xff\xff','Rush repeated chip or sound';repeat_checks+=1
     blocks.append([f,owner,facing,stance])
     reset(f,owner,facing,stance);write('mk_damage',b''.join((99 if i==target else 0).to_bytes(2,'little') for i in range(2)));calls.call('CombatContacts')
     assert health(target)>=100 and num('mk_round_state') and num('mk_round_winner')==owner,('Rush chip KO',f,owner,facing,stance)
     assert not read('mk_launch_height',2)[target];kos.append([f,owner,facing,stance])
     # Correcting a lethal hit into a blocked chip KO changes the FINISH path.
     reset(f,owner,facing,stance);write('mk_round_wins',[int(i==owner) for i in range(2)]);write('mk_damage',b''.join((99 if i==target else 0).to_bytes(2,'little') for i in range(2)))
     calls.call('GameRollbackState',{24:0,22:0});effects=num('audio_effects',2);calls.call('CombatContacts')
     assert num('mk_round_state')==5 and num('mk_round_winner')==owner and health(target)>=100,('Chip KO did not enter FINISH',f,owner,facing,stance)
     finish_state=state();finish_sound=read('mk_net_sound',2)
     calls.call('GameRollbackState',{24:0,22:1});write('mk_stance',[0,0]);calls.call('CombatContacts');assert num('mk_round_state')==(5 if f==6 else 11),'Predicted lethal hit must await the fall; the teleport punch leaves its victim standing'
     calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('CombatContacts')
     assert state()==finish_state and read('mk_net_sound',2)==finish_sound and num('audio_effects',2)==effects,('Corrected FINISH chip replay',f,owner,facing,stance)
     finish_kos.append([f,owner,facing,stance])
     reset(f,owner,facing,stance);calls.call('GameRollbackState',{24:0,22:0});effects=num('audio_effects',2)
     calls.call('CombatContacts');correct=state();sound=read('mk_net_sound',2)
     calls.call('GameRollbackState',{24:0,22:1});write('mk_stance',[0,0]);calls.call('CombatContacts');assert health(target)==1 and int.from_bytes(read('mk_pending_damage',4)[target*2:target*2+2],'little')==native_hit[f]-1
     calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('CombatContacts')
     assert state()==correct and read('mk_net_sound',2)==sound and num('audio_effects',2)==effects,('Corrected block replay',f,owner,facing,stance)
     replays.append([f,owner,facing,stance])
  print('rush damage',names[f],native_hit[f],native_chip[f],flush=True)
 report.update(passed=True,source_observation_trials=len(rules['observations'])*6,hit_cases=hits,block_cases=blocks,chip_ko_cases=kos,finish_chip_ko_cases=finish_kos,corrected_replays=replays,duplicate_contact_checks=repeat_checks,asset_payload_unchanged=payload_unchanged,graphics_change_accounted_for=bool(assets.get("native_torpedo_recoil")),snapshot_bytes=209,sonya_wave_damage=sonya['mk_native_rush_damage'],native_hit=native_hit,native_chip=native_chip)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'rush-damage-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
