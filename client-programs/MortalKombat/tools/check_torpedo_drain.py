"""Execute native health calendars, delayed KOs, persistence and corrected replay."""
import hashlib,json,socket,struct,subprocess,time,zlib,sys
from pathlib import Path
from avr_call_fixture import AvrCalls
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from torpedo_health_reference import calendar,reference
R=Path(__file__).resolve().parents[1];O=R/'build/actors';SMOKE='--smoke' in sys.argv;tag='torpedo-drain-smoke' if SMOKE else 'torpedo-drain';D=O/(tag+'-test');D.mkdir(exist_ok=True)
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
 trials=[(f,hp,0,0) for f in range(7) for hp in (*range(1,25),120)]
 trials += [(f,hp,owner,face) for f in range(7) for hp in (12,120) for owner,face in ((0,1),(1,0),(1,1))]
 if SMOKE:trials=[(f,hp,owner,face) for f,hp in ((2,12),(4,120)) for owner in (0,1) for face in (0,1)]
 checked=[];replays=0
 for f,hp,owner,face in trials:
  target=1-owner;initial=reset(f,hp,owner,face);events=calendar(f,hp);lethal=hp<=23
  for field in range(27):
   if field:
    replay=not SMOKE and hp in (12,120) and face==0
    if replay:calls.call('GameRollbackState',{24:0,22:0})
    write('mk_net_sound',[255,255]);calls.call('Simulation')
    if replay:
     expected=state();sound=read('mk_net_sound',2);calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==expected and read('mk_net_sound',2)==sound;replays+=1
   debits=sum(t<=field for t in events);value=min(100,(initial+debits*100)//120)
   assert damage(target)==value,('Native HP calendar',f,hp,owner,face,field,damage(target),value)
   assert read('damage_fraction',2)[target]==(initial+debits*100)%120,('Fractional HP calendar',f,hp,field)
   assert bool(num('mk_round_state'))==(lethal and field>=events[-1]),('KO happened at the wrong field',f,hp,field,num('mk_round_state'))
  checked.append([f,hp,owner,face,events[-1]]);print('health',checked[-1],flush=True)
 edges=[]
 if not SMOKE:
  # The source's early-wall and projectile-interrupted cases still lose 23 HP.
  assert all(c['damage']==min(23,c['initial_hp']) for c in reference['cases'] if c['root']!=582)
  interrupted=[c for c in reference['cases'] if c['shot'] is not None and c['contact'] is not None and c['owner_damage']]
  assert len(interrupted)==2 and all(c['damage']==23 and c['recoil'] is None for c in interrupted)
  for owner in (0,1):
   target=1-owner
   for face in (0,1):
    for context in ('wall','owner-hit','victim-hit','morph','reptile','airborne','input-buffer'):
     f=6 if context=='reptile' else 2;reset(f,120,owner,face,wall=context=='wall',morph=context=='morph',reptile=context=='reptile',airborne=context=='airborne')
     for field in range(1,28):
      if context=='input-buffer':write('mk_net_keys',b''.join((771 if field%2 and i==target else 0).to_bytes(2,'little') for i in range(2)))
      if field==2 and context in ('owner-hit','victim-hit'):
       slot=owner if context=='owner-hit' else target;actions=list(read('mk_action',2));actions[slot]=14;write('mk_action',actions);stuns=list(read('mk_stun',2));stuns[slot]=60;write('mk_stun',stuns)
      calls.call('Simulation')
     expected=19
     assert damage(target)==expected,(context,owner,face,damage(target),expected)
     if context in ('wall','owner-hit','victim-hit'):assert not num('mk_throw_owner')
     assert read('mk_torpedo_drain',2)[target]==0;edges.append([context,owner,face,expected])
 trades=[]
 if not SMOKE:
  for face in (0,1):
   reset(4,120,0,face)
   # Both attacks are evaluated before either reaction is applied.
   calls.call('GameNetworkState',{24:1})
   for name,value in dict(mk_net_active=[1],mk_net_simulating=[1],mk_game_mode=[1],mk_timer=[99],mk_fighter=[4,4],mk_roster=[4,4],mk_x=[60,40] if face else [40,60],mk_action=[12,12],mk_action_tick=[11,11],attack_facing=[face,1-face],damage_fraction=[60,60]).items():write(name,value)
   calls.call('CombatContacts')
   for field in range(27):
    if field:calls.call('Simulation')
    value=(60+sum(t<=field for t in calendar(4,120))*100)//120
    assert damage(0)==damage(1)==value,('Simultaneous torpedo lost a damage process',face,field,damage(0),damage(1),value)
   trades.append([face,damage(0),damage(1)])
 punch_trades=[]
 if not SMOKE:
  meta=json.loads((O/'assets.json').read_text());data=(O/'MK.DAT').read_bytes()
  for face in (0,1):
   for low in (0,1):
    calls.call('GameNetworkState',{24:1});window=meta['contact_windows']['address']+30+low*3;age=data[window];gap=min(28,data[window+2])
    for name,value in dict(mk_net_active=[1],mk_net_simulating=[1],mk_game_mode=[1],mk_timer=[99],mk_fighter=[4,1],mk_roster=[4,1],mk_x=[40+gap,40] if face else [40,40+gap],mk_action=[12,1],mk_action_tick=[11,age],attack_facing=[face,1-face],damage_fraction=[60,60],mk_strike_kind=[0,low],punch_low=[0,low]).items():write(name,value)
    calls.call('CombatContacts');assert num('mk_throw_owner')==1
    # Native duels never trade: the torpedo cancels the punch of the same field.
    assert not read('mk_blood_age',2)[0] and not damage(0),('A cancelled punch still landed',face,low)
    calls.call('SkillPose',{24:1})
    for _ in range(26):calls.call('Simulation')
    assert damage(1)==19,('Counter-hit lost queued damage',face,low)
    punch_trades.append([face,low,damage(1)])
 from pose_preservation import compare
 preserved=compare(O/'torpedo-partial-opt/baseline',O) if (O/'torpedo-partial-opt/baseline').exists() else 0
 report.update(passed=True,preserved_pose_facings=preserved,source_hp_cases=175,avr_cases=checked,corrected_field_replays=replays,edge_cases=edges,snapshot_bytes=209,independent_damage_clock=True,simultaneous_torpedo_cases=trades,simultaneous_punch_cases=punch_trades,assets_unchanged=(O/'MK.ALL').read_bytes()==(O/'torpedo-drain-opt/baseline/MK.ALL').read_bytes())
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/(tag+'-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
