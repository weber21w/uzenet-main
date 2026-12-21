"""Equal-clearance actor/terrain priority versus original NES $872b."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/collision7512-native';d.mkdir(exist_ok=True)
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
  off['LEVEL_MAP']=4128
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
  import sys,hashlib,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move7512/probe-7511-8b47-0.cpu').read_bytes());cases=[]
  for ax,ay in ((80,176),(160,160)):
   for sx,sy,kind,wall,swap,side in itertools.product((-1,1),(-1,1),(0,19,28,40),(0,1,2),(False,True),(7,8,9)):
    px,py=ax+sx*(side if swap else 16),ay+sy*(16 if swap else side);tx,ty=px-sx,py-sy
    wx,wy=(ax+sx*16,ay) if swap else (ax,ay+sy*16);slot=72
    mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
    mem[0x480]=px//2;mem[0x500]=py//2;mem[0x21]=(py&1)*128;mem[0x23]=(px&1)*128
    mem[0x81]={(1,-1):7,(-1,-1):1,(1,1):5,(-1,1):3}[sx,sy]
    if kind:
     mem[0x400+slot]=kind;mem[0x480+slot]=ax//2;mem[0x500+slot]=ay//2;mem[0x100+ax//16]=slot
    if wall==1:mem[0x300+(wy//16)*4+wx//128]|=1<<((wx//16)&7)
    if wall==2:
     mem[0x442]=9;mem[0x4c2]=wx//2;mem[0x542]=wy//2;mem[0x3c2]=mem[0x100+wx//16];mem[0x100+wx//16]=66
    # A generator 256 pixels farther down shares the low coordinate byte,
    # but must never displace a nearby target in the column scan.
    mem[0x441]=29;mem[0x4c1]=ax//2;mem[0x541]=(ay+256)//2
    mem[0x3c1]=mem[0x100+ax//16];mem[0x100+ax//16]=65
    put('SPIRAM',97088,bytes(mem[:2048]));call('NesCache',((24,1),))
    cpu=MPU(memory=mem);cpu.pc=0x872b;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
    for _ in range(100000):
     if cpu.pc==0x7fff:break
     cpu.step()
    else:raise AssertionError(hex(cpu.pc))
    expected=0 if mem[0x82] else (256|slot+1) if mem[0x74]==slot else 1
    for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY','LEVEL_INTERACTION'):put('SPIRAM',off[name],bytes(3840))
    if wall:
     for y in (wy//8,wy//8+1):put('SPIRAM',off['LEVEL_BLOCKED']+y*64+wx//8,bytes([1,1]))
    if kind:
     put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',ax//8,ay//8,kind,0,1,1,0))
     call('Occupy',((24,ax//8),(22,ay//8),(20,slot+1)))
     # Moving actors deliberately retain stale initial X in the NES image.
     # The native record is the authoritative position after movement.
     if kind==19:put('SPIRAM',97088+0x480+slot,bytes([(ax//2+8)&255]))
    write('player_px',px,2);write('player_py',py,2)
    call('PlayerObstruction',((24,tx&255),(25,tx>>8),(22,ty&255),(23,ty>>8)))
    regs=api.command('READ_REGS');actual=regs['regs'][24]|regs['regs'][25]<<8
    case=(ax,ay,sx,sy,kind,wall,swap,side)
    assert actual==expected,(case,actual,expected,mem[0x82],mem[0x74],regs)
    cases.append(dict(input=case,hit=actual))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='ROM $872b versus AVR PlayerObstruction: translated/mirrored corners on both axes, three corner offsets, terrain and wall objects, monsters/generators and empty controls.')
  (ROOT/'build/collision7512-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'ROM collision priority cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()



