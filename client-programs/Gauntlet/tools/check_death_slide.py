"""Native actor obstruction categories versus NES melee flags."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/move3574-avr';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());api.command('SET_INPUT 0 64 10000');run('PlayerObstruction')
  state=api.command('READ_REGS');sp=state['sp'];pc=sym['PlayerObstruction']//2
  put('SPIRAM',off['LEVEL_BLOCKED'],bytes(3840));put('SPIRAM',11840,bytes(3840))
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move3574/probe-8b47.cpu').read_bytes());cases=[]
  for kind in (18,19,20,24,28,31,34):
   mem=original.copy();mem[0x74]=13;mem[0x40d]=kind;mem[0x76]=0
   cpu=MPU(memory=mem);cpu.pc=0x8b47;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(50):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError('original flag routine did not return')
   melee=bool(cpu.a)
   for dx,dy in ((16,0),(-16,0),(0,16),(0,-16)):
    for side in (-1,1):
     px=py=160;ox=px+dx;oy=py+dy
     x=px+(1 if dx>0 else -1 if dx<0 else side);y=py+(1 if dy>0 else -1 if dy<0 else side)
     write('player_px',px,2);write('player_py',py,2)
     put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
     for row in (oy//8,oy//8+1):put('SPIRAM',off['LEVEL_OCCUPANCY']+row*64+ox//8,bytes([14,14]))
     put('SPIRAM',96064+13*8,struct.pack('<6BH',ox//8,oy//8,kind,0,3,1,6))
     put('SRAM',sp+1,pc.to_bytes(2,'big'))
     for reg,value in ((24,x&255),(25,x>>8),(22,y&255),(23,y>>8)):api.command(f'WRITE_REG R{reg} {value}')
     api.command('STEP_INTO');run('PlayerObstruction');regs=api.command('READ_REGS')['regs'];actual=regs[24]+256*regs[25]
     expected=0 if kind==18 else 256|14 if melee else 1
     assert actual==expected,(kind,dx,dy,side,actual,expected)
     cases.append(dict(kind=kind,dx=dx,dy=dy,side=side,obstruction=actual))
     api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='56 native diagonal entry probes around four sides of supported enemies/generators; obstacle categories use original $8b47 melee flags, with ghost pass-through.')
  (ROOT/'build/move3574-avr.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'actor obstruction cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
