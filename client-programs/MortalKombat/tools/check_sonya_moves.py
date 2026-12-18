"""Replay Sonya's square wave and leg grab against their native trials."""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
import numpy as np
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from health_queue_reference import effective_damage
from pose_preservation import compare
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'damage-queues-opt/baseline';D=O/'sonya-moves-test';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());old=json.loads((B/'assets.json').read_text());art=json.loads((O/'native-sonya-moves-art.json').read_text());assert art['source_sha256']==EXPECTED
entry=m['native_sonya_moves'];blob=(O/'MK.DAT').read_bytes();before=(B/'MK.DAT').read_bytes();poses=m['poses']+m['combat_poses'];count=len(old['poses']+old['combat_poses']);assert count==1838
# Storage: every earlier drawing and every unrelated byte survives.
preserved=compare(B,O);green=compare(B,O,green=True);assert preserved==count*2
allowed=np.zeros(len(blob),bool)
for a,z in old['packed_free_spans']+entry['released']+[entry['old_directory']]:allowed[a:z]=True
from install_sonya_moves import prove_retired
prove_retired(old,before)  # Nothing used the released spans before this change.
assert len(blob)==len(before) and not np.any((np.frombuffer(blob,np.uint8)!=np.frombuffer(before,np.uint8))&~allowed),'Unaccounted asset change'
steps=[struct.unpack_from('<HbB',blob,entry['wave']['address']+4*i) for i in range(106)]
assert [[p,h,d] for p,d,h in steps]==art['wave_miss']+art['wave_recoil']
prepared=json.loads((O/'native-sonya-wave-art-prepared.json').read_text());directory=m['packed_pose_directory'];pixels=0
def canvas(data,a,w,x,h,y,face):
 raw=np.frombuffer(data[a+face*w*h//2:a+(face+1)*w*h//2],np.uint8).reshape(h,w//2);c=np.zeros((124,176),np.uint8);left=64+(48-w-x if face else x);c[36+y:36+y+h,left:left+w]=np.stack((raw>>4,raw&15),-1).reshape(h,w);return c
for t in range(61):
 for face in (0,1):
  c=canvas(blob,*struct.unpack_from('<IBbBb',blob,directory+steps[t][0]*8),face)[:,:160 if not face else 176]
  assert hashlib.sha256((c if not face else c[:,:160]).tobytes()).hexdigest()==prepared['field_pixel_sha256'][t][face],('Native wave pixels',t,face);pixels+=1
pack=(O/'FATAL_PACK.DAT').read_bytes();source=(O/'FATAL.DAT');sizes=json.loads((O/'throw-victim-pack.json').read_text());victim_drawings=0
for g in art['grabs']:
 v=g['victim'];rows=[struct.unpack_from('<HbBB',blob,entry['grab']['address']+(v*128+i)*5) for i in range(128)];assert [list(r) for r in rows]==g['rows']
 at=(21+v)*69632;record=pack[at:at+69632];used=sizes['record_bytes'][21+v]
 with source.open('rb') as f:f.seek(sizes['fatality_base_bytes']+at);assert f.read(used)==record[:used],'Ordinary throw record changed'
 for age in range(128):
  d=struct.unpack_from('<IBbBb',record,208+struct.unpack_from('<H',record,69376+age*2)[0]*8);p=g['poses'][g['sequence'][age]]
  assert d[1:]==(p['width'],p['x_offset'],p['height'],p['y_offset']) and record[d[0]:d[0]+(d[1]+4)*d[3]]==bytes.fromhex(p['payload']);victim_drawings+=1
wave=json.loads((O/'native-sonya-wave-reference.json').read_text());leg=json.loads((O/'native-sonya-leggrab-reference.json').read_text());assert wave['source_sha256']==leg['source_sha256']==EXPECTED
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)};rom=(O/'MORTALK1.UZE').read_bytes();binary=(O/'MK.bin').read_bytes();fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207]);size=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+size])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=100\n')
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
# Physical pad: Y high punch, A low kick, L block.
UP,DOWN,LEFT,RIGHT,PUNCH,KICK,BLOCK=16,32,64,128,2,256,1024
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def word(n,i):return int.from_bytes(read(n,4)[i*2:i*2+2],'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'));run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster();calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 ranges=[(int.from_bytes(binary[sym['net_state']+j*3:sym['net_state']+j*3+2],'little')&4095,binary[sym['net_state']+j*3+2]) for j in range(binary[sym['net_state_count']])];assert sum(n for a,n in ranges)==209
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
 def reset(owner,face,victim=2,gap=40,damage=0,wins=0,morph=False,camera=48):
  calls.call('GameNetworkState',{24:1});t=1-owner;x=76 if face else 36
  pair=lambda a,b:[a if i==owner else b for i in range(2)]
  for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],mk_camera=[camera],damage_fraction=[60,60],oldmotion=[255,255],mk_fighter=pair(3,victim),mk_roster=pair(8 if morph else 3,victim),mk_morph=pair(int(morph),0),mk_net_sound=[255,255],mk_net_keys=bytes(4),mk_x=pair(x,x-gap if face else x+gap),mk_round_state=[0],mk_round_wins=pair(wins,0)).items():write(n,v)
  write('mk_damage',b''.join(v.to_bytes(2,'little') for v in pair(0,damage)))
 def keys(owner,mine,theirs=0):write('mk_net_keys',b''.join(v.to_bytes(2,'little') for v in ((mine,theirs) if owner==0 else (theirs,mine))))
 replays=0
 def field(replay=False):
  global replays
  if not replay:calls.call('Simulation');return
  write('mk_net_sound',[255,255]);calls.call('GameRollbackState',{24:0,22:0});calls.call('Simulation');good=state();sound=read('mk_net_sound',2)
  calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation');assert state()==good and read('mk_net_sound',2)==sound,'Corrected replay';replays+=1
 def root(i):return (read('mk_x',2)[i]+num('mk_camera'))*16+read('position_fraction',2)[i]
 # Complete miss, both players, facings and a morphed Shang Tsung.
 misses=[]
 for owner in (0,1):
  for face in (0,1):
   for morph in (False,True):
    reset(owner,face,gap=40,morph=morph,camera=96 if face else 0);write('mk_x',[(108 if face else 4) if i==owner else (60 if face else 52) for i in range(2)]);write('mk_action',[12 if i==owner else 0 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)])
    at=root(owner);travel=0
    for t,(pid,dx,h) in enumerate(steps[:61]):
     field(morph is False);travel+=dx
     assert word('pose',owner)==pid and read('mk_jump_height',2)[owner]==(h if t<60 else 0),('Miss field',owner,face,t,word('pose',owner),pid,read('mk_jump_height',2)[owner],h)
     assert root(owner)==at+(-travel if face else travel),('Miss travel',owner,face,t,root(owner)-at,travel)
     assert read('mk_action',2)[owner]==(12 if t<60 else 0)
    assert not num('mk_damage',4) and not num('mk_hits',4);misses.append([owner,face,morph])
 print('wave misses',len(misses),flush=True)
 # Native input scripts. The start gap includes the 18 source pixels that native
 # walking inertia closes before the move begins, so the move itself is compared.
 forward=[];contacts=[];native_hits=0
 for owner in (0,1):
  for c in wave['cases']:
   if c['initial_hp']!=120:continue
   face=c['facing'];reset(owner,face,gap=(c['gap']-18)//2);t=1-owner;ahead,back=(LEFT,RIGHT) if face else (RIGHT,LEFT);active=contact=None;log=[]
   for f in range(150):
    local=f-c['phase'];k=ahead if 12<=local<17 else back if 18<=local<28 else 0
    if 24<=local<28:k|=PUNCH
    j=c['target_jump'];keys(owner,k,UP if j is not None and j<=local<j+3 else 0);field()
    if active is None and read('mk_action',2)[owner]==12:active=f
    if contact is None and word('mk_hits',owner):contact=f;height=read('mk_launch_height',2)[t]
    assert not any(read('mk_blood_age',2)),'Native wave draws no blood'
    log.append((read('mk_action',2)[owner],read('mk_action',2)[t]))
    if contact is not None and f>contact+60:break
   assert active is not None,('Wave command',owner,face,c['phase'])
   assert (contact is not None)==(c['contact'] is not None),('Wave outcome',owner,face,c['phase'],c['gap'],c['target_jump'],contact,c['contact'])
   if contact is None:assert not effective_damage(read,t);continue
   native_hits+=1;total=effective_damage(read,t);assert total==(21*100+60)//120,('Wave damage',total)
   ready=next(i for i in range(contact,len(log)) if log[i][0]==0)-contact
   contacts.append([owner,face,c['phase'],c['gap'],c['target_jump'],contact-active,c['contact']-c['active'],ready,c['ready']-c['contact'],next(i for i in range(contact,len(log)) if log[i][1]==0)-contact,next(i for i in range(c['contact']+10,150) if c['trace'][i]['target_action']==0x303)-c['contact']])
 late=[a[5]-a[6] for a in contacts];print('wave contacts',len(contacts),'timing error',min(late),max(late),'ready error',sorted({a[7]-a[8] for a in contacts}),'victim error',sorted({a[9]-a[10] for a in contacts}),flush=True)
 report['wave_contacts']=contacts
 legs=[];outcomes=0
 for owner in (0,1):
  for c in leg['cases']:
   if c['initial_hp']!=120 or (c['mode']=='jump' and c['facing']):continue
   face=c['facing'];reset(owner,face,gap=c['gap']//2);t=1-owner;active=drain=ready=free=None
   for f in range(150):
    k=DOWN|PUNCH|KICK if 12+c['phase']<=f<15+c['phase'] else 0;j=UP if c['mode']=='jump' and 6+c['phase']<=f<9+c['phase'] else BLOCK if c['mode']=='block' else 0
    keys(owner,k,j);field(c['phase']==0 and c['gap']==80)
    a=read('mk_action',2)
    if active is None and a[owner]==13:active=f
    if drain is None and word('mk_damage',t):drain=f
    if active is not None and f>active and ready is None and a[owner]==0:ready=f
    if drain is not None and free is None and a[t]==0:free=f
    if free is not None:break
   assert active is not None and (drain is not None)==(c['contact'] is not None),('Leg outcome',owner,face,c['phase'],c['gap'],c['mode'],active,drain,c['contact'])
   outcomes+=1
   if drain is None:
    assert not effective_damage(read,t);assert abs(ready-active-(c['ready']-c['active']))<=4,('Leg miss recovery',ready-active,c['ready']-c['active']);continue
   assert effective_damage(read,t)==25,('Leg damage',effective_damage(read,t))
   legs.append([owner,face,c['phase'],c['gap'],c['mode'],drain-active,c['contact']-c['active'],ready-active,c['ready']-c['active']])
 print('leg grabs',len(legs),'drain error',sorted({a[5]-a[6] for a in legs}),'ready error',sorted({a[7]-a[8] for a in legs}),flush=True);report['leg_grabs']=legs
 # Every victim follows its own native path; lethal grabs finish lying down.
 paths=[];kos=[]
 for victim in range(7):
  g=art['grabs'][victim]
  for owner,face in ((0,0),(1,1)):
   reset(owner,face,victim=victim,gap=28);t=1-owner;write('mk_action',[13 if i==owner else 0 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)])
   for f in range(8+g['free']):
    field();age=f-8
    if age<0:continue
    row=g['rows'][age];assert num('throw_fighter')==7+victim
    if age<g['recovery']:assert word('pose',owner)==row[0],('Grab attacker',victim,age)
    assert read('mk_launch_height',2)[t]==row[2],('Grab height',victim,age)
    want=(76 if face else 36)+(-row[1] if face else row[1]);got=read('mk_x',2)[t]+num('mk_camera')-48;assert got==max(-48,min(160,want)) or read('mk_x',2)[t] in (0,112),('Grab gap',victim,age,got,want)
   field();assert read('mk_action',2)[t]==0 and effective_damage(read,t)==25;paths.append([victim,owner,face])
   for wins in (0,1):
    reset(owner,face,victim=victim,gap=28,damage=90,wins=wins);write('mk_action',[13 if i==owner else 0 for i in range(2)]);write('attack_facing',[face if i==owner else 1-face for i in range(2)]);states=[]
    for f in range(8+96+8):
     field(f%9==0);states.append(num('mk_round_state'))
     if 8<=f<8+95:assert read('mk_action',2)[t]==17 and read('mk_launch_height',2)[t]==g['rows'][f-8][2],('Lethal flight cut short',victim,f,states[-1])
    assert num('mk_round_winner')==owner and states[-1] in ((5,) if wins else (1,2)),('Lethal outcome',states[-1]);kos.append([victim,owner,wins])
 print('paths',len(paths),'lethal',len(kos),flush=True)
 assert max(map(abs,late))<=3 and native_hits==2*sum(c['contact'] is not None and c['initial_hp']==120 for c in wave['cases'])
 report.update(passed=True,preserved_canvases=preserved,preserved_green_canvases=green,wave_source_field_facings=pixels,victim_drawing_fields=victim_drawings,miss_cases=misses,wave_trials=2*sum(c['initial_hp']==120 for c in wave['cases']),leg_trials=outcomes,victim_paths=paths,lethal_grabs=kos,corrected_field_replays=replays,snapshot_bytes=209)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'sonya-moves-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v if not isinstance(v,list) else len(v) for k,v in report.items()},indent=2))
