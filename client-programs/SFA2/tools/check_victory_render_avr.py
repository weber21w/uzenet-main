"""Render every victory pose in both directions in the real AVR compositor."""
import argparse,collections,hashlib,json,os,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_FIFO='1',SFA2_AUDIO='1')
import numpy as np
from PIL import Image
from emulator_api import Api
from walk_reference import resident_pack,compose_stage,unpack
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve();D=O/'victory-render';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());archive=(O/'SFA2.DAT').read_bytes();scripts=json.loads((R/'assets/resources/combat/presentation.json').read_text());roster=json.loads((R/'assets/fighters.json').read_text())
sym={v[-1]:int(v[0],16)for line in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=line.split())in(3,4)}
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
proc=api=None;cases=[];pictures=[];intervals=collections.Counter();widths=collections.Counter()
try:
 proc=subprocess.Popen([str(O/'cuzebox-net'),str(O/'SFA2.uze')],cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:assert proc.poll()is None;time.sleep(.05)
 assert api
 def get(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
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
 api.combat_boot(sym);ready(2);api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE ENABLE')
 for identity,fighter in enumerate(roster):
  name=fighter.get('key',fighter['name'].lower());wins=scripts[name].get('victories')
  if wins is None:continue
  run('GameTickPair');api.command(f'WRITE_MEM SRAM {sym["game"]} '+' '.join(['0']*145))
  put('game_player',identity);put('game_opponent',0);put('game_mode',1);put('game_menu',3);put('game_prefight',423,2);put('loaded_menu',255);put('loaded_versus',65535,2);ready(3)
  run('GameTickPair');put('game',48,2,20);put('game_prefight',1,2);ready(0)
  reference=resident_pack(archive,m,(identity,1));checked=0
  poses=sorted({pose for s in wins for _,pose in s['frames']})
  for pose in poses:
   for face in(0,1):
    run('GameSnapshot');put('game',64,2);put('game',192,2,10)
    for slot in(0,1):
     put('game',0,2,slot*10+2);put('game',face if slot==0 else 1,1,slot*10+4);put('game',144,1,slot*10+5);put('game',0,1,slot*10+6)
    put('game',0,1,26);put('game',0,1,27);put('game_prefight',0,2);put('game_pause',0)
    put('presentation_mode',2);put('presentation_mask',1);put('presentation_wait',65535,2);put('presentation_pose',m['fighter_registry'][identity][0]+pose,2)
    put('hit_spark',0,2);put('game_sfx',0,2)
    api.command('LOGIC_TRACE CLEAR');run('Poses');run();trace()
    actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)));state=list(api.memory('SRAM',sym['walk_shown'],6))
    want=unpack(compose_stage(reference,state,actors),400)
    actual=unpack(api.memory('SPIRAM',get('walk_front',2)*65536,25600),400)
    if not np.array_equal(actual[17:127],want[17:127]):
     diff=np.argwhere(actual[17:127]!=want[17:127]);np.savez(D/'mismatch.npz',actual=actual,want=want,actors=actors,state=state)
     raise AssertionError((name,pose,face,[(int(y+17),int(x),int(actual[y+17,x]),int(want[y+17,x]))for y,x in diff]))
    if not face and pose in {s['frames'][-1][1]for s in wins}:
     palette=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16)
     rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=1).astype('uint8')
     from walk_config import row_camera
     view=np.stack([actual[y,row_camera(state[5],y):row_camera(state[5],y)+160]for y in range(17,127)])
     pictures.append(Image.fromarray(rgb[view]).resize((320,220),Image.Resampling.NEAREST))
    checked+=1
  cases.append(dict(fighter=name,poses_in_both_directions=checked));print(name,checked,flush=True)
 sheet=Image.new('RGB',(1280,220*((len(pictures)+3)//4)))
 for i,im in enumerate(pictures):sheet.paste(im,(i%4*320,i//4*220))
 sheet.save(O/'victory-variants.png')
 report=dict(passed=True,cases=cases,rendered_pose_directions=sum(c['poses_in_both_directions']for c in cases),exact_framebuffer_pixels=True,
  sync_intervals=dict(intervals),sync_widths=dict(widths),hardware_tested=False,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
 (O/'victory-render-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 if proc and proc.poll()is None:proc.terminate();proc.wait(timeout=10)
