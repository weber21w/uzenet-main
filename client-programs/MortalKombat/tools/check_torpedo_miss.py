"""Verify native miss assets/motion, complete recovery and corrected simulation."""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
import numpy as np
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'torpedo-flight-opt/baseline';D=O/'torpedo-miss-test';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());old=json.loads((B/'assets.json').read_text());art=json.loads((O/'native-torpedo-miss-art.json').read_text());ref=json.loads((O/'native-torpedo-miss-reference.json').read_text());assert ref['source_sha256']==art['source_sha256']==EXPECTED
entry=m['native_torpedo_miss'];blob=(O/'MK.DAT').read_bytes();before=(B/'MK.DAT').read_bytes();poses=m['poses']+m['combat_poses'];oldposes=old['poses']+old['combat_poses'];directory=m['packed_pose_directory']
from pose_preservation import compare,allow_compaction
assert compare(B,O)==len(oldposes)*2
for name in ('FRONT.DAT','WORLD.DAT','WORLD_FAST.DAT','PUNCH_EXTRA.DAT'):assert (O/name).read_bytes()==(B/name).read_bytes(),('Other asset changed',name)
from pose_preservation import compare_bosses;compare_bosses(B,O)
from audio_preservation import compare as compare_audio
assert compare_audio(B,O)==64
allowed=np.zeros(len(blob),bool)
for a,z in old['packed_free_spans']:allowed[a:z]=True
for a,n in ((old['packed_pose_directory'],8*len(oldposes)),(old['walk_run_table']['address'],old['walk_run_table']['bytes'])):allowed[a:a+n]=True
allow_compaction(allowed,m)
from pose_preservation import allow_recovery_audio
allow_recovery_audio(allowed,m,before,blob)
from pose_preservation import allow_torpedo_partial
allow_torpedo_partial(allowed,m)
from pose_preservation import allow_sonya_moves
allow_sonya_moves(allowed,m)
assert len(blob)==len(before) and not np.any((np.frombuffer(blob,np.uint8)!=np.frombuffer(before,np.uint8))&~allowed),'Unaccounted asset change'
a=old['walk_run_table']['address'];n=old['walk_run_table']['bytes'];z=m['walk_run_table']['address'];assert blob[z:z+n]==before[a:a+n]
case=next(c for c in ref['cases'] if c['folder']==art['source_folder']);active=case['active'];ready=case['ready'];assert ready-active==44
for c in ref['cases']:assert c['damage']==0 and all(row['attacker_health']==120 for row in c['trace'])
def world(row):return (row['x']+(row['camera']-65536 if row['camera']>=32768 else row['camera']))*65536+row['xf']
source=case['trace'][active:ready];origin=world(source[0]);roots=[(world(row)-origin)//8192 for row in source];assert roots[-1]==2244
steps=[struct.unpack_from('<Hb',blob,entry['address']+t*3) for t in range(44)]
for t,((pid,dx),(expected,height,expected_dx)) in enumerate(zip(steps,art['steps'])):
 assert (pid,dx)==(expected,expected_dx) and height==0 and sum(row[1] for row in steps[:t+1])==roots[t]
 path=R/'build'/case['folder']/f'{active+t:06}.vdp';assert hashlib.sha256(path.read_bytes()).hexdigest()==case['frames'][t+1]['vdp_sha256']
 a,w,x,h,y=struct.unpack_from('<IBbBb',blob,directory+pid*8)
 for face in (0,1):
  raw=np.frombuffer(blob[a+face*w*h//2:a+(face+1)*w*h//2],np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w);canvas=np.zeros((124,160),np.uint8);left=64+(48-w-x if face else x);canvas[36+y:36+y+h,left:left+w]=pixels
  assert hashlib.sha256(canvas.tobytes()).hexdigest()==art['field_pixel_sha256'][t][face],('Native pixels',t,face)
assert all(dx==0 for pid,dx in steps[37:]) and len(steps[37:])==7
for pid,dx in steps[13:42]:
 p=poses[pid];assert p['height']==16 and p['y_offset']==39 and p['x_offset']==-12,'Camera motion leaked into the flight canvas'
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
 cases=[];replays=0;walls=[];windows=[];hits=[];turns=[]
 def reset(owner,face,morph=False):
  calls.call('GameNetworkState',{24:1})
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],mk_camera=[48],damage_fraction=[60,60],oldmotion=[255,255],mk_fighter=[4 if i==owner else 2 for i in range(2)],mk_roster=[8 if morph and i==owner else 4 if i==owner else 2 for i in range(2)],mk_morph=[int(morph and i==owner) for i in range(2)],mk_net_sound=[255,255],mk_net_keys=bytes(4)).items():write(n,v)
  write('mk_x',[(96 if face else 8) if i==owner else (0 if face else 112) for i in range(2)]);write('mk_action',[12 if i==owner else 4 for i in range(2)]);write('mk_skill_step',[0 if i==owner else 1 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)])
 def root(owner):return (read('mk_x',2)[owner]+num('mk_camera'))*16+read('position_fraction',2)[owner]
 for owner in (0,1):
  target=1-owner
  for face in (0,1):
   for morph in (False,True):
    reset(owner,face,morph);start=root(owner);sounds=[]
    for t,(pid,dx) in enumerate(steps):
     write('mk_net_sound',[255,255]);calls.call('GameRollbackState',{24:0,22:0});calls.call('Simulation');correct=state();sound=read('mk_net_sound',2)
     calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==correct and read('mk_net_sound',2)==sound;replays+=1
     assert int.from_bytes(read('pose',4)[owner*2:owner*2+2],'little')==pid,('Miss drawing',owner,face,morph,t,int.from_bytes(read('pose',4)[owner*2:owner*2+2],'little'),pid,list(read('mk_action',2)),list(read('mk_skill_step',2)),list(read('mk_skill_tick',2)),list(read('mk_action_tick',2)),list(read('mk_hit_latched',2)))
     assert root(owner)==start+(-1 if face else 1)*roots[t],('Miss world motion',owner,face,morph,t,root(owner)-start,roots[t])
     assert read('mk_action',2)[owner]==(12 if t<43 else 0) and read('mk_action_tick',2)[owner]==t+1
     assert not read('mk_launch_height',2)[owner] and not read('mk_jump_height',2)[owner] and not read('mk_stance',2)[owner]
     assert not read('mk_hit_latched',2)[owner] and read('mk_damage',4)==bytes(4)
     if sound[owner]!=255:sounds.append(t)
    assert sounds==[5] and read('oldmotion',2)[owner]==255,('Miss sounds/control release',sounds)
    write('mk_net_keys',b''.join((128 if face else 64 if i==owner else 0).to_bytes(2,'little') if i==owner else bytes(2) for i in range(2)));calls.call('Simulation');assert read('mk_motion',2)[owner] in (1,2) and not read('mk_action',2)[owner],'Recovery did not accept the next walking input'
    cases.append([owner,face,morph]);print('miss',cases[-1],flush=True)
    reset(owner,face,morph);write('mk_camera',[0 if face else 96]);write('mk_x',[(0 if face else 112) if i==owner else (112 if face else 0) for i in range(2)]);wall=root(owner)
    for _ in range(44):calls.call('Simulation')
    assert root(owner)==wall and not read('mk_action',2)[owner] and not read('mk_launch_height',2)[owner];walls.append([owner,face,morph])
   # Collision stops with the captured flight loop, before upright recovery.
   for opponent_right in (False,True):
    reset(owner,face)
    for _ in range(42):calls.call('SkillPose',{24:owner})
    write('mk_x',[56 if i==owner else 96 if opponent_right else 16 for i in range(2)])
    for _ in range(2):
     calls.call('SkillPose',{24:owner});assert read('flip',2)[owner]==opponent_right,('Upright return faced away',owner,face,opponent_right)
    assert not read('mk_action',2)[owner];turns.append([owner,face,opponent_right])
   for stance in (0,2,3):
    for age in range(36,44):
     reset(owner,face);write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('mk_stance',[stance if i==target else 0 for i in range(2)]);write('mk_jump_height',[0,0]);write('mk_x',[(60 if face else 40) if i==owner else (40 if face else 60) for i in range(2)]);write('mk_action_tick',[age if i==owner else 0 for i in range(2)]);calls.call('CombatContacts')
     assert bool(read('mk_hit_latched',2)[owner])==(age==36) and (read('mk_damage',4)!=bytes(4))==(age==36),('Late contact',owner,face,stance,age)
     windows.append([owner,face,stance,age])
   # A native landed hit enters paired carry at every tested contact age.
   for age in (10,20,30):
    reset(owner,face)
    for _ in range(age):calls.call('SkillPose',{24:owner})
    write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('mk_jump_height',[0,0]);write('mk_x',[(60 if face else 40) if i==owner else (40 if face else 60) for i in range(2)]);calls.call('CombatContacts');assert read('mk_hit_latched',2)[owner] and int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==1
    assert num('mk_throw_owner')==owner+1 and read('mk_skill_step',2)[target]==10
    result=calls.call('SkillPose',{24:owner})['regs'];assert result[24]+256*result[25]==m['native_torpedo_hit']['carry_pose']
    hits.append([owner,face,age])
 report.update(passed=True,source_trials=len(ref['cases']),source_display_facings=88,miss_fields=44,forward_q4=2244,upright_recovery_fields=7,miss_cases=cases,corrected_field_replays=replays,wall_and_morph_cases=walls,contact_window_cases=windows,hit_carry_entry_cases=hits,upright_facing_cases=turns,existing_canvases_preserved=len(oldposes),walk_lookup_bytes_preserved=576,snapshot_bytes=209,no_camera_bob_baked_into_flight=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'torpedo-miss-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
