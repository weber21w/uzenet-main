"""Check sync during actual startup, settled menus/loading/gameplay and reset."""
import argparse,collections,hashlib,os,socket,subprocess,time,sys,json,re
reports=[]
from pathlib import Path
from emulator_api import Api
parser=argparse.ArgumentParser();parser.add_argument('--build',type=Path,required=True);p=parser.parse_args().build.resolve()
rom=p/'SFA2.uze'
sym={v[-1]:int(v[0],16) for l in (p/'SFA2-walk.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(p/'startup.cfg').write_text(f'ResidentBootloader=0\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
with (p/'startup-emulator.log').open('w') as log:
 proc=subprocess.Popen(['/home/datastream/dev/cuzebox-ex/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',str(p/'startup.cfg'),str(rom)],cwd=p,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
 try:
  for i in range(100):
   try:a=Api(port,False);break
   except OSError:time.sleep(.05)
  def get(n):return a.memory('SRAM',sym[n],1)[0]
  def trace(label):
   st=a.command('LOGIC_TRACE STATUS'); seq=st['first_seq']; e=[]
   while seq<st['first_seq']+st['count']:
    t=a.command(f'LOGIC_TRACE READ {seq} 360');seq=t['next_seq'];e+=t['events']
   low=[(j,x['abs_cycle']) for j,x in enumerate(e) if x['type']=='SYNC' and x['value']==0]
   highs=collections.Counter(e[j+1]['abs_cycle']-c for j,c in low if j+1<len(e))
   intervals=collections.Counter(b[1]-a[1] for a,b in zip(low,low[1:]))
   if any(x not in (910,1820) for x in intervals): print([(e[j]['row'],d-c) for (j,c),(_,d) in zip(low,low[1:]) if d-c not in (910,1820)][:15],flush=True)
   assert intervals and set(intervals)<={910,1820},(label,intervals)
   assert highs and set(highs)<={68,136,774},(label,highs)
   reports.append(dict(stage=label,intervals=dict(intervals),widths=dict(highs)))
   print(label,len(e),highs,intervals,flush=True)
  a.command(f'LOAD_ROM WAIT {rom}')
  a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE ENABLE');a.command('LOGIC_TRACE CLEAR')
  a.frames(2);trace('startup')
  a.command('SET_INPUT 0 8 400')
  for i in range(100):
   a.command('LOGIC_TRACE CLEAR');a.frames(12)
   trace((i,get('walk_error'),get('walk_ready'),get('game_menu')))
   assert get('walk_error') in (0,254,255),'startup load failure'
   if get('game_menu')==2 and get('walk_ready') and get('walk_error')==0:break
  else:raise AssertionError('Title did not finish loading')
  offset=int(re.search(r'SPARK_DISK (\d+)',(p/'spark_assets.h').read_text())[1])
  spark = (p/'WALK.DAT').read_bytes()[offset:offset+1792]
  assert a.memory('SPIRAM',0x3cf800,len(spark))==spark
  print("All six spark sprites loaded into SPI RAM")
  def stage(name,frames,pad=0):
   a.command('LOGIC_TRACE CLEAR')
   a.command(f'SET_INPUT 0 {pad} {frames}')
   a.frames(frames);trace((name,get('walk_error'),get('walk_ready'),get('game_menu')))
  def settled(menu,label):
   for _ in range(600):
    stage(label,8)
    assert get('walk_error') in (0,254,255),(label,get('walk_error'))
    if get('game_menu')==menu and get('walk_ready') and get('walk_error')==0:return
   raise AssertionError((label,'did not settle',get('game_menu'),get('walk_error')))
  def released(label):
   # Loading temporarily disables controller capture. Wait for the foreground
   # to consume a release before pressing again, rather than assuming four
   # video fields necessarily contain a controller update.
   for _ in range(64):
    previous=int.from_bytes(a.memory('SRAM',sym['game']+22,2),'little')
    if not(previous&8) and get('capture_input_enabled'):return
    print('Waiting for input release',label,previous,get('capture_input_enabled'),flush=True)
    stage(label+'-release-ack',4,0)
   raise AssertionError((label,'foreground did not consume release'))
  def press(label):
   for _ in range(64):
    stage(label,4,8)
    if int.from_bytes(a.memory('SRAM',sym['game']+22,2),'little')&8:return
   raise AssertionError((label,'foreground did not consume press'))
  stage('title',6,0)
  released('title')
  press('open-select');stage('release',4,0)
  settled(1,'select')
  released('select')
  press('choose-fighter');stage('release',4,0)
  settled(3,'versus')
  settled(0,'gameplay')

  a.command('LOGIC_TRACE CLEAR')
  a.command('SET_INPUT 0 15 3')
  a.command(f'RUN_TO {sym["SoftReset"]//2}');a.wait()
  trace('before reset request')
  a.command(f'RUN_TO {sym["Initialize"]//2}');a.wait()
  trace('watchdog reset')
  a.command('LOGIC_TRACE CLEAR');a.frames(3);trace('after reset')
  (p/'startup-reset-checks.json').write_text(json.dumps(dict(passed=True,stages=reports,settled_title_select_versus_gameplay=True,controller_releases_acknowledged_by_foreground=True,controller_presses_acknowledged_by_foreground=True,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),hardware_tested=False),indent=2)+'\n')
 finally:
  proc.terminate();proc.wait()
