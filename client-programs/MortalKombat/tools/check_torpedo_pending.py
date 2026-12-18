"""Execute native health calendars, delayed KOs, persistence and corrected replay."""
import hashlib,json,socket,struct,subprocess,time,zlib,sys
from pathlib import Path
from avr_call_fixture import AvrCalls
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from torpedo_health_reference import calendar,reference
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';SMOKE='--smoke' in sys.argv;tag='torpedo-pending-smoke' if SMOKE else 'torpedo-pending';D=O/(tag+'-test');D.mkdir(exist_ok=True)
native=json.loads((O/'native-torpedo-pending-reference.json').read_text());assert native['passed'] and native['source_sha256']==EXPECTED and len(native['cases'])==6
assert native['provenance']['sha256']==EXPECTED and not native['provenance'].get('rom_patches')
for c in native['cases']:
 assert min(q['hp'] for q in c['trace'])==max(0,c['initial_hp']-23) and c['trace'][-1]['pending']==0
 assert c['mode']=='control' or c['intervention']['pending']>0
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes();binary=(O/'MK.bin').read_bytes();fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207]);n=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+n])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\n')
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
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster();calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 ranges=[(int.from_bytes(binary[sym['net_state']+i*3:sym['net_state']+i*3+2],'little')&4095,binary[sym['net_state']+i*3+2]) for i in range(binary[sym['net_state_count']])];assert sum(n for a,n in ranges)==209
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
 def damage(t):return int.from_bytes(read('mk_damage',4)[t*2:t*2+2],'little')
 def reset(f,hp,owner,face,morph=False,reptile=False,wall=False,airborne=False):
  calls.call('GameNetworkState',{24:1});target=1-owner;initial=(120-hp)*100+60
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],mk_camera=[0 if face else 96] if wall else [96 if face else 0],oldmotion=[255,255],mk_fighter=[4 if i==owner else f for i in range(2)],mk_roster=[8 if morph and i==owner else 9 if reptile and i==target else 4 if i==owner else f for i in range(2)],mk_morph=[int(morph and i==owner) for i in range(2)],mk_net_sound=[255,255],mk_net_keys=bytes(4),damage_fraction=[initial%120 if i==target else 60 for i in range(2)]).items():write(n,v)
  write('mk_damage',b''.join((initial//120 if i==target else 0).to_bytes(2,'little') for i in range(2)))
  write('mk_x',[(32 if face else 80) if i==owner else (4 if face else 108) for i in range(2)] if wall else [(104 if face else 8) if i==owner else (76 if face else 36) for i in range(2)])
  write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[11 if i==owner else 0 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)])
  if airborne:write('mk_jump_height',[24 if i==target else 0 for i in range(2)])
  calls.call('CombatContacts');assert num('mk_throw_owner')==owner+1
  calls.call('SkillPose',{24:owner});calls.call('SkillPose',{24:target});return initial
 contexts=('frozen','speared','hit','idle','sweep','launched','morph','punch')
 trials=[(f,hp,owner,face,context) for f in (0,2,4) for hp in (12,120) for owner in (0,1) for face in (0,1) for context in contexts]
 if SMOKE:trials=[(2,120,owner,face,context) for owner,face in ((0,0),(1,1)) for context in ('frozen','idle')]
 checked=[];replays=0
 for f,hp,owner,face,context in trials:
  target=1-owner;initial=reset(f,hp,owner,face);events=calendar(f,hp)
  for field in range(1,31):
   if field==2:
    actions=list(read('mk_action',2));actions[target]={'frozen':14,'speared':15,'hit':3,'idle':0,'sweep':4,'launched':4,'morph':0,'punch':1}[context];write('mk_action',actions)
    steps=list(read('mk_skill_step',2));steps[target]=4 if context=='sweep' else 0;write('mk_skill_step',steps);ticks=list(read('mk_skill_tick',2));ticks[target]=0;write('mk_skill_tick',ticks)
    stuns=list(read('mk_stun',2));stuns[target]=60 if context in ('frozen','speared') else 0;write('mk_stun',stuns)
    if context=='launched':write('mk_launch_height',[24 if i==target else 0 for i in range(2)]);write('launch_velocity',[6 if i==target else 0 for i in range(2)])
    if context=='morph':write('mk_roster',[8 if i==target else 4 for i in range(2)]);write('mk_morph',[int(i==target) for i in range(2)]);write('mk_fighter',[6 if i==target else 4 for i in range(2)])
    if context=='punch':write('mk_action_tick',[0,0]);write('punch_queue_age',[10 if i==target else 0 for i in range(2)]);write('punch_queue',[1 if i==target else 0 for i in range(2)])
   replay=not SMOKE
   if replay:calls.call('GameRollbackState',{24:0,22:0})
   write('mk_net_sound',[255,255]);calls.call('Simulation')
   if replay:
    expected=state();sound=read('mk_net_sound',2);calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==expected and read('mk_net_sound',2)==sound;replays+=1
   n=sum(t<=field for t in events);assert damage(target)==min(100,(initial+n*100)//120),('Pending damage lost on victim replacement',f,hp,owner,face,context,field,damage(target))
   if context=='frozen' and hp==120 and field>=2:assert read('mk_stun',2)[target]==61-field,('Damage overwrote freeze timer',field,list(read('mk_stun',2)))
  assert not read('mk_torpedo_drain',2)[target]
  checked.append([f,hp,owner,face,context]);print('pending survives',checked[-1],flush=True)
 resets=[]
 for owner in (0,1):
  for face in (0,1):
   reset(2,120,owner,face);calls.call('Simulation');assert read('mk_torpedo_drain',2)[1-owner]
   calls.call('GameNetworkState',{24:1});assert read('mk_torpedo_drain',2)==bytes(2)
   for _ in range(30):calls.call('Simulation')
   assert read('mk_damage',4)==bytes(4);resets.append([owner,face])
 from pose_preservation import compare
 assert compare(O/'torpedo-pending-opt/baseline',O)==3676 and compare(O/'torpedo-pending-opt/baseline',O,green=True)==484
 from pose_preservation import compare_pack
 compare_pack(O/'torpedo-pending-opt/baseline',O)
 report.update(passed=True,source_intervention_cases=6,avr_cases=checked,corrected_field_replays=replays,round_reset_cases=resets,snapshot_bytes=209,preserved_pose_facings=3676,preserved_green_facings=484,assets_unchanged=True,damage_independent_of_recovery=True,freeze_timer_preserved=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/(tag+'-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
