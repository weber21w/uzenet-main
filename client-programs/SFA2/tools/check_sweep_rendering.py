"""Compare AVR sweep recovery and crouching with a fresh pixel composition."""
import os,sys,json,socket,subprocess,time,struct,shutil,hashlib
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'))
from emulator_api import Api
from walk_reference import compose_stage,unpack
from PIL import Image
out=root/'build/audio-fifo';work=root/'build/sweep-probe';work.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (out/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
shutil.copy2(out/'SFA2.uze',work/'SFA2.uze')
cfg=work/'config.cfg';cfg.write_text('SpiRamPagesMode=8\nResidentBootloader=1\nFrameRateLimiter=0\n')
proc=subprocess.Popen([str(root/'default/cuzebox.exe'),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str(work/'SFA2.uze')],cwd=work,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
a=None
try:
 for _ in range(100):
  try:a=Api(port);break
  except OSError:time.sleep(.1)
 assert a
 def run(label):a.command('STEP_INTO');a.command(f'RUN_TO {sym[label]//2}');a.wait()
 def read(n,size=1):return int.from_bytes(a.memory('SRAM',sym[n],size),'little')
 a.combat_boot(sym);run('walk_presented')
 assert not read('walk_error'), 'ROM asset load failed'
 print('boot passed',flush=True)
 bg=a.memory('SPIRAM',16,25600);cache={};fail=[]
 for char in (0,1):
  for face in (0,1):
   for step in range(50):
    run('GameSnapshot')
    raw=bytearray(a.memory('SRAM',sym['game'],56))
    for i in (0,1):
     x=160 if (face if i==char else 1-face) else 64
     state=(12 if step<40 else 10) if i==char else 0
     struct.pack_into('<h8B',raw,i*10,x,state,step+1 if step<40 else 1,face if i==char else 1-face,144,0,0,0,0)
    raw[54+char]=11
    a.command(f'WRITE_MEM SRAM {sym["game"]&4095} '+' '.join(map(str,raw)))
    run('walk_presented')
    actors=list(struct.iter_unpack('<IBBBb',a.memory('SRAM',sym['walk_actors'],16)))
    state=list(a.memory('SRAM',sym['walk_shown'],6));pack=bytearray(16)+bytearray(bg);refs=[]
    for addr,w,h,x,y in actors:
     key=(addr,w,h)
     if key not in cache:cache[key]=a.memory('SPIRAM',addr,w*h//2)
     refs.append((len(pack),w,h,x,y));pack.extend(cache[key])
    if read('walk_first_actor'):refs.reverse()
    expected=compose_stage(pack,state,refs);actual=a.memory('SPIRAM',read('walk_front')*65536,25600)
    diffs=[n for n,(v,e) in enumerate(zip(actual,expected)) if v!=e and n>=3200]
    if diffs:
     detail=(char,face,step,len(diffs),min(diffs)//200,max(diffs)//200,actors)
     print('FAIL',detail,flush=True);fail.append(detail)
     Image.fromarray(unpack(actual,400)*17).save(work/f'actual-{char}-{face}-{step}.png')
     Image.fromarray(unpack(expected,400)*17).save(work/f'expected-{char}-{face}-{step}.png')

   print('case',char,face,'done',flush=True)
 assert not read('walk_missed'), 'Missed SPI rendering deadline'
 report=dict(passed=not fail,scenes=200,rom_sha256=hashlib.sha256((work/'SFA2.uze').read_bytes()).hexdigest(),failures=fail)
 (work/'checks.json').write_text(json.dumps(report,indent=2))
 assert not fail,fail
 print(report,flush=True)
finally:
 if a:a.close()
 proc.terminate();proc.wait()

