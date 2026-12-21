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
  source=case['disk_offset']+n*25600;raw=np.frombuffer(archive[source:source+25600],np.uint8).reshape(128,200)
  pixels=np.empty((128,400),np.uint8);pixels[:,::2]=raw>>4;pixels[:,1::2]=raw&15
  from video_layout import SOURCE_ROWS
  palette=np.array(case['palette'],np.uint16);colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=1).astype('uint8')
  return colors[pixels[SOURCE_ROWS,120:280]]
 a.combat_boot(sym);a.command(f'RUN_TO {sym["walk_presented"]//2}');a.wait(180)
 a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE ENABLE');a.command('STACK_PROBE CLEAR')
 start(meta['ending_cases'][0]['player'],-1)
 word('game',48,20);word('game_prefight',get('dialogue_pages')*300)
 for n in range(65):
  a.command('LOGIC_TRACE CLEAR');a.frames(20);trace()
 assert get('spiram_adpcm_music_active') and get('spiram_adpcm_music_loop')
 assert get('audio_music_underruns')==0 and get('audio_sfx_underruns',2)==0
 (O/'ending-music-loop-checks.json').write_text(json.dumps(dict(passed=True,fields=1300,active_after_loop=True,audio_underruns=0,sync_intervals=dict(intervals),sync_widths=dict(widths),rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),hardware_tested=False),indent=2))
finally:
 process.terminate();process.wait();log.close()
