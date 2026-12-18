"""Regression for the two unlockable bosses; Reptile has an opponent-only test."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'hidden-roster-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready')
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*32))
 def press(key,fields=6):
  api.command(f'SET_INPUT 0 {key} {fields}');api.frames(fields+3);api.command('CLEAR_INPUT 0');api.frames(4)
 assert num('mk_unlocked')==0
 for key in [32,16,64,64,256,128,32]:
  press(key);assert num('mk_front_state')==1,'Code A must not enter select'
 assert num('mk_unlocked')==1
 press(8);assert num('mk_front_state')==2
 run('mk_front_presented') # Selection input begins after the entrance effect.
 press(128);press(128);assert num('mk_fighter')==7,'Goro selection path'
 for f in (7,8):
  write('mk_fighter',[f,6]);press(256)
  run('mk_versus_ready');write('mk_game_mode',[1]);run('mk_presented');api.fight_ready(sym)
  write('mk_damage',[0,0,0,0])
  assert num('mk_roster')==f
  import numpy as np
  from PIL import Image
  bosses=json.loads((O/'bosses.json').read_text());bank=(O/'BOSSES.DAT').read_bytes()
  assert api.memory('SPIRAM',bosses['base'],len(bank))==bank,'Resident boss bank'
  for _ in range(4):run('mk_presented')
  import struct
  def check_sprite():
   address,x,y,width,height,ink=struct.unpack('<IhBBBB',read('draw_stamp',60)[40:50])
   packed=np.frombuffer(api.memory('SPIRAM',address,width//2*height),np.uint8).reshape(height,width//2)
   expected=np.stack((packed>>4,packed&15),axis=-1).reshape(height,width)
   if f==9:
    import re
    table=int(re.search(r'MK_REPTILE_MASKS (\d+)UL',(O/'boss_assets.h').read_text())[1])
    pid=int.from_bytes(read('mk_pose_shown',2),'little');facing=read('mk_shown',9)[5]
    mask=int.from_bytes(bank[table-bosses['base']+pid*4:table-bosses['base']+pid*4+4],'little')
    if mask:
     stride=(width+3)//4
     bits=np.frombuffer(bank[mask-bosses['base']:mask-bosses['base']+height*stride],np.uint8).reshape(height,stride)
     shades=np.stack([(bits>>shift)&3 for shift in (6,4,2,0)],axis=-1).reshape(height,stride*4)[:,:width]
     if facing:shades=shades[:,::-1]
     colors=np.array([0,13,9,14],np.uint8)[shades]
     expected=np.where(shades,colors,expected)
   if ink&1:expected=np.array([0,4,4,4,4,4,4,14,14,14,14,14,14,14,14,15],np.uint8)[expected]
   packed=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
   actual=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
   assert 0<=x and x+width<=160 and y+height<=128,(f,x,y,width,height)
   assert np.array_equal(actual[y:y+height,x:x+width][expected!=0],expected[expected!=0]),('boss pixels',f)
   return actual
  actual=check_sprite()
  pal=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
  colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
  Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/f'hidden-{f}.png')
  if f==9:assert pal[14]==56
  for key in (2,512,32,1024,16,128,64):
   press(key,12)
   for _ in range(20):run('mk_presented')
   assert num('mk_roster')==f and num('walk_error')==0
   assert num('mk_audio_underflows')==0 and num('walk_missed')==0,(f,key,num('mk_audio_underflows'),num('walk_missed'))
  if f==8:
   forms=[]
   for _ in range(7):press(3072);forms.append(num('mk_fighter'))
   assert forms==list(range(7)),forms
   press(3088);assert num('mk_morph')==0
   report['shang_morphs']=forms
  write('mk_x',[0,112]);write('mk_action',[0,0]);write('mk_stance',[0,0]);write('mk_projectile',[0,0]);write('previous',[0,0,0,0])
  press(32);press(128);press(2,12)
  # Shang's measured wind-up is 26 fields, longer than this input helper.
  if f==8:
   for _ in range(10):
    if num('mk_projectile'):break
    run('mk_presented')
  assert read('mk_projectile',2)[0]==(3 if f==9 else f+1),('bonus projectile',f,list(read('mk_projectile',2)))
  for _ in range(20):run('mk_presented')
  cycles=[]
  if '--profile' in sys.argv:
   api.command('PROFILE CLEAR');api.command('PROFILE ON')
  for n in range(40):
   if n%10==0:
    for player in range(2):api.command(f'SET_INPUT {player} {128 if n<20 else 64} 100')
   run('mk_presented');cycles.append(api.command('READ_REGS')['cycle'])
  for player in range(2):api.command(f'CLEAR_INPUT {player}')
  delta=[(b-a)&0xffffffff for a,b in zip(cycles,cycles[1:])]
  report.setdefault('drawing_updates_per_second',{})[str(f)]=28636360*len(delta)/sum(delta)
  if '--profile' in sys.argv:
   api.command('PROFILE OFF');samples=[]
   for address in range(0,32768,48):samples += [v for v in api.command(f'READ_PROFILE {address} {min(48,32768-address)}')['samples'] if v['hits']]
   import collections
   executable='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-addr2line.exe'
   decoded=subprocess.run([executable,'-f','-e',str(O/'MK.elf')],input=''.join(f"{v['pc']*2:x}\n" for v in samples),text=True,capture_output=True,check=True).stdout.splitlines()
   costs=collections.Counter()
   for i,v in enumerate(samples):costs[decoded[2*i]]+=v['cycles']
   report.setdefault('profiles',{})[str(f)]=costs.most_common(24)
   print('profile',f,report['drawing_updates_per_second'][str(f)],costs.most_common(16),flush=True)
  if f==9:
   recolor_cases=[]
   for frozen in (0,1):
    for facing in (0,1):
     write('mk_x',[16,96] if not facing else [96,16]);write('mk_camera',[48])
     write('mk_action',[14 if frozen else 0,0]);write('mk_stun',[120,0]);write('mk_stance',[0,0])
     write('mk_projectile',[0,0]);write('mk_blood_age',[0,0]);write('mk_damage',[0,0,0,0])
     for _ in range(4):run('mk_presented')
     assert read('mk_shown',9)[5]==facing and (num('mk_action')==14)==bool(frozen)
     check_sprite();recolor_cases.append([facing,frozen])
   report['reptile_recolor_cases']=recolor_cases
  write('mk_round_state',[2]);write('mk_round_winner',[0]);write('mk_round_tick',[0,0]);write('mk_damage',[0,0,100,0])
  for _ in range(4):run('mk_presented')
  assert num('mk_banner_shown')==17+f-7,('bonus winner text',f,num('mk_banner_shown'))
  assert api.memory('SRAM',guard,32)==bytes([165])*32,'hidden fighter stack guard'
  report['cases'].append(f);print('hidden fighter',f,flush=True)
  write('mk_match_done',[1]);run('mk_front_ready')
  assert num('mk_unlocked')==1 and num('mk_fighter')==f
  assert api.memory('SPIRAM',bosses['base'],64)!=(O/'BOSSES.DAT').read_bytes()[:64],'Menu music must be restored'
  write('mk_game_mode',[0]);write('mk_front_state',[2])
 if '--reptile-only' not in sys.argv:
  write('mk_game_mode',[1]);write('mk_fighter',[7,8]);write('mk_front_state',[4]);run('mk_versus_ready');run('mk_presented');api.fight_ready(sym)
  assert list(read('mk_roster',2))==[7,8]
  api.command('SET_INPUT 1 64 30')
  for _ in range(15):run('mk_presented')
  assert num('walk_missed')==0 and num('mk_audio_underflows')==0
  assert api.memory('SRAM',guard,32)==bytes([165])*32
  report['two_boss_match']=True
 report['stack_guard']=True
 report['passed']=True
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'hidden-roster-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

