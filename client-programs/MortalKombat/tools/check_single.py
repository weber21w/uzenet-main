"""Integrated frontend, seven scrolling arenas, launch reactions and CPU smoke tests."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from hud_reference import overlay_health
from sequence_reference import overlay_banner
from blood_reference import overlay_blood
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'single-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
g=json.loads((O/'assets.json').read_text());w=json.loads((O/'world.json').read_text());front=json.loads((O/'frontend.json').read_text());pack=(O/'MK.DAT').read_bytes();world=(O/'WORLD.DAT').read_bytes()
pal=np.frombuffer(pack[:16],np.uint8).astype(int);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest());cache=None
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 command=api.command
 def cmd(c):
  global cache
  if not c.startswith(('READ_','GET_')):cache=None
  return command(c)
 api.command=cmd
 def read(n,size=1):
  global cache
  if cache is None:cache=api.memory('SRAM',0,4096)
  a=sym[n]&4095;return (cache+cache)[a:a+size]
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def press(player,key,fields=4):api.command(f'SET_INPUT {player} {key} {fields}')
 def clear():
  for i in range(2):api.command(f'CLEAR_INPUT {i}')
 run('mk_front_ready');assert num('mk_front_state')==1
 press(0,8);api.frames(8);assert num('mk_front_state')==2 and num('mk_game_mode')==0
 positions=[]
 frontpack=(O/'FRONT.DAT').read_bytes();bottoms=[]
 assert api.memory('SPIRAM',0,len(frontpack))==frontpack,'frontend initial load'
 for _ in range(64):
  run('mk_front_presented');rows=read('walk_scanrows',387);address=int.from_bytes(rows[144:147],'big');positions.append(address)
  bottoms.append(np.frombuffer(api.memory('SPIRAM',address,6400),np.uint8).reshape(80,80))
  phase=(num('mk_front_tick',2)//12)%4
  offset=front['corner_offsets'][(10*4+phase)*2+1]
  blank=np.frombuffer(frontpack[offset:offset+3200],np.uint8).reshape(80,40)
  assert np.array_equal(bottoms[-1][:,40:],blank),('single corner pixels',phase,address,num('mk_game_mode'),np.argwhere(bottoms[-1][:,40:]!=blank).tolist())
 assert len({b.tobytes() for b in bottoms})>=3,'miniatures did not animate'
 assert any(not np.array_equal(bottoms[0][:,:40],b[:,:40]) for b in bottoms[1:]),'P1 must animate'
 assert all(np.array_equal(bottoms[0][:,40:],b[:,40:]) for b in bottoms[1:]),'CPU must not appear'
 assert len(np.unique(bottoms[0][:,40:60]))>1,'texture missing below portraits'
 press(0,256);run('mk_battle_presented')
 battle_ticks=[]
 for target in (0,40,100,180,329,400):
  while num('mk_battle_tick',2)<target:run('mk_battle_presented')
  tick=num('mk_battle_tick',2);scroll=min(max(tick-45,0),front['battle_height']-128);opponent=read('mk_fighter',2)[1]
  player=read('mk_fighter',2)[0]
  assert opponent==front['battle_orders'][player][0]
  marker_y=front['battle_centers'][0]-10
  expected=[63*65536+(y+scroll-marker_y)*80 if marker_y<=y+scroll<marker_y+20 else 61*65536+16384+16+(y+scroll)*80 for y in range(128)]
  source=front['battle_rows'][player]+scroll*80
  for y,address in enumerate(expected):
   wanted=bytearray(frontpack[source+y*80:source+(y+1)*80])
   if marker_y<=y+scroll<marker_y+20:
    marker=front['battle_rows'][player]+front['battle_height']*80+(y+scroll-marker_y)*10
    wanted[11:21]=frontpack[marker:marker+10]
   assert api.memory('SPIRAM',address,80)==wanted,('battle row',tick,y)
  rows=read('walk_scanrows',387)
  assert [int.from_bytes(rows[y*3:y*3+3],'big') for y in range(128)]==expected
  assert num('walk_missed')==0 and num('mk_audio_underflows')==0
  if target==329:
   pixels=np.concatenate([np.frombuffer(api.memory('SPIRAM',a,80),np.uint8) for a in expected]).reshape(128,80)
   pixels=np.stack((pixels>>4,pixels&15),axis=-1).reshape(128,160)
   pal=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
   colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
   Image.fromarray(colors[pixels]).resize((640,512),Image.Resampling.NEAREST).save(O/'battle-plan-emulator.png')
  battle_ticks.append(tick)
 report['battle_plan_scroll_ticks']=battle_ticks
 report['battle_plan_next_opponent']=opponent
 run('mk_versus_ready');assert num('mk_front_state')==4 and num('mk_game_mode')==0
 assert read('mk_fighter',2)[0]!=read('mk_fighter',2)[1]
 run('mk_presented');api.fight_ready(sym);before=read('mk_x',2)[1]
 for _ in range(90):run('mk_presented')
 assert num('mk_audio_underflows')==0 and num('walk_missed')==0
 assert read('mk_x',2)[1]!=before or num('mk_damage',2)>0
 p1=read('mk_fighter',2)[0]
 press(1,8,180);run('mk_challenger_ready');assert num('mk_game_mode')==1 and num('mk_front_state')==3
 api.frames(66);assert num('mk_front_state')==3,'held join Start confirmed selection'
 clear();api.frames(4);assert read('mk_fighter',2)[0]==p1
 oldp2=read('mk_fighter',2)[1];press(1,128);api.frames(4);assert read('mk_fighter',2)[1]!=oldp2
 press(1,256);run('mk_versus_ready');run('mk_presented');api.fight_ready(sym)
 assert num('mk_game_mode')==1 and read('mk_fighter',2)[0]==p1 and num('mk_round_number')==1
 clear();api.frames(4);before=read('mk_x',2)[1];press(1,128,30)
 for _ in range(8):run('mk_presented')
 assert read('mk_x',2)[1]!=before,'P2 did not take control'
 assert num('mk_audio_underflows')==0 and num('walk_missed')==0
 report.update(passed=True,single_skips_second_player=True,animated_corners=True,single_hides_cpu=True,gray_texture_to_bottom=True,challenger_from_combat=True,held_join_debounced=True,p2_human_control=True,cpu_activated_from_title=True,audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'single-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
