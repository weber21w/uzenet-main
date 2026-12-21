"""Kind-26 and invisible-enemy combat versus original NES instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/past14000/teleporter-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  cases=[]
  scenarios=[(state,blocked,full,None) for state,blocked,full in itertools.product(list(range(8))+[32,64,96,128,135],(False,True),(False,True))]
  scenarios += [(64,False,False,hero) for hero in range(8)]
  scenarios=[(*case,True) for case in scenarios]+[(32,False,False,None,False)]
  scenarios=[(*case,0,68) for case in scenarios]+[(0,False,False,None,True,kind,y) for kind in (13,16,46,53) for y in (60,68)]
  for state,blocked,full,potion,art,obstacle,oy in scenarios:
   slot=69;mem=original.copy()
   mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   if not art:mem[11]=mem[12]=0
   mem[0x400]=73;mem[0x480]=96;mem[0x500]=96;mem[0x580+slot]=state;mem[0x600+slot]=0
   mem[0x400+slot]=26;mem[0x480+slot]=64;mem[0x500+slot]=64;mem[0x108]=slot;mem[0x10c]=0
   if obstacle:
    mem[0x446]=obstacle;mem[0x4c6]=92;mem[0x546]=oy;mem[0x10b]=70
   mem[0x75]=mem[0x73]=slot;mem[0x76]=0;mem[0xa6]=3;mem[0xa7]=128;mem[0xaa]=0;mem[0x5]=5
   mem[4]=64|((potion&3)|((potion&4)<<1) if potion is not None else 0)
   mem[0x6e]=mem[0x6f]=0;mem[0x39:0x43]=[0 if full else 128]*10
   mem[0x2f:0x39]=[48 if full else 128]*10
   if blocked:
    mem[0x300:0x380]=[255]*128
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
   put('SPIRAM',88384,bytes([int(blocked)])*3840);put('SPIRAM',11840,bytes(3840));put('SPIRAM',92224,bytes(3840));put('SPIRAM',11821,bytes([192 if art else 0,0]))
   records=bytearray(1024);struct.pack_into('<6BH',records,slot*8,16,16,26,0,state,1 if state&96 else 0,0);put('SPIRAM',96064,records)
   put('SPIRAM',120160,(struct.pack('<HHBB',200,200,0,49)*4+bytes(12)) if full else bytes(36))
   for name,value,size in (('player_count',1,1),('player_class',3,1),('player_health',820,2),('player_px',192,2),('player_py',192,2),('player_repellent',0,1),('player_enabled',1,1),('game_frame',5,2)):
    put('SRAM',sym[name]&4095,value.to_bytes(size,'little'))
   if potion is not None:put('SRAM',sym['bomb_class']&4095,bytes([potion]))
   mem[0xc248]=mem[0xc9b9]=0x60
   cpu=MPU(memory=mem);cpu.pc=0x9a15 if potion is not None else 0x8fc0;cpu.y=slot;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(200000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('NativeActor',((24,2 if potion is not None else 0),(22,slot)));call('NesCache',((24,0),))
   got=struct.unpack('<6BH',api.memory('SPIRAM',96064+slot*8,8));ram=api.memory('SPIRAM',97088,2048)
   case=dict(state=state,blocked=blocked,full=full,potion=potion,art=art,obstacle=obstacle,obstacle_y=oy)
   assert got[2]==mem[0x400+slot],(case,'kind',got[2],mem[0x400+slot])
   assert ram[0x6e]==mem[0x6e],(case,'queue',ram[0x6e],mem[0x6e])
   if not got[2]:cases.append(case);continue
   expected=(mem[0x480+slot]//4,mem[0x500+slot]//4,mem[0x580+slot],mem[0x600+slot],mem[0x6e])
   actual=(got[0],got[1],got[4],ram[0x600+slot],ram[0x6e])
   assert expected==actual,(case,expected,actual)
   if state==64 and not full and potion is None:
    shot=struct.unpack('<HHBB',api.memory('SPIRAM',120160+3*6,6))
    assert shot==(mem[0x4a]*2,mem[0x54]*2,mem[0x2c],slot+1),(case,shot,mem[0x2c])
   cases.append(case)
  report=dict(passed=True,cases=len(cases),scope='Original $8fc0 kind-26 dispatch versus native state, relocation, timer, draw queue, shot allocation/direction; all search directions, four phases, blocked/open terrain, full/empty pool and all eight potion powers, absent CHR art, and object ray/final-point probes.',binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
