"""AVR hero projectile grid gate versus NES $b115."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/shot3101-avr';d.mkdir(exist_ok=True)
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersTick')
  write('player_count',1);write('monster_work_limit',0)
  for name in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):
   put('SPIRAM',off[name],bytes(3840))
  put('SPIRAM',11840,bytes(3840));put('SPIRAM',97088+0x100,bytes([128])*32)
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/shot3101/before.cpu').read_bytes())
  cases=[]
  for hero in range(4):
   for side in (0,1):
    for delta in (-2,0,2):
     mem=original.copy();mem[0xa6+side]=hero;mem[0x88]=112;mem[0x89]=(208+delta)//2
     cpu=MPU(memory=mem);cpu.pc=0xb115;cpu.x=8+side
     for _ in range(50):
      if cpu.pc in (0xb127,0xb176):break
      cpu.step()
     else:raise AssertionError('ROM collision gate did not finish')
     collide=cpu.pc==0xb127
     write('player_count',side+1);write('player_class',hero if not side else (hero+1)%4)
     put('SRAM',sym['other']+28,bytes([hero]))
     write('player_transition',60);write('player_exit',1);write('player_enabled',1)
     write('player_health',1000,2);write('health_clock',59);write('door_group',0)
     put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
     put('SPIRAM',96064+100*8,struct.pack('<6BH',27,25,19,0,10,1,6))
     for address,value in ((0x10d,100),(0x3e4,128),(0x464,19),(0x4e4,108),(0x564,100)):
      put('SPIRAM',97088+address,bytes([value]))
     data=bytearray(12);struct.pack_into('<HHBB',data,side*6,220,208+delta,3,63)
     put('SRAM',sym['shots'],data)
     api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
     hp=api.memory('SPIRAM',96064+100*8+4,1)[0]
     life=api.memory('SRAM',sym['shots']+side*6+5,1)[0]
     assert hp==10-([3,1,2,1][hero] if collide else 0) and bool(life)!=collide,(hero,side,delta,collide,hp,life)
     cases.append(dict(hero=hero,side=side,delta=delta,collision=collide,hp=hp,life=life))
     api.command('STEP_INTO');run('MonstersTick')
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='24 native arrow grid/adjacent-point probes across all heroes and both ownership slots, against original $b115 gate; no full multiplayer certification.')
  (ROOT/'build/shot3101-avr.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'NES/native shot grid cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
