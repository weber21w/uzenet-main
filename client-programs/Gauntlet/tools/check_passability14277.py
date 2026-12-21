"""Kind-26 and invisible-enemy combat versus original NES instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/past14000/passability-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  import hashlib,struct,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list(next((ROOT/'build/past14000').glob('probe-14276-98fd-*.cpu')).read_bytes())
  cases=0;slot=69
  for base in (88384,11840,92224):put('SPIRAM',base,bytes(3840))
  for ax,ay in ((8,16),(16,8),(-8,16),(-16,8),(8,-16),(16,-8),(-8,-16),(-16,-8),(0,16),(16,0),(0,-16),(-16,0)):
   px,py=160+ax,160+ay
   for direction,(dx,dy) in enumerate(((0,1),(1,1),(1,0),(1,-1),(0,-1),(-1,-1),(-1,0),(-1,1))):
    mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
    mem[0x10a]=slot;mem[0x400+slot]=26;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=96
    mem[0x480]=px//2;mem[0x500]=py//2;mem[0x21]=mem[0x23]=0;mem[0xae]=0;mem[0x81]=direction;mem[0x5f:0x63]=[40,0,40,0]
    put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
    records=bytearray(1024);struct.pack_into('<6BH',records,slot*8,20,20,26,0,96,1,0);put('SPIRAM',96064,records)
    put('SRAM',sym['player_px']&4095,px.to_bytes(2,'little'));put('SRAM',sym['player_py']&4095,py.to_bytes(2,'little'))
    cpu=MPU(memory=mem);cpu.pc=0x8723;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
    for _ in range(10000):
     if cpu.pc==0x7fff:break
     cpu.step()
    else:raise AssertionError(hex(cpu.pc))
    clearance=cpu.a
    for distance in (1,2):
     x,y=px+dx*distance,py+dy*distance
     call('PlayerObstruction',((24,x&255),(25,x>>8),(22,y&255),(23,y>>8)))
     regs=api.command('READ_REGS')['regs'];actual=regs[24]+256*regs[25]
     assert bool(actual)==(clearance<distance),(ax,ay,direction,distance,clearance,actual)
     cases+=1
  report=dict(passed=True,cases=cases,scope='Kind-26 passability: original $8723 clearance versus native PlayerObstruction, twelve edge/corner positions, eight directions and one/two-pixel steps.',binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
