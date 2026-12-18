"""Verify slide timelines against source world motion and unmodified AVR routines."""
import hashlib,json,socket,subprocess,time,struct,zlib,re
from pathlib import Path
import numpy as np
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'slide-recovery-test';RUN.mkdir(exist_ok=True)
assets=json.loads((O/'assets.json').read_text());art=json.loads((O/'native-slide-recovery-art.json').read_text());blob=(O/'MK.DAT').read_bytes()
old=json.loads((O/'special-timing-opt/baseline/assets.json').read_text())
windows=[old['strike_windows'][f]+old['close_windows'][f] for f in range(7)]
base=O/'special-timing-opt/baseline';old_symbols={p[-1]:int(p[0],16) for l in (base/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
old_binary=(base/'MK.bin').read_bytes();old_window_bytes=b''.join(old_binary[old_symbols['mk_strike_windows']+f*24:old_symbols['mk_strike_windows']+(f+1)*24]+old_binary[old_symbols['mk_close_windows']+f*6:old_symbols['mk_close_windows']+(f+1)*6] for f in range(7))
assert old_window_bytes==bytes(v for fighter in windows for row in fighter for v in row)
from check_slide_storage import verify
storage=verify(O)
a=assets['contact_windows']['address'];raw=bytes(v for fighter in windows for row in fighter for v in row)
assert blob[a:a+len(raw)]==raw,'Ordinary strike windows changed'
layout=json.loads((O/'sweep-recovery-layout.json').read_text());directory=layout['descriptor_address'];poses=assets['packed_pose_directory']
reference=json.loads((O/'native-slide-recovery-reference.json').read_text())
blocked=json.loads((O/'native-slide-block-reference.json').read_text())
assert art['source_sha256']==reference['source_sha256']==blocked['source_sha256']==EXPECTED
fields=0;expected={}
for case in art['cases']:
 f=assets['fighters'].index(case['fighter']);mode=case['mode']
 source=next(c for c in (blocked if mode==7 else reference)['cases'] if c['fighter']==case['fighter'] and c['facing']==c['phase']==0 and c['lethal']==(mode==5))
 trace=source['trace'];attacker=mode>=6;contact=source['contact'];end=case['ready'];world=[];heights=[]
 for t in range(contact,end):
  row=trace[t]
  if attacker:
   memory=(R/'build'/source['folder']/f'{t:06}.wram').read_bytes()
   x,xf,y,yf=struct.unpack_from('<4H',memory,0xcc48);floor=struct.unpack_from('<H',memory,0xcbfe)[0]
  else:x,xf,y,yf,floor=(row[k] for k in ('x','xf','y','yf','floor_y'))
  camera=row['camera']-(65536 if row['camera']>=32768 else 0);world.append((x+camera)*65536+xf)
  if y>=32768:y-=65536
  heights.append(max(0,((floor-y)*65536-yf)*4//(7*65536)))
 motion=[0]+[(world[t]-world[t-1])//8192*(-1 if attacker else 1) for t in range(1,len(world))]
 address,length,ko=struct.unpack_from('<IBB',blob,directory+(f*layout['recovery_modes']+mode)*layout['descriptor_stride'])
 assert length==len(world) and ko==case['ko']
 steps=[]
 for t in range(length):
  code,dx=struct.unpack_from('<Hb',blob,address+t*3);pid=code&2047;height=code>>11
  assert height==heights[t] and dx==motion[t],('Source world trajectory',f,mode,t,height,heights[t],dx,motion[t])
  image,w,x,h,y=struct.unpack_from('<IBbBb',blob,poses+pid*8)
  for face in (0,1):
   packed=np.frombuffer(blob[image+face*w*h//2:image+(face+1)*w*h//2],np.uint8).reshape(h,w//2)
   canvas=np.zeros((124,160),np.uint8);left=64+(48-w-x if face else x)
   canvas[36+y:36+y+h,left:left+w]=np.stack((packed>>4,packed&15),-1).reshape(h,w)
   assert hashlib.sha256(canvas.tobytes()).hexdigest()==case['field_pixel_sha256'][t][face],('Native slide pixels',f,mode,t,face)
  steps.append((pid,height,dx));fields+=1
 expected[f,mode]=steps
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
copy_fixture(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe')
fixture=bytearray((O/'MORTALK1.UZE').read_bytes());fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(RUN/'MORTALK1.UZE').unlink(missing_ok=True);(RUN/'MORTALK1.UZE').write_bytes(fixture)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info();api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest())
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
 api.command('LOAD_ROM WAIT '+str(RUN/'MORTALK1.UZE'))
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_fighter',[6,2]);write('mk_front_state',[4]);run('mk_presented');api.fixture_roster()
 from avr_call_fixture import AvrCalls
 import zlib,statistics
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 cases=[]
 for f in range(7):
  for mode in range(4,8):
   steps=expected[f,mode]
   for player in (0,1):
    for facing in (0,1):
     calls.call('GameNetworkState',{24:1})
     for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_game_mode=[1],mk_timer=[99],mk_x=[56,96],mk_fighter=[f,f],mk_roster=[f,f],attack_facing=[facing,facing],mk_damage=[0,0,0,0],mk_action=[0,0]).items():write(n,v)
     if mode>=6:write('mk_fighter',[2 if i==player else f for i in range(2)])
     write('mk_action',[12 if mode>=6 and i==player else 4 if i==player else 0 for i in range(2)])
     write('mk_x',[56 if i==player else 96 for i in range(2)]);write('mk_skill_tick',[0,0]);write('mk_launch_height',[0,0]);write('position_fraction',[0,0])
     if mode==5:write('mk_damage',[100 if i==player*2 else 0 for i in range(4)])
     for t,(pid,height,dx) in enumerate(steps):
      result=calls.call('RecoveryPose',{24:player,22:2 if mode>=6 else f,20:mode})['regs']
      assert result[24]+result[25]*256==pid,('AVR native pose',f,mode,player,facing,t)
      assert read('mk_launch_height',2)[player]==height,('AVR native height',f,mode,player,facing,t)
      root=read('mk_x',2)[player]*16+read('position_fraction',2)[player]
      want=56*16+(-1 if facing else 1)*sum(s[2] for s in steps[:t+1])
      assert root==want,('AVR native root',f,mode,player,facing,t,root,want)
      assert read('mk_action',2)[player]==(4 if mode==5 else (12 if mode>=6 else 4) if t+1<len(steps) else 0)
     if mode==5:
      assert read('mk_ending_done',2)[player]==1
      for repeat in range(8):
       result=calls.call('RecoveryPose',{24:player,22:f,20:mode})['regs']
       assert result[24]+result[25]*256==pid and read('mk_skill_tick',2)[player]==t,'Lethal slide must hold native terminal drawing'
     cases.append([f,mode,player,facing,len(steps)])
   print(f,mode,len(steps),flush=True)
 # Bosses retain their previous fallback; Shang morphs use the visible fighter.
 bonus=[]
 for roster,fighter in ((7,1),(8,0)):
  for player in (0,1):
   for mode in (6,7):
    calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_fighter',[2 if i==player else fighter for i in range(2)]);write('mk_roster',[2 if i==player else roster for i in range(2)]);write('mk_morph',[0,0]);write('mk_x',[56,96]);write('mk_action',[12 if i==player else 0 for i in range(2)])
    address,length,ko=struct.unpack_from('<IBB',blob,directory+(7*layout['recovery_modes']+mode)*layout['descriptor_stride'])
    assert length==(40 if mode==6 else 20)
    for t in range(length):
     result=calls.call('RecoveryPose',{24:player,22:2,20:mode})['regs'];code,dx=struct.unpack_from('<Hb',blob,address+t*3)
     assert result[24]+result[25]*256==(code&2047),('Boss fallback pose',roster,player,mode,t)
     assert read('mk_action',2)[player]==(12 if t+1<length else 0),('Boss fallback duration',roster,player,mode,t)
    bonus.append([roster,player,mode,length])
 report['boss_fallback_cases']=bonus
 # Enter through real simulation/contact dispatch, then replay each recovery.
 binary=(O/'MK.bin').read_bytes();ranges=[]
 for index in range(binary[sym['net_state_count']]):
  off=sym['net_state']+3*index;ranges.append((int.from_bytes(binary[off:off+2],'little')&4095,binary[off+2]))
 def state():
  ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
 integration=[];replays=0
 for f in range(7):
  for player in (0,1):
   target=1-player
   for facing in (0,1):
    for block in (False,True):
     calls.call('GameNetworkState',{24:1})
     for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],damage_fraction=[60,60],oldmotion=[255,255],mk_camera=[48]).items():write(n,v)
     write('mk_fighter',[2 if i==player else f for i in range(2)]);write('mk_roster',[2 if i==player else f for i in range(2)])
     write('mk_x',[(96 if facing else 16) if i==player else 56 for i in range(2)])
     write('mk_action',[12 if i==player else 0 for i in range(2)]);write('attack_facing',[facing if i==player else 1-facing for i in range(2)])
     write('mk_net_keys',list(b''.join((1056 if block and i==target else 0).to_bytes(2,'little') for i in range(2))))
     for tick in range(40):
      write('mk_net_sound',[255,255]);calls.call('Simulation')
      damage=int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')
      if tick<11:assert not damage,('Premature slide contact',f,player,facing,block,tick)
      if damage:break
     assert tick==11 and damage==1,('Slide contact/damage',f,player,facing,block,tick,damage)
     mode=7 if block else 6;attacker_steps=expected[f,mode];victim_steps=expected[f,4]
     for t in range(len(attacker_steps) if block else len(victim_steps)):
      if t:
       calls.call('GameRollbackState',{24:0,22:0});write('mk_net_sound',[255,255]);calls.call('Simulation');after=state();sound=read('mk_net_sound',2)
       calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation')
       assert state()==after and read('mk_net_sound',2)==sound,('Slide rollback',f,player,facing,block,t);replays+=1
      damage=int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')
      assert damage==(min(t+1,3 if block else 10)*100+60)//120,'Slide native queue changed its total or drained twice'
      if t<len(attacker_steps):
       assert int.from_bytes(read('pose',4)[player*2:player*2+2],'little')==attacker_steps[t][0],('Attacker recovery pose',f,player,facing,block,t)
       assert read('mk_action',2)[player]==(12 if t+1<len(attacker_steps) else 0),('Attacker recovery duration',f,player,facing,block,t)
      if not block:
       assert int.from_bytes(read('pose',4)[target*2:target*2+2],'little')==victim_steps[t][0],('Victim reaction pose',f,player,facing,t)
       assert read('mk_launch_height',2)[target]==victim_steps[t][1],('Victim flight',f,player,facing,t)
       assert read('mk_action',2)[target]==(4 if t+1<len(victim_steps) else 0),('Victim recovery duration',f,player,facing,t)
      else:assert not read('mk_launch_height',2)[target],'Blocked slide launched victim'
     integration.append([f,player,facing,block,tick])
   print('integrated',f,player,flush=True)
 report.update(integrated_contacts=integration,corrected_recovery_replays=replays)
 # A lethal real contact must select the death drawing timeline, rather than
 # stopping the normal get-up stream early (Kano has a distinct terminal pose).
 lethal_contacts=[]
 for f in range(7):
  for player in (0,1):
   target=1-player
   for facing in (0,1):
    calls.call('GameNetworkState',{24:1})
    for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_game_mode=[1],mk_timer=[99],damage_fraction=[60,60],oldmotion=[255,255],mk_camera=[48],mk_net_keys=[0,0,0,0]).items():write(n,v)
    write('mk_fighter',[2 if i==player else f for i in range(2)]);write('mk_roster',[2 if i==player else f for i in range(2)])
    write('mk_x',[(96 if facing else 16) if i==player else 56 for i in range(2)]);write('mk_damage',list(b''.join((99 if i==target else 0).to_bytes(2,'little') for i in range(2))))
    write('mk_action',[12 if i==player else 0 for i in range(2)]);write('attack_facing',[facing if i==player else 1-facing for i in range(2)])
    for tick in range(40):
     calls.call('Simulation')
     if int.from_bytes(read('mk_damage',4)[target*2:target*2+2],'little')>=100:break
    assert tick==11 and read('mk_skill_step',2)[target]==6,('Lethal contact selected wrong mode',f,player,facing,tick,list(read('mk_skill_step',2)),list(read('mk_damage',4)))
    steps=expected[f,5]
    for t,(pid,height,dx) in enumerate(steps):
     if t:
      calls.call('GameRollbackState',{24:0,22:0});write('mk_net_sound',[255,255]);calls.call('Simulation');after=state();sound=read('mk_net_sound',2)
      calls.call('GameRollbackState',{24:0,22:1});write('mk_net_sound',[255,255]);calls.call('Simulation')
      assert state()==after and read('mk_net_sound',2)==sound,('Lethal rollback',f,player,facing,t)
     assert int.from_bytes(read('pose',4)[target*2:target*2+2],'little')==pid and read('mk_launch_height',2)[target]==height,('Lethal flight/drawing',f,player,facing,t)
    assert read('mk_ending_done',2)[target]==1
    for _ in range(3):
     calls.call('Simulation');assert int.from_bytes(read('pose',4)[target*2:target*2+2],'little')==pid and read('mk_action',2)[target]==4,('Lethal terminal released',f,player,facing)
    lethal_contacts.append([f,player,facing,len(steps)])
  print('lethal contact',f,flush=True)
 report['lethal_contacts']=lethal_contacts
 report.update(storage_idempotent=storage["passed"],tables_shared=storage["tables_shared"])
 report.update(passed=True,timelines=28,source_fields=fields,source_field_facings=fields*2,avr_cases=cases,ordinary_contact_windows_unchanged=True,lethal_terminal_holds=True,world_motion_camera_independent=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'slide-recovery-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
