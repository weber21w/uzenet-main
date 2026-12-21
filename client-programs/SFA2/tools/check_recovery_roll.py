"""Verify actual controller recovery-roll input, all punch strengths and both facings on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'recovery-roll-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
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
 cases=[]
 for face in (0,1):
  for strength,punch in enumerate((1,2,1024)):
   run('GameSnapshot');write('presentation_mode',[0]);write('game_prefight',[0,0]);write('roll_motion',[0]*4);write('roll_buffer',[0]*2)
   raw=bytearray(137);struct.pack_into('<h8B',raw,0,160,14,1,face,144,50,0,0,0)
   struct.pack_into('<h8B',raw,10,60 if face else 260,0,0,1-face,144,0,0,0,0)
   raw[28]=37;struct.pack_into('<ihhH4B',raw,103,20000,-64,0,4096,0,0,1,2)
   write('game',raw);back=128 if face else 64
   for joy in (back,back|32,32|punch):
    api.command(f'SET_INPUT 0 {joy} 3');api.command('STEP_INTO');api.frames(3);run('GameSnapshot')
   assert read('roll_buffer')&63,('controller command',face,strength)
   write('game',struct.pack('<ih',1,-1000),103);api.command('SET_INPUT 0 0 3')
   seen=set();start=None;last=160
   for _ in range(90):
    run();raw=api.memory('SRAM',sym['game'],137)
    if raw[114]==6:
     if start is None:start=struct.unpack_from('<h',raw)[0]
     assert raw[113]==7+strength and raw[6]==0
     seen.add(api.memory('SRAM',sym['walk_actors'],4).hex());last=struct.unpack_from('<h',raw)[0]
    elif start is not None:break
   assert start is not None and len(seen)>=3,(face,strength,seen)
   assert (last<start if face else last>start),(start,last)
   cases.append(dict(face=face,strength=strength,poses=len(seen),distance=abs(last-start)))
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),controller_rolls=cases,audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'recovery-roll-checks.json').write_text(json.dumps(report,indent=2))
print(report)
