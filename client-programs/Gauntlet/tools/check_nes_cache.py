"""AVR dynamic NES cache reads/writes: address mapping, SPI mirroring and ABI."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/nes-cache-native';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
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
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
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
  import hashlib
  addresses=list(range(8))+[0x5f]+list(range(0x60,0x88))+list(range(0xc0,0xc8))+[0xdc]+list(range(0x100,0x120))+list(range(0x380,0x480))+list(range(0x500,0x580))+list(range(0x600,0x680))
  def mapped(a):
   if a<256:
    page=2;offset=a if a<8 else (57 if a==0xdc else a-0xc0+48) if a>=0xc0 else 56 if a==0x5f else a-0x60+8
   elif a<0x120:page=3;offset=a&31
   else:page=2*((a>>8)-3)+((a>>6)&1);offset=a&63
   return cache+page*256+offset
  saved={reg:(reg*13+7)&255 for reg in [*range(2,18),28,29]}
  for reg,value in saved.items():api.command(f'WRITE_REG R{reg} {value}')
  cases=[]
  for a in addresses:
   spi=97088+a;kind=0x400<=a<0x480;old=(a*17+31)&255
   if not kind:put('SRAM',mapped(a),bytes([old]))
   put('SPIRAM',spi,bytes([old if kind else old^255]))
   call('NesReadSlow',((24,a&255),(25,a>>8)))
   assert api.command('READ_REGS')['regs'][24]==old,('read',hex(a))
   for value in (old,old^165):
    call('NesWriteSlow',((24,a&255),(25,a>>8),(22,value)))
    if not kind:assert api.memory('SRAM',mapped(a),1)==bytes([value]),('cache write',hex(a))
    mirrored=kind or (0x100<=a<0x600 and value!=old)
    expected=value if mirrored else old if kind else old^255
    assert api.memory('SPIRAM',spi,1)==bytes([expected]),('SPI write',hex(a),value)
   regs=api.command('READ_REGS')['regs']
   assert all(regs[r]==v for r,v in saved.items()) and regs[1]==0,('ABI',hex(a))
   cases.append(a)
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),addresses=len(cases),reads=len(cases),writes=2*len(cases),abi_preserved=True,scope='Every live cache range and SPI-only kind byte; unchanged and changed writes, write-through policy, zero register and all callee-saved registers.')
  (ROOT/'build/nes-cache-native.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
