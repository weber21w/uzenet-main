"""Measure emulated AVR cycles spent loading identical content and verify it."""
import argparse,hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from campaign_order import opponent_index
from scene_codec import pages
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);a=p.parse_args();O=a.build.resolve();D=O/'loading-timing';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());data=(O/'SFA2.DAT').read_bytes()
sym={v[-1]:int(v[0],16)for line in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=line.split())in(3,4)}
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
api=proc=None;report=dict(passed=False,hardware_tested=False);results=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox-net'),str(O/'SFA2.uze')],cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:time.sleep(.05)
 assert api
 def get(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def put(n,v,k=1,off=0):api.command(f'WRITE_MEM SRAM {sym[n]+off} '+' '.join(map(str,v.to_bytes(k,'little'))))
 def run(n='walk_presented'):
  api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait(180)
 def clock():return api.command('READ_REGS')['cycle']
 def ready(menu):
  for _ in range(40):
   run();assert get('walk_error')in(0,254,255)
   if get('walk_ready')and get('loaded_menu')==menu:
    if 'sd_cache_state'in sym:assert get('sd_cache_state')==0,('cache still owns renderer memory',menu)
    return
  raise AssertionError(('not ready',menu,get('loaded_menu')))
 def record(name,start):
  elapsed=(clock()-start)&0xffffffff
  result=dict(phase=name,cycles=elapsed,emulated_seconds=elapsed/28636360,logical_bytes=get('walk_load_bytes',4));results.append(result);print(json.dumps(result),flush=True)
 api.combat_boot(sym);start=clock();ready(2);record('boot_to_title_without_movie',start)
 run('GameTickPair');put('game_menu',1);put('loaded_menu',255);start=clock();ready(1);record('character_select',start)
 for name,player,opponent,mode,ending in [('first_match',0,1,1,False),('next_opponent',0,2,1,False),('dialogue_match',0,15,0,False),('ryu_ending',0,0,0,True)]:
  run('GameTickPair');api.command(f'WRITE_MEM SRAM {sym["game"]} '+' '.join(['0']*145))
  put('game_player',player);put('game_opponent',opponent_index(player,opponent,mode));put('game_mode',mode);put('game_campaign',int(not mode))
  put('game',1 if ending else 0,1,27);put('game_menu',3);put('game_prefight',0 if ending else 423,2);put('loaded_menu',255);put('loaded_versus',65535,2)
  start=clock();ready(3);record(name,start)
  if ending:
   scene=next(c for c in m['ending_cases']if c['player']==player)
   assert api.memory('SPIRAM',m['sprite_offset'],scene['pages']*25600)==pages(data,scene)
   assert (b''.join(api.memory('SPIRAM',slot,m['story_music_layout']['segment_bytes'])for slot in m['story_music_layout']['addresses'])if'story_music_layout'in m else api.memory('SPIRAM',m['sprite_offset']+800000,scene['music_bytes']))==data[scene['music_offset']:scene['music_offset']+scene['music_bytes']]
  else:
   for slot,fighter in enumerate((player,opponent)):
    source,_,size=m['archive_fighters'][fighter];address=m['sprite_offset']+slot*524288
    assert api.memory('SPIRAM',address,32)==data[source:source+32]
    assert api.memory('SPIRAM',address+size-32,32)==data[source+size-32:source+size]
 report.update(passed=True,phases=results,content_verified=True,timing_source='Emulated AVR cycle counter; movie playback excluded from boot measurement',rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
finally:
 (O/'load-times-checks.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 if proc and proc.poll()is None:proc.terminate();proc.wait(timeout=10)
