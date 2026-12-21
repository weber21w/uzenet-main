"""Native aligned-monster direction versus original $9732/$9814."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/contact3048-avr';d.mkdir(exist_ok=True)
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('Move')
  initial=api.command('READ_REGS');sp=initial['sp'];regs=initial['regs'];ptr=regs[22]+256*regs[23]
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=bytearray((ROOT/'build/contact3048/before.cpu').read_bytes())
  cases=[]
  for dy in range(-5,6):
   for dx in range(-5,6):
    mem=list(original);mem[0xa6]=3;mem[0xa7]=128
    mem[0x480]=52+dx;mem[0x500]=136+dy;mem[0x483]=52;mem[0x503]=136
    cpu=MPU(memory=mem);cpu.pc=0x9732;cpu.y=3;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
    for _ in range(500):
     if cpu.pc==0x7fff:break
     cpu.step()
    else:raise AssertionError('NES direction routine did not return')
    expected=mem[0x7d]
    write('player_px',(52+dx)*2,2);write('player_py',(136+dy)*2,2);write('player_enabled',1)
    put('SRAM',ptr,struct.pack('<6BH',13,34,19,0,3,1,6))
    api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
    for i,value in enumerate(regs):api.command(f'WRITE_REG R{i} {value}')
    api.command('STEP_INTO');run('DemonFire')
    current=api.command('READ_REGS');actual=current['regs'][20]
    assert actual==expected,(dx,dy,actual,expected)
    # Return directly to the next isolated Move fixture. Only the direction
    # calculation is under test here; full collision/damage uses TAS replay.
    put('SRAM',current['sp']+1,(sym['Move']//2).to_bytes(2,'big'))
    api.command('STEP_INTO');run('Move')
    cases.append(dict(dx=dx,dy=dy,direction=actual))
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='121 AVR direction selections across both dead-zone boundaries versus original ROM $9732/$9814; no collision-state overrides in TAS replay.')
  (ROOT/'build/contact3048-avr.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'NES/native directions')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
