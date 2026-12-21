"""Differential background composition check; optional baseline firmware directory."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/background13177-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 shutil.copy2(FIRMWARE/'GAUNT128.UZE',d/'GAUNT128.UZE')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp'];cache=sym['s240_cache']&4095
  def redirect(name,args=()):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  redirect('PlayerOtherClass',((24,1),))
  def call(name,args=()):
   redirect(name);redirect('PlayerOtherClass',args)
  import random,hashlib
  rng=random.Random(13177)
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  scratch=sym['s240_pair_lut']&4095
  counts={}
  # Exercise cold loads, repeated raw references, palette changes, expanded
  # tile reuse, invalidation after composition, and wrapped world columns.
  write('cached_x',60);write('cached_y',3);write('sprite_count',0)
  palettes=bytes(rng.randrange(256) for _ in range(64))
  put('SRAM',sym['hero_background']&4095,palettes[:32]);put('SRAM',scratch+160,palettes[32:])
  put('SRAM',scratch+153,bytes(4))
  rawtiles=[bytes(rng.randrange(256) for _ in range(16)) for _ in range(4)]
  saved={r:(r*13+7)&255 for r in [*range(2,18),28,29]}
  bg_cycles=[]
  for slot in range(26):
   x=(60+slot)%64;y=3+slot%25;pal=(slot//3)%4;ref=slot//6%4
   put('SPIRAM',4128+y*64+x,bytes([ref]));put('SPIRAM',32+ref*16,rawtiles[ref])
   if slot%5==0:put('SRAM',scratch+155,b'\x00')
   for r,v in saved.items():api.command(f'WRITE_REG R{r} {v}')
   redirect('SpriteBackground')
   for r,v in ((24,x),(22,y),(20,pal)):api.command(f'WRITE_REG R{r} {v}')
   begin=api.command('READ_REGS')['cycle']
   redirect('PlayerOtherClass')
   regs=api.command('READ_REGS');bg_cycles.append(regs['cycle']-begin)
   assert regs['regs'][24]==slot
   assert regs['regs'][1]==0 and all(regs['regs'][r]==v for r,v in saved.items())
   expected=bytes(palettes[pal*16+n] for b in rawtiles[ref] for n in (b>>4,b&15))
   actual=b''.join(api.memory('SRAM',cache+row*256+slot*4,4) for row in range(8))
   assert actual==expected,(slot,'background pixels',list(actual),list(expected))
   assert api.memory('SRAM',scratch+153,4)==bytes([1,ref,slot+1,pal])
  counts['background_tiles']=26
  counts['background_cycles']=bg_cycles
  report=dict(passed=True,**counts,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()

