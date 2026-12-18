from health_queue_reference import effective_damage
"""Execute measured sweep windows, chip, damage, proximity and normal regressions."""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
from avr_call_fixture import AvrCalls
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'sweep-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes();fixture=bytearray(rom);fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207]);size=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+size])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster();calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 def call(n,*args):return calls.call(n,{24-2*i:v for i,v in enumerate(args)})
 def reset(f,owner,facing,gap):
  call('GameNetworkState',1);write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_net_sound',[255,255])
  x=[0,0];x[owner]=72 if facing else 40;x[1-owner]=x[owner]+(-gap if facing else gap);write('mk_x',x);write('attack_facing',[facing if i==owner else 1-facing for i in range(2)])
 def contact(owner,age,guarded=False):
  write('mk_action',[6 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[age if i==owner else 0 for i in range(2)]);write('mk_hit_latched',[0,0]);write('mk_stance',[3 if i==1-owner and guarded else 0 for i in range(2)]);write('mk_net_sound',[255,255]);call('CombatContacts')
 rules=json.loads((O/'sweep-rules.json').read_text())['records'];windows=[];chains=[];proximity=[];normals=[]
 for f,rule in enumerate(rules):
  for owner in (0,1):
   for facing in (0,1):
    for age in (rule['start']-1,rule['start'],rule['start']+1):
     for gap in (rule['reach'],rule['reach']+1):
      for blocked in (False,True):
       reset(f,owner,facing,gap);contact(owner,age,blocked);hit=age==rule['start'] and gap==rule['reach'];target=1-owner
       assert effective_damage(read,target)==((3 if blocked else 13) if hit else 0),(f,owner,facing,age,gap,blocked,'damage')
       assert read('mk_net_sound',2)[target]==(136 if hit and blocked else 255)
       assert read('mk_skill_step',2)[target]==(4 if hit and not blocked else 0) and read('mk_launch_height',2)[target]==0,'sweep recovery mode'
       assert read('mk_action',2)[target]==(4 if hit and not blocked else 0)
       assert read('mk_x',2)[target]==((72-gap) if facing else (40+gap)),'sweep root shove'
       write('mk_net_sound',[255,255]);call('CombatContacts');assert read('mk_net_sound',2)==b'\xff\xff'
       windows.append([f,owner,facing,age,gap,blocked])
    for gap in (24,25):
     reset(f,owner,facing,gap);keys=(128 if facing else 64)|256;write('mk_net_keys',list(struct.pack('<HH',keys if owner==0 else 0,keys if owner==1 else 0)))
     call('Simulation');assert read('mk_action',2)[owner]==(2 if gap==24 else 6) and read('mk_strike_kind',2)[owner]==(9 if gap==24 else 5),(f,owner,facing,gap,'back kick proximity')
     proximity.append([f,owner,facing,gap])
   for blocked in (False,True):
    reset(f,owner,0,30)
    for n in range(1,9):
     write('mk_x',[40,70] if owner==0 else [70,40])
     contact(owner,rule['start'],blocked);damage=effective_damage(read,1-owner);expected=((400 if blocked else 1500)*n+60)//120;assert damage==expected,(f,owner,blocked,n,damage,expected)
     chains.append([f,owner,blocked,n,damage])
  print('sweep passed',f,flush=True)
 assets=json.loads((O/'assets.json').read_text())
 for f in range(7):
  for kind,action in enumerate((1,1,2,2,5,16,13 if f==0 else 7,7)):
   start,end,reach=assets['strike_windows'][f][kind];reset(f,0,0,min(24,reach));write('mk_action',[action,0]);write('mk_action_tick',[start,0]);write('mk_strike_kind',[kind,0]);call('CombatContacts');expected=(assets['strike_damage'][f][kind]*100+60)//120;assert effective_damage(read,1)==expected,(f,kind,'normal damage');normals.append([f,kind,expected])
 for owner in (0,1):
  for action,field,native in ((1,16,36),(2,11,30)): # measured: native-goro reference
   reset(1,owner,0,30);write('mk_roster',[7 if i==owner else 1 for i in range(2)]);write('mk_action',[action if i==owner else 0 for i in range(2)]);write('mk_action_tick',[field if i==owner else 0 for i in range(2)]);call('CombatContacts');assert effective_damage(read,1-owner)==(native*100+60)//120,('Goro damage',owner,action)
 report.update(passed=True,window_cases=windows,fractional_damage_chains=chains,proximity_cases=proximity,normal_damage_cases=normals,goro_native_damage=True,no_knee_flight_on_sweep=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'sweeps-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
