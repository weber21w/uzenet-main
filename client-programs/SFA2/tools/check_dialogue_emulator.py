"""Run every retained ordered matchup in the actual AVR scene player.

Read scanout pointers/framebuffers directly: paused debugger UI screenshots
are not game pixels. Validate single-player pages, excluded modes, music,
button edges, fighter-bank restoration and exact sync edges.
"""
import collections,hashlib,json,os,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from campaign_order import opponent_index
MATCH_OVER_OFFSET=27
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_DIALOGUE_TEST_OUT',R/'build/dialogue/final')).resolve()
sym={p[-1]:int(p[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
sizes={p[-1]:int(p[1],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split())==4}
meta=json.loads((O/'assets.json').read_text());archive=(O/'SFA2.DAT').read_bytes();cases=meta['dialogue_cases']+meta.get('ending_cases',[]);intervals=collections.Counter();widths=collections.Counter()
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(O/'config.cfg').write_text(f'ResidentBootloader=0\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log=(O/'dialogue-emulator.log').open('w');process=subprocess.Popen([str(O/'cuzebox-net'),str(O/'SFA2.uze')],cwd=O,env=dict(os.environ,SDL_VIDEODRIVER='offscreen',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:assert process.poll() is None;time.sleep(.05)
 def get(name,n=1):return int.from_bytes(a.memory('SRAM',sym[name],n),'little')
 def put(name,data,offset=0):a.command(f'WRITE_MEM SRAM {sym[name]+offset} '+' '.join(map(str,data)))
 def word(name,value,offset=0):put(name,list(value.to_bytes(2,'little')),offset)
 def run(name='walk_presented'):
  a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.command(f'RUN_TO {sym[name]//2}');a.wait(180)
 def trace():
  st=a.command('LOGIC_TRACE STATUS');seq=st['first_seq'];events=[]
  while seq<st['first_seq']+st['count']:
   page=a.command(f'LOGIC_TRACE READ {seq} 300');seq=page['next_seq'];events+=page['events']
  falls=[x['abs_cycle'] for x in events if x['value']==0]
  intervals.update((y-x)&0xffffffff for x,y in zip(falls,falls[1:]))
  widths.update((y['abs_cycle']-x['abs_cycle'])&0xffffffff for x,y in zip(events,events[1:]) if x['value']==0 and y['value']==1)
  assert set(intervals)<={910,1820} and set(widths)<={68,136,774},(intervals,widths)
 def start(player,peer,mode=0):
  ending=peer<0
  if ending:peer=0
  run();a.command('SET_INPUT 0 0 50000');put('game',[0]*sizes['game']);put('game_player',[player]);put('game_opponent',[opponent_index(player,peer,mode)])
  put('game_campaign',[1]);put('game_mode',[mode]);
  if ending:put('game',[1],MATCH_OVER_OFFSET)
  put('game_menu',[3]);word('game_prefight',0 if ending else 423);put('loaded_menu',[255]);word('loaded_versus',65535)
  for _ in range(30):
   run()
   assert get('walk_error') in (0,254,255),get('walk_error')
   if get('loaded_menu')==3 and get('walk_ready'):break
  assert get('loaded_menu')==3 and get('walk_ready')
  if'story_music_layout'in meta and get('dialogue_pages'):
   case=next(c for c in cases if c['player']==player and c['opponent']==(-1 if ending else peer))
   layout=meta['story_music_layout'];actual=b''.join(a.memory('SPIRAM',slot,layout['segment_bytes'])for slot in layout['addresses'])
   assert actual==archive[case['music_offset']:case['music_offset']+case['music_bytes']],('scene music bytes',player,peer)
 def raster():
  pointers=a.memory('SRAM',sym['walk_scanrows'],118*3);commands=[]
  for y in range(118):
   address=int.from_bytes(pointers[y*3:y*3+3],'big');commands.append(f'READ_MEM SPIRAM {address} 80')
  rows=[]
  for start in range(0,len(commands),8):rows += [v['values'] for v in a.commands(commands[start:start+8])]
  raw=np.array(rows,np.uint8);pixels=np.empty((118,160),np.uint8);pixels[:,::2]=raw>>4;pixels[:,1::2]=raw&15
  palette=np.frombuffer(a.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16)
  colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=1).astype('uint8')
  return colors[pixels]
 def expected(case,n):
  from scene_codec import pages
  raw=np.frombuffer(pages(archive,case)[n*25600:(n+1)*25600],np.uint8).reshape(128,200)
  pixels=np.empty((128,400),np.uint8);pixels[:,::2]=raw>>4;pixels[:,1::2]=raw&15
  from video_layout import SOURCE_ROWS
  palette=np.array(case['palette'],np.uint16);colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=1).astype('uint8')
  return colors[pixels[SOURCE_ROWS,120:280]]
 a.combat_boot(sym);a.command(f'RUN_TO {sym["walk_presented"]//2}');a.wait(180)
 a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE ENABLE');a.command('STACK_PROBE CLEAR')
 tested=[]
 for index,case in enumerate(cases):
  a.command('LOGIC_TRACE CLEAR');start(case['player'],case['opponent']);trace()
  count=case['pages'];assert get('dialogue_pages')==count,(case,get('dialogue_pages'))
  for n in range(count):
   word('game',48,20);word('game_prefight',(count-n)*300-100)
   for _ in range(3):run()
   actual=raster();want=expected(case,n);assert np.array_equal(actual,want),(index,n,int(np.count_nonzero(actual!=want)),get('super_bg'),get('game_prefight',2))
   assert get('loaded_music')==22,(case,n,get('loaded_music'))
   if n==count-1:Image.fromarray(actual).resize((640,472),Image.Resampling.NEAREST).save(O/f'dialogue-{case["player"]}-{case["opponent"]}.png')
  tested.append(dict(player=case['player'],opponent=case['opponent'],pages=count))
  print('Verified dialogue',index+1,'of',len(cases),tested[-1],flush=True)
 # Held face buttons advance once; a timer boundary moves exactly one page.
 case=cases[0];start(case['player'],case['opponent']);word('game',48,20);word('game_prefight',1100);word('game',0,22)
 a.command('SET_INPUT 0 2 20');a.frames(15)
 assert 800<get('game_prefight',2)<=900,get('game_prefight',2)
 a.command('SET_INPUT 0 0 50000');word('game_prefight',301)
 run('audio_events_begin');assert get('game_prefight',2)==300,get('game_prefight',2)
 for _ in range(3):run()
 assert get('super_bg')==131,get('super_bg')
 # Last-page advance restores normal fighter banks before combat can draw.
 word('game_prefight',100);word('game',0,22);a.command('SET_INPUT 0 2 4')
 for _ in range(40):
  run()
  if get('game_menu')==0 and get('walk_ready'):break
 assert get('game_menu')==0 and get('walk_ready')
 fighter=meta['archive_fighters'][case['player']];assert a.memory('SPIRAM',meta['sprite_offset'],64)==archive[fighter[0]:fighter[0]+64]
 # Same ordered matchup in versus has no story pages. An unrelated arcade pair
 # also retains the ordinary VS timing/music.
 for player,peer,mode in [(case['player'],case['opponent'],1),(1,15,0)]:
  start(player,peer,mode);assert get('dialogue_pages')==0
  word('game',48,20);word('game_prefight',400)
  for _ in range(3):run()
  assert get('super_bg')==254 and get('loaded_music')==19
 assert get('audio_music_underruns')==0 and get('audio_sfx_underruns',2)==0
 stack=a.command('STACK_PROBE STATUS');stack['gap_bytes']=stack['minimum_sp']+1-256-json.loads((O/'memory.json').read_text())['static_sram_bytes'];assert stack['gap_bytes']>=32,stack
 report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),exchanges=tested,pages=sum(v['pages'] for v in tested),exact_framebuffer_pixels=True,music_tracks=[22],face_button_edges=True,timer_boundary=True,restored_fighter_bank=True,versus_suppressed=True,unrelated_match_suppressed=True,sync_intervals=dict(intervals),sync_widths=dict(widths),stack=stack,audio_underruns=0,hardware_tested=False)
 (O/'dialogue-emulator-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)
finally:
 process.terminate();process.wait();log.close()
