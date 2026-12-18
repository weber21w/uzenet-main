"""Check partial-health source pixels, motion, health thresholds and rollback."""
import hashlib,json,socket,struct,subprocess,time,zlib,sys
from pathlib import Path
import numpy as np
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from pose_preservation import Canvases,compare,allow_torpedo_partial
from torpedo_health_reference import calendar,reference
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'torpedo-partial-opt/baseline';D=O/'torpedo-partial-test';D.mkdir(exist_ok=True)
SMOKE='--smoke' in sys.argv
m=json.loads((O/'assets.json').read_text());e=m['native_torpedo_partial'];blob=(O/'MK.DAT').read_bytes();old=json.loads((B/'assets.json').read_text());before=(B/'MK.DAT').read_bytes();layout=json.loads((O/'sweep-recovery-layout.json').read_text())
assert compare(B,O)==3668 and compare(B,O,green=True)==484
for name in ('FRONT.DAT','WORLD.DAT','WORLD_FAST.DAT','PUNCH_EXTRA.DAT'):assert (O/name).read_bytes()==(B/name).read_bytes(),name
from audio_preservation import compare as compare_audio
assert compare_audio(B,O)>=64
from pose_preservation import compare_bosses;compare_bosses(B,O)
allowed=np.zeros(len(blob),bool)
for a,z in old['packed_free_spans']:allowed[a:z]=True
allow_torpedo_partial(allowed,m)
from pose_preservation import allow_sonya_moves
allow_sonya_moves(allowed,m)
assert not np.any((np.frombuffer(blob,np.uint8)!=np.frombuffer(before,np.uint8))&~allowed),'Unaccounted asset change'
held=json.loads((O/'native-torpedo-hit-partial-art.json').read_text());back=json.loads((O/'native-torpedo-hit-recoil-partial-art.json').read_text());assert held['source_sha256']==back['source_sha256']==EXPECTED
held=held['cases'][0];back=back['cases'][0];back=dict(back,steps=e['recoil_steps'])
capture=json.loads((O/'native-torpedo-victim-partial-reference.json').read_text());assert capture['source_sha256']==EXPECTED
native=next(c for c in capture['cases'] if c['folder'])
assert (native['contact'],native['recoil'],native['terminal'],native['attacker_ready'])==(45,78,113,122)
for frame in native['frames']:assert hashlib.sha256((R/'build'/native['folder']/f"{frame['field']:06}.vdp").read_bytes()).hexdigest()==frame['vdp_sha256']
old_layout=json.loads((B/'sweep-recovery-layout.json').read_text());rows=bytearray(before[old_layout['descriptor_address']:old_layout['descriptor_address']+22*66])
for moved in e['relocated']:
 assert before[moved['old']:moved['old']+moved['bytes']]==blob[moved['new']:moved['new']+moved['bytes']]
 struct.pack_into('<I',rows,(8*11+8)*6,moved['new'])
assert blob[layout['descriptor_address']:layout['descriptor_address']+len(rows)]==rows,'Existing recovery descriptors changed'
# Verify binary timelines and both facing canvases against extracted VDP hashes.
def pixels(pid):
 a,w,x,h,y=struct.unpack_from('<IBbBb',blob,m['packed_pose_directory']+pid*8);result=[]
 for face in (0,1):
  raw=np.frombuffer(blob[a+face*w*h//2:a+(face+1)*w*h//2],np.uint8).reshape(h,w//2);c=np.zeros((124,160),np.uint8);left=64+(48-w-x if face else x);c[36+y:36+y+h,left:left+w]=np.stack((raw>>4,raw&15),-1).reshape(h,w);result.append(hashlib.sha256(c.tobytes()).hexdigest())
 return result
for i,p in enumerate(held['steps']):assert pixels(p)==held['field_pixel_sha256'][i]
for i,(p,h,dx) in enumerate(back['steps']):assert pixels(p)==back['field_pixel_sha256'][i]
a,n,ko=struct.unpack_from('<IBB',blob,layout['descriptor_address']+(22*11+10)*6);assert (a,n,ko)==(e['held_address'],69,68)
offset,marker,hold,runs=struct.unpack_from('<HBBB',blob,a);assert (marker,hold,runs)==(143,33,held['hold_runs'])
assert [list(struct.unpack_from('<Bb',blob,m['native_torpedo_hit']['motion']['address']+offset+t*2)) for t in range(hold)]==held['carry_motion']
assert [list(struct.unpack_from('<HBb',blob,e['recoil_address']+t*4)) for t in range(44)]==back['steps']
# The original independently sampled HP sweep has exactly this extra lethal
# trajectory group. Health is excluded from equality; actor PCs are included.
source={c['initial_hp']:c for c in reference['cases'] if c['fighter']=='sub-zero' and c['root']==582 and c['shot'] is None}
keys=('x','xf','y','yf','pose','pc','owner_x','owner_xf','owner_y','owner_yf','owner_pose','owner_pc','camera')
for hp in range(1,25):
 c=source[hp];ref=source[1 if hp<=8 else 12 if hp<=23 else 120]
 for t in range(77):assert all(c['trace'][c['contact']+t][k]==ref['trace'][ref['contact']+t][k] for k in keys),(hp,t)
normal=next(c for c in json.loads((O/'native-torpedo-hit-art.json').read_text())['cases'] if c['fighter']=='sub-zero' and not c['lethal']);low=next(c for c in json.loads((O/'native-torpedo-hit-art.json').read_text())['cases'] if c['fighter']=='sub-zero' and c['lethal'])
recoils={c['lethal']:c for c in json.loads((O/'native-torpedo-hit-recoil-art.json').read_text())['cases'] if c['fighter']=='sub-zero'}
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
 checked=[];replays=0;field_count=0
 for hp in ((8,9,23,24) if SMOKE else (*range(1,25),120)):
  for owner in (0,1):
   for face in (0,1):
    target=1-owner;lethal=hp<=23;variant=9<=hp<=23;c=held if variant else low if lethal else normal;b=back if variant else recoils[lethal];marker=143 if variant else 133+lethal
    reset(2,owner,face);initial=(120-hp)*100+60;write('mk_damage',b''.join((initial//120 if i==target else 0).to_bytes(2,'little') for i in range(2)));write('damage_fraction',[initial%120 if i==target else 60 for i in range(2)]);calls.call('CombatContacts');assert read('mk_skill_step',2)[target]==10+lethal+variant
    origins=[root(i) for i in range(2)];travel=[0,0];events=calendar(2,hp);hold=c['hold_fields'];end=max(len(c['steps']),hold+len(b['steps']))
    for field in range(end):
     if field:
      if field<=hold:
       dx,correction=c['carry_motion'][field-1];travel[owner]+=dx;travel[target]+=dx+correction
      if hold<=field<hold+len(b['steps']):travel[owner]+=b['steps'][field-hold][2]
      replay=hp in (8,9,23,24) and not SMOKE
      if replay:calls.call('GameRollbackState',{24:0,22:0})
      write('mk_net_sound',[255,255]);calls.call('Simulation')
      if replay:
       expected=state();sound=read('mk_net_sound',2);calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==expected and read('mk_net_sound',2)==sound;replays+=1
     else:
      calls.call('SkillPose',{24:owner});regs=calls.call('SkillPose',{24:target})['regs'];assert regs[24]+regs[25]*256==c['steps'][0]
     for i in (owner,target):assert root(i)==origins[i]+(-1 if face else 1)*travel[i],('Partial world root',hp,owner,face,field,i)
     if field and field<len(c['steps']):assert int.from_bytes(read('pose',4)[target*2:target*2+2],'little')==c['steps'][field],('Partial victim pose',hp,owner,face,field)
     if hold<=field<hold+len(b['steps']):
      pid,height,dx=b['steps'][field-hold];assert int.from_bytes(read('pose',4)[owner*2:owner*2+2],'little')==pid and read('mk_launch_height',2)[owner]==height,('Partial recoil',hp,owner,face,field)
      assert not num('mk_throw_owner') and read('mk_skill_step',2)[owner]==marker
     debits=sum(t<=field for t in events);value=min(100,(initial+debits*100)//120);assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==value
     assert bool(num('mk_round_state'))==(lethal and field>=events[-1]);field_count+=1
    assert not read('mk_action',2)[owner]
    checked.append([hp,owner,face,end]);print('partial health',checked[-1],flush=True)
 edges=[]
 if not SMOKE:
  for owner in (0,1):
   target=1-owner
   for face in (0,1):
    for context in ('wall','owner-hit'):
     reset(2,owner,face);write('mk_damage',b''.join((90 if i==target else 0).to_bytes(2,'little') for i in range(2)));write('damage_fraction',[60,60])
     if context=='wall':
      write('mk_camera',[0 if face else 96]);write('mk_x',[(32 if face else 80) if i==owner else (4 if face else 108) for i in range(2)])
     calls.call('CombatContacts');assert read('mk_skill_step',2)[target]==12
     calls.call('SkillPose',{24:owner});calls.call('SkillPose',{24:target})
     for field in range(1,31):
      if field==2 and context=='owner-hit':
       write('mk_action',[14 if i==owner else 4 for i in range(2)]);write('mk_stun',[60 if i==owner else read('mk_stun',2)[target] for i in range(2)])
      calls.call('Simulation')
      if field==(1 if context=='wall' else 2):
       assert not num('mk_throw_owner') and int.from_bytes(read('pose',4)[target*2:target*2+2],'little')==held['steps'][hold],('Partial release pose',owner,face,context)
       if context=='wall':assert read('mk_skill_step',2)[owner]==143
     assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==100 and not num('mk_throw_owner'),('Partial damage stopped after release',owner,face,context)
     edges.append([owner,face,context])
 report.update(passed=True,edge_cases=edges,avr_cases=checked,corrected_field_replays=replays,integrated_fields=field_count,source_hp_groups=[list(range(1,9)),list(range(9,24)),[24,120]],native_field_facings=(69+44)*2,snapshot_bytes=209,preserved_pose_facings=3668,preserved_green_facings=484,asset_changes_accounted_for=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/('torpedo-partial-smoke-checks.json' if SMOKE else 'torpedo-partial-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
