"""Check continuous projectile visibility, both art frames, cleanup and clashes on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'projectile-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,data,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} '+' '.join(map(str,data)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 from walk_reference import resident_pack,compose_stage,unpack
 m=json.loads((O/'assets.json').read_text());pack=resident_pack((O/'WALK.DAT').read_bytes(),m,(0,1))
 def fixture():
  run('GameSnapshot');write('presentation_mode',[0]);write('game_prefight',[0,0])
  raw=bytearray(137)
  struct.pack_into('<h8B',raw,0,64,16,200,0,144,0,0,0,0)
  struct.pack_into('<h8B',raw,10,176,16,200,1,144,0,0,0,0)
  raw[28]=raw[58]=37
  return raw
 cases=[]
 for opponent in (0,2):
  if opponent:
   api.command('SET_INPUT 0 8 3');run('GameReset');write('game_opponent',[opponent]);api.command('SET_INPUT 0 0 3');run();run()
  identity=1 if not opponent else 0
  pack=resident_pack((O/'WALK.DAT').read_bytes(),m,(0,identity))
  for slot in (0,1):
   raw=fixture();struct.pack_into('<hBBB',raw,29+slot*5,132,1,slot,200);raw[51+slot]=250;write('game',raw)
   visibility=[];art=set();cycle=[]
   for scene in range(36):
    run();cycle.append(api.command('READ_REGS')['cycle'])
    actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
    effects=list(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))
    state=api.memory('SRAM',sym['walk_shown'],6);data=bytearray(pack);visual=list(actors)
    x,w,skip,phase,top=effects[slot];visibility.append(bool(w))
    if w:
     art.add(phase>>1);address=m['fighter_projectiles']['Ryu']+phase*192
     sprite=unpack(pack[address:address+192],24)[:,skip:skip+w]
     address=len(data);data.extend(bytes(((sprite[:,::2]<<4)|sprite[:,1::2]).ravel()))
     visual.append((address,w,16,x-state[5],top))
    expected=compose_stage(data,state,visual);actual=api.memory('SPIRAM',read('walk_front',2)*65536,25600)
    assert actual[3200:]==expected[3200:],('projectile pixels',identity,slot,scene,bool(w))
    if slot and w and scene<4:
     from PIL import Image
     import numpy as np
     from walk_config import row_camera
     a=unpack(actual,400);img=np.stack([a[y,row_camera(state[5],y):row_camera(state[5],y)+160] for y in range(128)])
     pal=np.array(m['palettes'],dtype=np.uint16)[img]
     rgb=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
     Image.fromarray(rgb).resize((640,512),Image.Resampling.NEAREST).save(O/f'projectile-stage-{identity}-art-{phase>>1}.png')
   assert all(visibility),visibility
   assert art=={0,1},art
   total=cycle[-1]-cycle[0];visible=sum(b-a for a,b,v in zip(cycle,cycle[1:],visibility) if v)
   cases.append(dict(stage=identity,slot=slot,scenes=36,visible_scenes=sum(visibility),visible_field_fraction=round(visible/total,3),longest_presentation_fields=round(max(b-a for a,b in zip(cycle,cycle[1:]))/476840,2)))
 for face in (0,1):
  raw=fixture();struct.pack_into('<hBBB',raw,29,110 if not face else 130,1,face,200)
  struct.pack_into('<hBBB',raw,34,130 if not face else 110,1,1-face,200);write('game',raw)
  for _ in range(4):run()
  raw=api.memory('SRAM',sym['game'],137)
  assert raw[31]==raw[36]==0,('clash',face)
  assert raw[5]==raw[15]==144
  assert all(e[1]==0 for e in struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n,2 if n=='audio_sfx_underruns' else 1)==0,(n,read(n,2))
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),pixel_checked_scenes=144,cases=cases,animation_images=2,mirrored_clashes=2,audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'projectile-checks.json').write_text(json.dumps(report,indent=2))
print(report)
