from torpedo_health_reference import meter as expected_meter
"""Audit native hit pixels, paired world motion, recovery, KO and rollback."""
import hashlib,json,socket,struct,subprocess,time,zlib,sys
from pathlib import Path
import numpy as np
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from pose_preservation import compare
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'torpedo-hit-opt/baseline';D=O/'torpedo-hit-test';D.mkdir(exist_ok=True)
QUICK='--edges-only' in sys.argv
m=json.loads((O/'assets.json').read_text());art=json.loads((O/'native-torpedo-hit-art.json').read_text());blob=(O/'MK.DAT').read_bytes();entry=m['native_torpedo_hit'];layout=json.loads((O/'sweep-recovery-layout.json').read_text());assert art['source_sha256']==EXPECTED
preserved=compare(B,O);green=compare(B,O,green=True);assert preserved==3462 and green==462
cases={};fields=0
for c in art['cases']:
 f=m['fighters'].index(c['fighter']);mode=9+int(c['lethal']);a,n,ko=struct.unpack_from('<IBB',blob,layout['descriptor_address']+(f*11+mode)*6);offset,reserved,hold,runs=struct.unpack_from('<HBBB',blob,a);assert (n,ko,hold,runs)==(c['fields'],c['fields']-1,c['hold_fields'],c['hold_runs'])
 decoded=[];cursor=a+5
 while len(decoded)<n:
  pid,ticks=struct.unpack_from('<HB',blob,cursor);cursor+=3;decoded.extend([pid]*ticks)
 assert decoded==c['steps'] and sum(t for p,t in c['runs'][:runs])==hold
 motion=[struct.unpack_from('<Bb',blob,entry['motion']['address']+offset+t*2) for t in range(hold)];assert [list(row) for row in motion]==c['carry_motion']
 ref=json.loads((O/('native-torpedo-victim-lethal-reference.json' if c['lethal'] else 'native-torpedo-victim-reference.json')).read_text());assert ref['source_sha256']==EXPECTED;native=next(q for q in ref['cases'] if q['folder']==c['source_folder']);trace=native['trace']
 def world(row,pre=''):return (row[pre+'x']+(row['camera']-65536 if row['camera']>=32768 else row['camera']))*65536+row[pre+'xf']
 for t,(dx,correction) in enumerate(motion,c['contact']+1):
  assert world(trace[t],'attacker_')-world(trace[t-1],'attacker_')==dx*8192
  assert world(trace[t])-world(trace[t-1])==(dx+correction)*8192
 assert all(world(row)==world(trace[c['recoil']]) for row in trace[c['recoil']+1:c['ready']])
 for t,pid in enumerate(decoded):
  a,w,x,h,y=struct.unpack_from('<IBbBb',blob,m['packed_pose_directory']+pid*8)
  for face in (0,1):
   raw=np.frombuffer(blob[a+face*w*h//2:a+(face+1)*w*h//2],np.uint8).reshape(h,w//2);canvas=np.zeros((124,160),np.uint8);left=64+(48-w-x if face else x);canvas[36+y:36+y+h,left:left+w]=np.stack((raw>>4,raw&15),-1).reshape(h,w);assert hashlib.sha256(canvas.tobytes()).hexdigest()==c['field_pixel_sha256'][t][face],('Native hit pixels',f,c['lethal'],t,face)
  fields+=1
 cases[f,c['lethal']]=c
# Every changed byte belongs to a proven prior bitmap/free span or retired table.
old=json.loads((B/'assets.json').read_text());before=(B/'MK.DAT').read_bytes();allowed=np.zeros(len(blob),bool)
for p in old['poses']+old['combat_poses']:
 a=p['offset'];allowed[a:a+(p['width']+4)*p.get('height',84)]=True
for a,z in old['packed_free_spans']:allowed[a:z]=True
for a,n in ((old['packed_pose_directory'],1731*8),(json.loads((B/'sweep-recovery-layout.json').read_text())['descriptor_address'],8*9*6)):allowed[a:a+n]=True
for p in old['reptile_inline_records']:allowed[p['offset']:p['offset']+p['bytes']]=True
from pose_preservation import allow_recovery_audio
allow_recovery_audio(allowed,m,before,blob)
from pose_preservation import allow_torpedo_partial
allow_torpedo_partial(allowed,m)
from pose_preservation import allow_sonya_moves
allow_sonya_moves(allowed,m)
assert len(blob)==len(before) and not np.any((np.frombuffer(blob,np.uint8)!=np.frombuffer(before,np.uint8))&~allowed),'Unaccounted storage change'
for key,expected in (('idle_lookup',bytes(v for row in m['sequences'] for v in row+[0]*(60-len(row)))),):
 e=entry[key];assert blob[e['address']:e['address']+e['bytes']]==expected
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)};rom=(O/'MORTALK1.UZE').read_bytes();binary=(O/'MK.bin').read_bytes();fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207]);size=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+size])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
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
 api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'));run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster();calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 ranges=[(int.from_bytes(binary[sym['net_state']+j*3:sym['net_state']+j*3+2],'little')&4095,binary[sym['net_state']+j*3+2]) for j in range(binary[sym['net_state_count']])];assert sum(n for a,n in ranges)==209
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
 def reset(f,owner,face,lethal=False,morph=False,reptile=False):
  calls.call('GameNetworkState',{24:1});target=1-owner
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],mk_camera=[96 if face else 0],damage_fraction=[80 if lethal and i==target else 60 for i in range(2)],oldmotion=[255,255],mk_fighter=[4 if i==owner else f for i in range(2)],mk_roster=[8 if morph and i==owner else 9 if reptile and i==target else 4 if i==owner else f for i in range(2)],mk_morph=[int(morph and i==owner) for i in range(2)],mk_net_sound=[255,255],mk_net_keys=bytes(4)).items():write(n,v)
  write('mk_x',[(104 if face else 8) if i==owner else (76 if face else 36) for i in range(2)]);write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[11 if i==owner else 0 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)]);write('mk_damage',b''.join((99 if lethal and i==target else 0).to_bytes(2,'little') for i in range(2)))
 def recoil_marker(f,lethal=False):return 129+f*2+int(lethal) if m.get('native_torpedo_hit_recoil') else 128
 def root(i):return (read('mk_x',2)[i]+num('mk_camera'))*16+read('position_fraction',2)[i]
 avr=[];replays=0;walls=[];fraction_walls=[];sound_cases=[];wall_sound_cases=[];interrupts=[];victim_interrupts=[];finish=[];bosses=[];special=[];duplicates=0
 for f in ([] if QUICK else range(7)):
  for owner in (0,1):
   target=1-owner
   for face in (0,1):
    for lethal in (False,True):
     c=cases[f,lethal];reset(f,owner,face,lethal);calls.call('CombatContacts');assert num('mk_throw_owner')==owner+1 and read('mk_skill_step',2)[target]==10+lethal
     start=[root(i) for i in range(2)];travel=[0,0];health=read('mk_damage',4)
     for t,pid in enumerate(c['steps']):
      if t:
       if t<=c['hold_fields']:
        dx,correction=c['carry_motion'][t-1];travel[owner]+=dx;travel[target]+=dx+correction
       write('mk_net_sound',[255,255]);calls.call('GameRollbackState',{24:0,22:0});calls.call('Simulation');correct=state();sound=read('mk_net_sound',2);calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==correct and read('mk_net_sound',2)==sound;replays+=1
      else:
       calls.call('SkillPose',{24:owner});regs=calls.call('SkillPose',{24:target})['regs'];assert regs[24]+regs[25]*256==pid
      actual=int.from_bytes(read('pose',4)[target*2:target*2+2],'little') if t else pid
      if t:assert actual==pid,('Victim drawing',f,owner,face,lethal,t,actual,pid,list(read('mk_ending_step',2)),list(read('mk_ending_tick',2)))
      assert not read('mk_launch_height',2)[target] and not read('mk_jump_height',2)[target],('Victim left ground',f,t)
      assert root(target)==start[target]+(-1 if face else 1)*travel[target],('Victim world root',f,owner,face,lethal,t,root(target)-start[target],travel[target])
      if t<c['hold_fields']:assert root(owner)==start[owner]+(-1 if face else 1)*travel[owner] and num('mk_throw_owner')==owner+1
      if t==c['hold_fields']:assert not num('mk_throw_owner') and read('mk_skill_step',2)[owner]==recoil_marker(f,lethal)
      expected=expected_meter(f,lethal,t,hp=1 if lethal else 120);assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==expected,('Native drain',f,t)
      health=read('mk_damage',4);pending=read('mk_pending_damage',4);calls.call('ExtendedContacts');assert read('mk_damage',4)==health and read('mk_pending_damage',4)==pending;duplicates+=1
     assert read('mk_action',2)[target]==(4 if lethal else 0)
     if lethal:assert read('mk_ending_done',2)[target]
     avr.append([f,owner,face,lethal]);print('hit',avr[-1],flush=True)
 # Carry releases at both world walls, retaining the native post-carry art.
 for owner in (0,1):
  target=1-owner
  for face in (0,1):
   reset(2,owner,face);write('mk_camera',[0 if face else 96]);write('mk_x',[(32 if face else 80) if i==owner else (4 if face else 108) for i in range(2)]);calls.call('CombatContacts')
   for t in range(15):
    calls.call('Simulation')
    if not num('mk_throw_owner'):break
   assert t<14 and read('mk_skill_step',2)[owner]==recoil_marker(2) and root(target)==(0 if face else 208*16),('Wall exit',owner,face,t,root(target));walls.append([owner,face,t+1])
   reset(2,owner,face);write('mk_camera',[0 if face else 96]);write('mk_x',[(32 if face else 80) if i==owner else (4 if face else 108) for i in range(2)]);write('position_fraction',[13 if i==target else 0 for i in range(2)]);calls.call('CombatContacts');origin=root(owner);calls.call('TorpedoCarryStep',{24:owner,22:target});assert root(owner)==origin and 0<=root(target)<=208*16 and not num('mk_throw_owner');fraction_walls.append([owner,face])
   for age in (1,5):
    reset(2,owner,face);write('mk_action_tick',[age if i==owner else 0 for i in range(2)]);sounds=[]
    for t in range(cases[2,False]['hold_fields']+45):
     write('mk_net_sound',[255,255]);calls.call('Simulation')
     if read('mk_net_sound',2)[owner]!=255:sounds.append(t)
    assert len(sounds)==1,('Repeated rush voice during carry',owner,face,age,sounds);sound_cases.append([owner,face,age,sounds])
   reset(2,owner,face);write('mk_camera',[0 if face else 96]);write('mk_x',[(32 if face else 80) if i==owner else (4 if face else 108) for i in range(2)]);write('mk_action_tick',[4 if i==owner else 0 for i in range(2)]);sounds=[]
   for t in range(60):
    write('mk_net_sound',[255,255]);calls.call('Simulation')
    if read('mk_net_sound',2)[owner]!=255:sounds.append(t)
   assert len(sounds)<=1,('Repeated early-wall recoil voice',owner,face,sounds);wall_sound_cases.append([owner,face,sounds])
   for action in (3,4,14):
    reset(2,owner,face);calls.call('CombatContacts');calls.call('Simulation');write('mk_action',[action if i==owner else 4 for i in range(2)]);write('mk_skill_step',[0 if i==owner else 10 for i in range(2)]);calls.call('TorpedoCarryStep',{24:owner,22:target});assert not num('mk_throw_owner') and read('mk_action',2)[owner]==action and read('mk_skill_tick',2)[target]==cases[2,False]['hold_fields'];interrupts.append([owner,face,action])
   for action in (3,4,14):
    reset(2,owner,face);calls.call('CombatContacts');calls.call('Simulation');write('mk_action',[12 if i==owner else action for i in range(2)]);write('mk_skill_step',[0 if i==owner else 1 if action==4 else 0 for i in range(2)]);tick=read('mk_skill_tick',2)[target];calls.call('TorpedoCarryStep',{24:owner,22:target});assert not num('mk_throw_owner') and read('mk_action',2)[target]==action and read('mk_skill_tick',2)[target]==tick and read('mk_skill_step',2)[owner]==recoil_marker(2);victim_interrupts.append([owner,face,action])
   for morph,reptile in ((True,False),(False,True)):
    reset(6,owner,face,morph=morph,reptile=reptile);calls.call('CombatContacts');assert num('mk_throw_owner')==owner+1;calls.call('Simulation');assert num('mk_throw_owner')==owner+1;special.append([owner,face,morph,reptile])
   for boss in (7,8):
    reset(2,owner,face);write('mk_roster',[4 if i==owner else boss for i in range(2)]);calls.call('CombatContacts');assert not num('mk_throw_owner') and read('mk_action',2)[target]==4 and not read('mk_skill_step',2)[target];bosses.append([owner,face,boss])
   reset(2,owner,face,True);write('mk_damage',b''.join((90 if i==target else 0).to_bytes(2,'little') for i in range(2)));write('damage_fraction',[60,60]);write('mk_round_wins',[1 if i==owner else 0 for i in range(2)]);calls.call('CombatContacts');assert num('mk_round_state')==0
   saw_terminal=False;landed=False
   for t in range(130):
    calls.call('Simulation')
    if read('mk_ending_done',2)[target] and read('mk_action',2)[owner]==12:saw_terminal=True;assert num('mk_round_state')==11
    if not read('mk_action',2)[owner]:landed=True
    if num('mk_round_state')==5:assert landed;break
   assert t<129 and saw_terminal;finish.append([owner,face,t+1])
 report.update(passed=True,avr_cases=avr,source_field_facings=fields*2,existing_pose_facings_preserved=preserved,existing_green_facings_preserved=green,corrected_field_replays=replays,wall_cases=walls,fractional_wall_cases=fraction_walls,carry_sound_cases=sound_cases,wall_sound_cases=wall_sound_cases,boss_fallback_cases=bosses,interruption_cases=interrupts,victim_interruption_cases=victim_interrupts,finish_wait_cases=finish,morph_reptile_cases=special,duplicate_contacts=duplicates,snapshot_bytes=209,native_motion_exact=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/('torpedo-hit-edges-checks.json' if QUICK else 'torpedo-hit-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
