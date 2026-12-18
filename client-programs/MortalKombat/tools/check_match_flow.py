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
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'match-flow-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
g=json.loads((O/'assets.json').read_text());w=json.loads((O/'world.json').read_text());front=json.loads((O/'frontend.json').read_text());pack=(O/'MK.DAT').read_bytes();world=(O/'WORLD.DAT').read_bytes()
if json.loads((O/'build.json').read_text()).get('background_mode')=='sfa-single-plane':
 w=json.loads((O/'world-fast.json').read_text());world=(O/'WORLD_FAST.DAT').read_bytes()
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
 run('mk_front_ready');write('mk_game_mode',[0]);write('mk_fighter',[2,6]);write('mk_front_state',[4])
 run('mk_presented');api.fight_ready(sym)
 initial=list(read('mk_roster',2));assert initial[0]==2
 assert num('mk_stage')==num('mk_world_loaded')==0,'Campaign must start in Courtyard'
 write('mk_load_pixel',[37]);write('mk_round_winner',[0]);write('mk_match_done',[1]);run('mk_battle_presented')
 assert num('mk_load_pixel')==37,'Ladder advance must reuse the cached battle plan'
 frontpack=(O/'FRONT.DAT').read_bytes();source=front['battle_rows'][2]
 assert api.memory('SPIRAM',61*65536+16384+16,412*80)==frontpack[source:source+412*80]
 assert num('mk_ladder_match')==1 and num('mk_fighter')==2
 assert read('mk_fighter',2)[1]==front['battle_orders'][2][1]
 run('mk_presented');api.fight_ready(sym);pair=list(read('mk_roster',2))
 defeat=api.combat_framebuffer(sym)
 write('mk_load_pixel',[37]);write('mk_round_winner',[1]);write('mk_match_done',[1]);run('mk_continue_ready')
 assert num('mk_load_pixel')==37,'Defeat must not load frontend assets'
 assert num('mk_audio_underflows')==0
 assert num('mk_continue_count')==9
 from mk_font import text_image
 def check_overlay(base,labels):
  expected=np.frombuffer(base,np.uint8).copy().reshape(128,80)
  pixels=np.stack((expected>>4,expected&15),axis=-1).reshape(128,160)
  for label,x,y in labels:
   rgba=np.asarray(text_image(label));mask=(rgba[:,:,0]>0)&(rgba[:,:,3]>0)
   if label.isdigit():
    mask=np.repeat(np.repeat(mask[2:14],2,axis=0),2,axis=1);y+=2
   pixels[y:y+mask.shape[0],x:x+mask.shape[1]][mask]=0
  packed=((pixels[:,::2]<<4)|pixels[:,1::2]).tobytes()
  assert api.memory('SPIRAM',63*65536,10240)==packed,'Overlay must preserve every non-text pixel'
 check_overlay(defeat,[('CONTINUE',48,26),('PRESS START',36,96),('9',72,52)])
 rows=read('walk_scanrows',387)
 assert [int.from_bytes(rows[y*3:y*3+3],'big') for y in range(128)]==[63*65536+y*80 for y in range(128)]
 api.frames(2);api.screenshot(O/'continue-overlay-emulator.png')

 run('mk_continue_ready');assert num('mk_continue_count')==8
 press(0,8);run('mk_presented');assert num('mk_ladder_match')==1
 assert num('mk_load_pixel')==37,'Continue must reuse resident match assets'
 api.fight_ready(sym);assert list(read('mk_roster',2))==pair
 assert num('mk_stage')==num('mk_world_loaded')==3,'Continue must preserve Palace Gates'
 defeat=api.combat_framebuffer(sym)
 write('mk_round_winner',[1]);write('mk_match_done',[1]);run('mk_continue_ready')
 counts=[num('mk_continue_count')]
 for _ in range(9):run('mk_continue_ready');counts.append(num('mk_continue_count'))
 assert counts==list(range(9,-1,-1))
 run('mk_gameover_ready');assert num('mk_audio_underflows')==0;check_overlay(defeat,[('GAME OVER',44,56)])
 assert num('mk_load_pixel')==37
 run('mk_front_ready');assert num('mk_front_state')==1
 # Late campaign: all endurance matches precede the two bosses, and beating
 # Shang holds the final scene until a fresh Start press.
 write('mk_game_mode',[0]);write('mk_fighter',[2,6]);write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym)
 stages=[0,3,4,2,5,1,0,3,4,1,1,1];ladder=[];arena_cases=[]
 def check_arena(index):
  expected=stages[index]
  assert num('mk_stage')==num('mk_world_loaded')==expected,('campaign arena',index,num('mk_stage'),num('mk_world_loaded'))
  asset=w['stages'][expected]
  assert api.memory('SPIRAM',w['slot'],asset['bytes'])==world[asset['disk']:asset['disk']+asset['bytes']],('arena bytes',index)
  arena_cases.append([index,expected])
 check_arena(0)
 opponents=front['battle_orders'][2][:6]+[2,1,0,4,7,8]
 for index in range(1,12):
  opponent=opponents[index]
  write('mk_round_winner',[0]);write('mk_match_done',[1]);run('mk_battle_presented')
  assert num('mk_ladder_match')==index and read('mk_fighter',2)[1]==opponent,('late ladder',index,list(read('mk_fighter',2)))
  write('mk_battle_tick',list((399).to_bytes(2,'little')));run('mk_battle_presented')
  center=front['battle_centers'][index];scroll=min(max(center-96,0),284);marker_y=center-10
  expected=[63*65536+(y+scroll-marker_y)*80 if marker_y<=y+scroll<marker_y+20 else 61*65536+16384+16+(y+scroll)*80 for y in range(128)]
  rows=read('walk_scanrows',387)
  assert [int.from_bytes(rows[y*3:y*3+3],'big') for y in range(128)]==expected,('current match scroll',index)
  ladder.append([index,opponent]);run('mk_presented');api.fight_ready(sym)
  assert read('mk_roster',2)[1]==opponent
  check_arena(index)
  if index in (7,11):
   write('mk_load_pixel',[37]);write('mk_round_winner',[1]);write('mk_match_done',[1]);run('mk_continue_ready')
   assert num('mk_load_pixel')==37 and num('mk_audio_underflows')==0
   clear();api.frames(2);press(0,8);run('mk_presented');api.fight_ready(sym)
   assert num('mk_load_pixel')==37 and num('mk_ladder_match')==index and read('mk_roster',2)[1]==opponent
   assert num('mk_stage')==num('mk_world_loaded')==stages[index]

 write('mk_load_pixel',[37]);write('mk_round_winner',[0]);write('mk_match_done',[1]);run('mk_campaign_complete')
 assert num('mk_front_state')==6 and num('mk_load_pixel')==37
 clear();api.frames(120);assert num('mk_front_state')==6
 press(0,8);run('mk_front_ready');assert num('mk_front_state')==1
 assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
 report.update(passed=True,defeat_overlay_pixels=True,continue_without_loading=True,resident_retry_ladder_cases=[1,7,11],win_advances_without_selection=True,continue_preserves_matchup=True,countdown=counts,expiry_returns_to_title=True,late_campaign=[row for row in ladder if row[0]>=7],campaign_arenas=arena_cases,continue_preserves_arena=True,shang_completion_waits_for_start=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'match-flow-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
