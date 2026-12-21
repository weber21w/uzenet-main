"""Native passable-object and wall corners versus NES movement clearance."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/move5572-avr';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/move5572/probe-8723.cpu').read_bytes());cases=[]
  put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
  for kind in (3,4,5,6,13,14,54,55,56,57,58,59,62,63):
   write('player_keys',0)
   put('SPIRAM',off['LEVEL_BLOCKED'],bytes(3840));put('SPIRAM',11840,bytes(3840))
   for row in (20,21):
    put('SPIRAM',off['LEVEL_BLOCKED']+row*64+20,bytes([1,1]))
    put('SPIRAM',11840+row*64+20,bytes([68,68]))
   put('SPIRAM',15808+67,bytes([kind]))
   for ax,ay in ((8,16),(16,8),(-8,16),(-16,8),(8,-16),(16,-8),(-8,-16),(-16,-8),(0,16),(16,0),(0,-16),(-16,0)):
    px,py=160+ax,160+ay
    for direction,(dx,dy) in enumerate(((0,1),(1,1),(1,0),(1,-1),(0,-1),(-1,-1),(-1,0),(-1,1))):
     mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128
     mem[0x10a]=67;mem[0x443]=kind;mem[0x4c3]=80;mem[0x543]=80
     mem[0x480]=px//2;mem[0x500]=py//2;mem[0x21]=mem[0x23]=0;mem[0xae]=0;mem[0x81]=direction;mem[0x5f:0x63]=[40,0,40,0]
     cpu=MPU(memory=mem);cpu.pc=0x8723;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
     for _ in range(2500):
      if cpu.pc==0x7fff:break
      cpu.step()
     else:raise AssertionError('original movement probe did not return')
     clearance=cpu.a
     write('player_px',px,2);write('player_py',py,2)
     for distance in (1,2):
      x,y=px+dx*distance,py+dy*distance
      put('SRAM',sp+1,pc.to_bytes(2,'big'))
      for reg,value in ((24,x&255),(25,x>>8),(22,y&255),(23,y>>8)):api.command(f'WRITE_REG R{reg} {value}')
      api.command('STEP_INTO');run('PlayerObstruction');regs=api.command('READ_REGS')['regs'];actual=regs[24]+256*regs[25]
      expected=clearance<distance
      assert bool(actual)==expected,(kind,ax,ay,direction,distance,clearance,actual)
      cases.append(dict(kind=kind,offset=[ax,ay],direction=direction,distance=distance,clearance=clearance,obstruction=actual))
      api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  # Integrate the real room data with the captured actor layout; synthetic
  # object fixtures alone cannot detect a missing exported lookup/footprint.
  snapshot=(ROOT/'build/tas5550-fixed/continuation.spi').read_bytes()
  put('SPIRAM',0,snapshot)
  pack=(OUT/'LVL020.DAT').read_bytes()
  put('SPIRAM',off['LEVEL_BLOCKED'],pack[off['LEVEL_BLOCKED']:off['LEVEL_BLOCKED']+3840])
  write('player_px',312,2);write('player_py',272,2)
  put('SRAM',sp+1,pc.to_bytes(2,'big'))
  for reg,value in ((24,314&255),(25,314>>8),(22,274&255),(23,274>>8)):api.command(f'WRITE_REG R{reg} {value}')
  api.command('STEP_INTO');run('PlayerObstruction');regs=api.command('READ_REGS')['regs'];actual=regs[24]+256*regs[25]
  assert actual==0,('real level20 diagonal',actual)
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,level20_exported_collision_passed=True,scope='Native blocking-object collision versus original $8723: six wall/door and eight passable object kinds, twelve corner/side positions, eight directions, one/two pixel steps.')
  (ROOT/'build/move5572-avr.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'interactive-wall collision cases')

 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
