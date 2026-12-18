"""Check native torpedo recoil pixels, roots, airborne state and corrected replay."""
import hashlib,itertools,json,re,socket,struct,subprocess,time,zlib
from pathlib import Path
import numpy as np
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from install_torpedo_recoil import RETIRED,references
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'torpedo-opt/baseline';D=O/'torpedo-recoil-test';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());old=json.loads((B/'assets.json').read_text());art=json.loads((O/'native-torpedo-complete-art.json').read_text());ref=json.loads((O/'native-torpedo-reference.json').read_text());assert ref['source_sha256']==art['source_sha256']==EXPECTED
case=next(c for c in ref['cases'] if c['folder']==art['source_folder']);assert case['damage']==6
blob=(O/'MK.DAT').read_bytes();before=(B/'MK.DAT').read_bytes();layout=json.loads((O/'sweep-recovery-layout.json').read_text());entry=m['native_torpedo_recoil'];directory=m['packed_pose_directory']
assert {r['pose'] for r in entry['retired']}==set(RETIRED) and not set(RETIRED)&references(m)
assert (m['throw_directory'],m['movement_table'])==tuple(entry['legacy_directory'])==(945268,954764)
oldposes=old['poses']+old['combat_poses'];poses=m['poses']+m['combat_poses'];preserved=0
from pose_preservation import compare
canvas_facings=compare(B,O,exclude=RETIRED);preserved=sum(p['offset']+(p['width']+4)*p.get('height',84)<=len(before) for pid,p in enumerate(oldposes) if pid not in RETIRED)
for name in ('FRONT.DAT','WORLD.DAT','WORLD_FAST.DAT','PUNCH_EXTRA.DAT'):assert (O/name).read_bytes()==(B/name).read_bytes(),('Other asset changed',name)
from pose_preservation import compare_bosses;compare_bosses(B,O)
from audio_preservation import compare as compare_audio
assert compare_audio(B,O)==64
# Walk storage is byte-identical to the previous linked flash table.
bsym={p[-1]:int(p[0],16) for l in (B/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)};bbin=(B/'MK.bin').read_bytes();walk=m['walk_run_table'];a=walk['address'];assert blob[a:a+walk['bytes']]==bbin[bsym['mk_walk_runs']:bsym['mk_walk_runs']+walk['bytes']]
address,length,ko=struct.unpack_from('<IBB',blob,layout['descriptor_address']+(4*layout['recovery_modes']+8)*layout['descriptor_stride']);assert length==44 and ko==43
steps=[struct.unpack_from('<HBb',blob,address+t*4) for t in range(length)];source=case['trace'][case['contact']:case['ready']]
def world(row):return (row['x']+(row['camera']-65536 if row['camera']>=32768 else row['camera']))*65536+row['xf']
origin=world(source[0]);heights=[];roots=[]
for t,row in enumerate(source):
 yy=row['y']-(65536 if row['y']>=32768 else 0);height=max(0,((row['floor_y']-yy)*65536-row['yf'])*4//(7*65536));heights.append(height);roots.append((world(row)-origin)//8192)
 assert steps[t][1]==height and sum(s[2] for s in steps[:t+1])==roots[-1],('Native world trajectory',t)
assert max(heights)==38 and roots[-1]==-1032
for t,(pid,h,dx) in enumerate(art['steps']):
 a,w,x,height,y=struct.unpack_from('<IBbBb',blob,directory+pid*8)
 for face in (0,1):
  raw=np.frombuffer(blob[a+face*w*height//2:a+(face+1)*w*height//2],np.uint8).reshape(height,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(height,w);canvas=np.zeros((124,160),np.uint8);left=64+(48-w-x if face else x);canvas[36+y:36+y+height,left:left+w]=pixels
  assert hashlib.sha256(canvas.tobytes()).hexdigest()==art['field_pixel_sha256'][t][face],('Native torpedo display field',t,face)
# Entry is stationary in all legal-position source trials, and blocked contact
# never precedes field 11 in the observed startup.
for c in ref['cases']:assert world(c['trace'][c['active']])==world(c['trace'][c['active']-1])
assert min(c['contact']-c['active'] for c in ref['cases'] if c['damage']==6)==11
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
 def reset(owner,face,stance=2):
  calls.call('GameNetworkState',{24:1})
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],mk_camera=[48],damage_fraction=[60,60],oldmotion=[255,255],mk_fighter=[4,2] if owner==0 else [2,4],mk_roster=[4,2] if owner==0 else [2,4],mk_net_sound=[255,255]).items():write(n,v)
  write('mk_x',[(16 if face else 96) if i==owner else (0 if face else 112) for i in range(2)]);write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[11 if i==owner else 0 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)]);write('mk_stance',[stance if i!=owner else 0 for i in range(2)]);write('mk_net_keys',b''.join((1024+(32 if stance==3 else 0) if i!=owner else 0).to_bytes(2,'little') for i in range(2)))
 def root(owner):return (read('mk_x',2)[owner]+num('mk_camera'))*16+read('position_fraction',2)[owner]
 cases=[];replays=0
 for owner in (0,1):
  for face in (0,1):
   for stance in (2,3):
    reset(owner,face,stance);calls.call('CombatContacts');assert read('mk_skill_step',2)[owner]==128 and read('mk_hit_latched',2)[owner]==1
    start=root(owner)
    for t,(pid,height,dx) in enumerate(steps):
     write('mk_net_sound',[255,255]);calls.call('GameRollbackState',{24:0,22:0});calls.call('Simulation');correct=state();sound=read('mk_net_sound',2)
     calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==correct and read('mk_net_sound',2)==sound;replays+=1
     assert int.from_bytes(read('pose',4)[owner*2:owner*2+2],'little')==pid,('Recoil pose',owner,face,stance,t)
     assert read('mk_launch_height',2)[owner]==read('mk_jump_height',2)[owner]==height,('Recoil height',owner,face,stance,t)
     assert root(owner)==start+(-1 if face else 1)*roots[t],('Recoil movement',owner,face,stance,t,root(owner)-start,roots[t])
     assert read('mk_action',2)[owner]==(12 if t<43 else 0) and read('mk_stance',2)[owner]==(4 if height else 0),('Recoil recovery',t)
     assert sound==b'\xff\xff',('Unexpected recoil/landing sound',owner,face,t,list(sound))
    assert read('oldmotion',2)[owner]==255;cases.append([owner,face,stance]);print('recoil',owner,face,stance,flush=True)
 # Entry is stationary; preserve the existing contact window after field zero.
 startup=[]
 for owner in (0,1):
  for face in (0,1):
   reset(owner,face)
   for tick in range(10): # The native torpedo cannot connect before field 10.
    write('mk_action_tick',[tick if i==owner else 0 for i in range(2)]);calls.call('CombatContacts');assert read('mk_damage',4)==bytes(4) and not read('mk_hit_latched',2)[owner]
   write('mk_action_tick',[10 if i==owner else 0 for i in range(2)]);calls.call('CombatContacts');assert int.from_bytes(read('mk_damage',4)[(1-owner)*2:(2-owner)*2],'little')==1 and int.from_bytes(read('mk_pending_damage',4)[(1-owner)*2:(2-owner)*2],'little')==5;startup.append([owner,face])
 # Startup animation now follows the actual selected source display fields.
 reset(0,0);write('mk_action_tick',[0,0]);write('mk_stance',[0,0]);write('mk_net_keys',[0,0,0,0])
 startup_art=json.loads((O/'native-torpedo-miss-art.json').read_text()) if m.get('native_torpedo_miss') else art
 for t,pid in enumerate([s[0] for s in startup_art['steps'][:14]]):
  result=calls.call('SkillPose',{24:0})['regs'];assert result[24]+result[25]*256==pid,('Startup drawing order',t)
 integrated=[];interruptions=[];walls=[];kos=[];complete_startups=[]
 for owner in (0,1):
  target=1-owner
  for face in (0,1):
   for gap in (18,40,70):
    reset(owner,face);write('mk_action_tick',[0,0]);write('mk_x',[(96 if face else 8) if i==owner else (96-gap if face else 8+gap) for i in range(2)])
    for field in range(44):
     calls.call('Simulation')
     if read('mk_skill_step',2)[owner]==128:break
    assert read('mk_skill_step',2)[owner]==128,('Rush crossed through a grounded guard',owner,face,gap)
    assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==1 and int.from_bytes(read('mk_pending_damage',4)[target*2:target*2+2],'little')==5
    for _ in range(44):calls.call('Simulation')
    assert not read('mk_action',2)[owner] and not read('mk_launch_height',2)[owner]
    assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==5
    complete_startups.append([owner,face,gap,field])
   reset(owner,face);calls.call('Simulation')
   assert read('mk_skill_step',2)[owner]==128 and read('mk_skill_tick',2)[owner]==1 and read('mk_launch_height',2)[owner]==steps[0][1],('Same-field block entry',owner,face)
   assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==1 and int.from_bytes(read('mk_pending_damage',4)[target*2:target*2+2],'little')==5
   for _ in range(44):calls.call('Simulation')
   assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==5 and not read('mk_action',2)[owner]
   integrated.append([owner,face])
   # All incoming reactions must leave the special height driver immediately.
   for kind in ('punch','ice','spear','skull','throw'):
    reset(owner,face);calls.call('CombatContacts');write('mk_net_keys',bytes(4));write('mk_stance',[0,0])
    if kind!='throw':
     for _ in range(6):calls.call('SkillPose',{24:owner})
     assert read('mk_launch_height',2)[owner]==18
    write('mk_x',[64 if i==target else 80 for i in range(2)]);write('attack_facing',[0 if i==target else 1 for i in range(2)]);write('mk_hit_latched',[int(i==owner) for i in range(2)])
    if kind in ('ice','spear','skull'):
     write('mk_action',[0 if i==target else 12 for i in range(2)]);write('mk_projectile',[{'ice':3,'spear':7,'skull':9}[kind] if i==target else 0 for i in range(2)]);write('mk_projectile_age',[13,13]);write('mk_projectile_x',b''.join((92 if i==target else 0).to_bytes(2,'little') for i in range(2)))
    else:
     write('mk_action',[10 if kind=='throw' and i==target else 1 if i==target else 12 for i in range(2)])
     window=blob[m['contact_windows']['address']+2*30];write('mk_action_tick',[5 if kind=='throw' else window if i==target else 32 for i in range(2)])
    calls.call('CombatContacts')
    assert not calls.call('TorpedoRecoil',{24:owner})['regs'][24],('Hit retained recoil driver',kind,owner,face)
    expected={'punch':4,'ice':14,'spear':15,'skull':4,'throw':4}[kind]
    assert read('mk_action',2)[owner]==expected,('Wrong interrupt reaction',kind,list(read('mk_action',2)))
    if kind in ('ice','spear','throw'):assert not read('mk_launch_height',2)[owner]
    for _ in range(180):calls.call('Simulation')
    assert not read('mk_launch_height',2)[owner] and not read('mk_jump_height',2)[owner],('Stale recoil height',kind,owner,face)
    interruptions.append([owner,face,kind])
   # Morphed Shang uses the same recovery, including clipping at either wall.
   for morph in (False,True):
    reset(owner,face);calls.call('CombatContacts');write('mk_roster',[8 if morph and i==owner else 4 if i==owner else 2 for i in range(2)]);write('mk_morph',[int(morph and i==owner) for i in range(2)]);write('mk_camera',[96 if face else 0]);write('mk_x',[(112 if face else 0) if i==owner else (0 if face else 112) for i in range(2)])
    for _ in range(45):calls.call('Simulation')
    assert not read('mk_action',2)[owner] and not read('mk_launch_height',2)[owner] and 0<=read('mk_x',2)[owner]<=112
    walls.append([owner,face,morph])
   reset(owner,face);write('mk_damage',b''.join((99 if i==target else 0).to_bytes(2,'little') for i in range(2)));calls.call('Simulation')
   assert num('mk_round_state')==1 and num('mk_round_winner')==owner
   for t in range(1,44):
    calls.call('Simulation');assert num('mk_round_state')==1,('Victory cut off recoil',owner,face,t)
   assert not read('mk_action',2)[owner] and not read('mk_launch_height',2)[owner]
   for _ in range(80):
    calls.call('Simulation')
    if num('mk_round_state')==2:break
   assert num('mk_round_state')==2;kos.append([owner,face])
 report.update(passed=True,recoil_cases=cases,corrected_field_replays=replays,startup_gate_cases=startup,complete_startup_blocks=complete_startups,integrated_block_cases=integrated,interruptions=interruptions,wall_and_morph_cases=walls,round_ending_chip_cases=kos,source_display_fields=len(art['steps']),source_display_facings=2*len(art['steps']),recoil_fields=44,max_height=38,travel_q4=-1032,preserved_resident_canvases=preserved,retired_rush_snapshots=len(RETIRED),walk_lookup_bytes_preserved=walk['bytes'],snapshot_bytes=209,no_extra_landing_sound=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'torpedo-recoil-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
