"""Pixel-check overlapping actors and order-only invalidation of both buffers."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import resident_pack,compose_stage
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'actor-priority';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=resident_pack((O/'WALK.DAT').read_bytes(),m,(0,1))
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);scenes=0;overlaps=0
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
 write('__bss_end',[165]*128)
 fixed_poses=api.memory('SRAM',sym['frame_ids'],4)
 # Keep the same original idle graphics while changing only semantic priority.
 # This explicitly detects stale overlap pixels in either back buffer.
 states=[(7,0,5,0),(15,0,1,0),(10,0,0,1),(13,0,0,1),(16,0,0,1),(0,0,0,2),(4,12,0,3),(7,12,0,3),(5,0,0,2),(14,12,0,3)]
 for a in states:
  for b in states:
   for repeat in range(3):
    run('Poses');write('game',[250],51);write('game_prefight',[0,0]);write('presentation_mode',[0])
    write('x',[70,70]);write('effects',bytes(12));write('frame_ids',fixed_poses)
    for i,(state,lift,phase,priority) in enumerate((a,b)):
     write('game',[state],i*10+2);write('game',[lift],i*10+6)
     write('game',[phase],114+i*14)
    run();actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
    hurt=lambda s:s[0] in (5,14) or (s[0]==7 and s[2]!=5)
    first=int(hurt(b)) if hurt(a)!=hurt(b) else int(a[3]>b[3]);assert read('walk_first_actor')==first,(a,b)
    shown=api.memory('SRAM',sym['walk_shown'],6)
    expected=compose_stage(pack,shown,[actors[first],actors[first^1]])
    opposite=compose_stage(pack,shown,[actors[first^1],actors[first]])
    overlaps+=expected[3200:]!=opposite[3200:]
    actual=api.memory('SPIRAM',read('walk_front',2)*65536,25600)
    assert actual[3200:]==expected[3200:],('priority pixels',a,b,repeat)
    scenes+=1
 assert overlaps==scenes,(overlaps,scenes)
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 safe=next((i for i,v in enumerate(api.memory('SRAM',sym['__bss_end'],128)) if v!=165),128);assert safe>=32,safe
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),scenes=scenes,overlapping_scenes=overlaps,stack_guard_bytes=safe,audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'actor-priority-checks.json').write_text(json.dumps(report,indent=2))
print(report)
