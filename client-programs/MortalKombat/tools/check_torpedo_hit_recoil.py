from torpedo_health_reference import meter as expected_meter
"""Compare landed-torpedo recoil with native fields and corrected AVR simulation."""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
import numpy as np
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from pose_preservation import compare
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'torpedo-hit-recoil-opt/baseline';D=O/'torpedo-hit-recoil-test';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());art=json.loads((O/'native-torpedo-hit-recoil-art.json').read_text());entry=m['native_torpedo_hit_recoil'];layout=json.loads((O/'sweep-recovery-layout.json').read_text());blob=(O/'MK.DAT').read_bytes();before=(B/'MK.DAT').read_bytes();old=json.loads((B/'assets.json').read_text());assert art['source_sha256']==EXPECTED
preserved=compare(B,O);green=compare(B,O,green=True);assert (preserved,green)==(3634,484)
for name in ('FRONT.DAT','WORLD.DAT','WORLD_FAST.DAT','PUNCH_EXTRA.DAT'):assert (O/name).read_bytes()==(B/name).read_bytes(),name
from pose_preservation import compare_bosses;compare_bosses(B,O)
from audio_preservation import compare as compare_audio
assert compare_audio(B,O)==64
cases={};carry={};native_fields=0
for c in json.loads((O/'native-torpedo-hit-art.json').read_text())['cases']:carry[m['fighters'].index(c['fighter']),c['lethal']]=c
for c in art['cases']:
 f=m['fighters'].index(c['fighter']);lethal=c['lethal'];e=next(e for e in entry['tables'] if e['fighter']==f and e['lethal']==lethal);a,n,ko=struct.unpack_from('<IBB',blob,layout['descriptor_address']+(e['row']*11+8)*6);assert (a,n,ko)==(e['address'],len(c['steps']),len(c['steps'])-1) and e['marker']-121==e['row']
 assert [list(struct.unpack_from('<HBb',blob,a+t*4)) for t in range(n)]==c['steps']
 ref=json.loads((O/('native-torpedo-victim-lethal-reference.json' if lethal else 'native-torpedo-victim-reference.json')).read_text());source=next(q for q in ref['cases'] if q['folder']==c['source_folder']);trace=source['trace'];signed=lambda x:x-65536 if x>=32768 else x
 world=lambda q:(q['attacker_x']+signed(q['camera']))*65536+q['attacker_xf']
 assert len(c['steps'])==source['attacker_ready']-source['recoil']
 for t,(pid,height,dx) in enumerate(c['steps']):
  field=c['start']+t;q=trace[field];expected=max(0,((q['attacker_floor']-signed(q['attacker_y']))*65536-q['attacker_yf'])*4//(7*65536));assert height==expected and dx==(0 if not t else (world(q)-world(trace[field-1]))//8192)
  path=R/'build'/c['source_folder']/f'{field:06}.vdp';assert hashlib.sha256(path.read_bytes()).hexdigest()==next(q['vdp_sha256'] for q in source['frames'] if q['field']==field)
  address,w,x,h,y=struct.unpack_from('<IBbBb',blob,m['packed_pose_directory']+pid*8)
  for face in (0,1):
   raw=np.frombuffer(blob[address+face*w*h//2:address+(face+1)*w*h//2],np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w);canvas=np.zeros((124,160),np.uint8);left=64+(48-w-x if face else x);canvas[36+y:36+y+h,left:left+w]=pixels;assert hashlib.sha256(canvas.tobytes()).hexdigest()==c['field_pixel_sha256'][t][face],('Native recoil pixels',f,lethal,t,face)
  native_fields+=1
 assert c['steps'][0][2]==0 and sum(s[2] for s in c['steps'])==-1032
 cases[f,lethal]=c
# Existing eight rows retain their complete descriptors except the documented
# unused row-7 alias of the unchanged blocked trajectory.
old_layout=json.loads((B/'sweep-recovery-layout.json').read_text());old_rows=bytearray(before[old_layout['descriptor_address']:old_layout['descriptor_address']+8*11*6]);old_rows[(7*11+8)*6:(7*11+9)*6]=old_rows[(4*11+8)*6:(4*11+9)*6];assert blob[layout['descriptor_address']:layout['descriptor_address']+len(old_rows)]==old_rows
allowed=np.zeros(len(blob),bool)
for a,z in old['packed_free_spans']+[entry['retired_directory']]:allowed[a:z]=True
allowed[old['packed_pose_directory']:old['packed_pose_directory']+1817*8]=True
for e in entry['relocated']:allowed[e['old']:e['old']+e['bytes']]=True
for a in entry['header_patches']:assert before[a]==0 and 129<=blob[a]<=142;allowed[a]=True
from pose_preservation import allow_recovery_audio
allow_recovery_audio(allowed,m,before,blob)
from pose_preservation import allow_torpedo_partial
allow_torpedo_partial(allowed,m)
from pose_preservation import allow_sonya_moves
allow_sonya_moves(allowed,m)
assert len(blob)==len(before) and not np.any((np.frombuffer(blob,np.uint8)!=np.frombuffer(before,np.uint8))&~allowed),'Unaccounted resident byte change'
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
 def root(i):return (read('mk_x',2)[i]+num('mk_camera'))*16+read('position_fraction',2)[i]
 avr=[];replays=0;total_fields=0
 for f in range(7):
  for owner in (0,1):
   target=1-owner
   for face in (0,1):
    for lethal in (False,True):
     c=cases[f,lethal];held=carry[f,lethal];hold=held['hold_fields'];steps=c['steps'];marker=129+f*2+lethal
     reset(f,owner,face,lethal);calls.call('CombatContacts');assert num('mk_throw_owner')==owner+1
     origins=[root(i) for i in range(2)];travel=[0,0];health=read('mk_damage',4);calls.call('SkillPose',{24:owner});calls.call('SkillPose',{24:target})
     for field in range(1,hold+len(steps)):
      if field<=hold:
       dx,correction=held['carry_motion'][field-1];travel[owner]+=dx;travel[target]+=dx+correction
      if field>=hold:
       pid,height,dx=steps[field-hold];travel[owner]+=dx
       calls.call('GameRollbackState',{24:0,22:0});write('mk_net_sound',[255,255]);calls.call('Simulation');correct=state();sound=read('mk_net_sound',2);calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==correct and read('mk_net_sound',2)==sound;replays+=1
       actual=int.from_bytes(read('pose',4)[owner*2:owner*2+2],'little');assert actual==pid,('Attacker recoil drawing',f,owner,face,lethal,field-hold,actual,pid)
       assert read('mk_launch_height',2)[owner]==read('mk_jump_height',2)[owner]==height,('Attacker height',f,owner,face,lethal,field-hold)
       assert not num('mk_throw_owner') and read('mk_skill_step',2)[owner]==marker
       assert read('mk_action',2)[owner]==(0 if field==hold+len(steps)-1 else 12)
       assert sound==bytes([255,255]),('Unexpected recoil sound',f,owner,face,lethal,field,list(sound))
      else:calls.call('Simulation')
      for i in (owner,target):assert root(i)==origins[i]+(-1 if face else 1)*travel[i],('Paired world motion',f,owner,face,lethal,field,i,root(i)-origins[i],travel[i])
      assert int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')==expected_meter(f,lethal,field,hp=1 if lethal else 120) and not read('mk_launch_height',2)[target]
      total_fields+=1
     assert not read('mk_stance',2)[owner] and not read('mk_jump_height',2)[owner] and read('oldmotion',2)[owner]==255
     if not lethal:
      write('mk_net_keys',b''.join((128 if not face else 64).to_bytes(2,'little') if i==owner else bytes(2) for i in range(2)));calls.call('Simulation');assert not read('mk_action',2)[owner] and read('mk_motion',2)[owner] in (1,2)
     avr.append([f,owner,face,lethal,len(steps)]);print('native hit recoil',avr[-1],flush=True)
 report.update(passed=True,avr_cases=avr,native_fields=native_fields,native_field_facings=native_fields*2,corrected_field_replays=replays,integrated_fields=total_fields,existing_pose_facings_preserved=preserved,existing_green_facings_preserved=green,snapshot_bytes=209,blocked_curve_preserved=True,first_forward_step_supplied_by_carry=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'torpedo-hit-recoil-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
