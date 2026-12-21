"""Play every original victory phrase beside YOU WIN in the actual AVR mixer."""
import argparse,collections,itertools,hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve();D=O/'victory-audio';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());source=json.loads((R/'assets/resources/combat/presentation.json').read_text())
hashes={c['clip_sha256']for s in source.values()for v in s.get('victories',[])for c in v.get('voice_cues',[])}
clips=[c for c in m['audio_sfx_clips']if c['source_sha256']in hashes];assert len(clips)==len(hashes)
you_win=next(c['id']for c in m['audio_sfx_clips']if c['name']=='announcer-you_win')
sym={v[-1]:int(v[0],16)for line in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=line.split())in(3,4)}
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
proc=api=None;cases=[];intervals=collections.Counter();widths=collections.Counter()
try:
 proc=subprocess.Popen([str(O/'cuzebox-net'),str(O/'SFA2.uze')],cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:assert proc.poll()is None;time.sleep(.05)
 assert api
 def get(n,k=1,off=0):return int.from_bytes(api.memory('SRAM',sym[n]+off,k),'little')
 def put(n,v,k=1,off=0):api.command(f'WRITE_MEM SRAM {sym[n]+off} '+' '.join(map(str,v.to_bytes(k,'little'))))
 def run(n='walk_presented'):
  api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait(180)
 def ready(menu):
  for _ in range(40):
   run();assert get('walk_error')in(0,254,255)
   if get('walk_ready')and get('loaded_menu')==menu:return
  raise AssertionError(('not ready',menu))
 def trace():
  st=api.command('LOGIC_TRACE STATUS');seq=st['first_seq'];events=[]
  while seq<st['first_seq']+st['count']:
   page=api.command(f'LOGIC_TRACE READ {seq} 300');seq=page['next_seq'];events+=page['events']
  falls=[e['abs_cycle']for e in events if e['value']==0];intervals.update((b-a)&0xffffffff for a,b in zip(falls,falls[1:]))
  widths.update((b['abs_cycle']-a['abs_cycle'])&0xffffffff for a,b in zip(events,events[1:])if a['value']==0 and b['value']==1)
  assert set(intervals)<={910,1820}and set(widths)<={68,136,774}
 api.combat_boot(sym);ready(2);run('GameTickPair');put('game_menu',3);put('game_mode',1);put('game_prefight',423,2);put('loaded_menu',255);put('loaded_versus',65535,2);ready(3)
 run('GameTickPair');put('game',48,2,20);put('game_prefight',1,2);ready(0);api.frames(200)
 api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE ENABLE')
 for clip,winner in itertools.product(clips,(0,1)):
  announcer=1-winner
  run('AudioGameEvents');put('game_voice',65535,2);put('game_voice',32+clip['id'],1,winner);put('game_sfx',0,2)
  put('presentation_mode',2);put('presentation_mask',1<<winner);put('presentation_wait',65535,2)
  put('game',200,1,26);put('game',0,1,27);put('game',144 if winner==0 else 0,1,5);put('game',144 if winner==1 else 0,1,15)
  put('last_banner',133);put('announcer_queue',0xffffff00|you_win,4);put('announcer_delay',0);put('announcer_playing',0)
  api.command('LOGIC_TRACE CLEAR');run('AudioTick');assert get('voice_request',1,winner)==clip['id']
  run('AudioGameEvents');trace()
  assert get('audio_sfx_current',2)==((clip['id']<<(winner*8))|(you_win<<(announcer*8))),(clip['name'],get('audio_sfx_current',2))
  assert get('spiram_adpcm_sfx_active')and get('spiram_adpcm_sfx_active',1,1)
  assert get('announcer_playing')==announcer+1
  assert not get('audio_music_underruns')and not get('audio_sfx_underruns',2)
  cases.append(dict(clip=clip['id'],source=clip['source'],simultaneous_announcer_lane=announcer,fighter_lane=winner))
  api.frames(max(140,int(clip['seconds']*60)+12))
 run('AudioGameEvents');put('game_voice',31);put('game_voice',255,1,1);put('voice_request',0);put('voice_ttl',180)
 run('AudioTick');assert get('voice_request')==255
 report=dict(passed=True,phrases=cases,original_phrase_count=len(clips),both_winner_lanes=True,simultaneous_music_announcer_and_victory=True,
   silent_terminal_discards_pending_attack=True,audio_underruns=0,sync_intervals=dict(intervals),sync_widths=dict(widths),hardware_tested=False,
   rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
 (O/'victory-audio-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 if proc and proc.poll()is None:proc.terminate();proc.wait(timeout=10)
