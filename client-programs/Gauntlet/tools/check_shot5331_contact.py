"""AVR demon edge contacts versus the NES $a466 object search."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/shot5331-contact-avr';d.mkdir(exist_ok=True)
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
  original=list((ROOT/'build/shot5331/before.cpu').read_bytes())
  cases=[]
  for hero in (2,):
   for side in (0,1):
    for upgrade,cx,cy in ((u,x,y) for u in (0,2) for x in (91,92,93) for y in (199,200,201)):
     mem=original.copy();mem[0x300:0x380]=[0]*128;mem[0x100:0x120]=[128]*32
     mem[0x10a]=100;mem[0x3e4]=128;mem[0x464]=20;mem[0x4e4]=84;mem[0x564]=200
     mem[0x88]=cx;mem[0x89]=cy;mem[0x73]=128;mem[0x76]=128
     cpu=MPU(memory=mem);cpu.pc=0xa466;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
     for _ in range(1000):
      if cpu.pc==0x7fff:break
      cpu.step()
     else:raise AssertionError('ROM contact did not return')
     collide=cpu.y==100
     damage=2+bool(upgrade)
     write('player_count',side+1);write('player_class',hero if not side else (hero+1)%4)
     put('SRAM',sym['other']+28,bytes([hero,upgrade if side else upgrade^2]))
     write('player_upgrades',upgrade if not side else upgrade^2)
     write('player_transition',60);write('player_exit',1);write('player_enabled',1)
     write('player_health',1000,2);write('health_clock',59);write('door_group',0)
     put('SPIRAM',off['LEVEL_OCCUPANCY'],bytes(3840))
     # A real object-list fixture, including inclusive bounds. The former
     # occupancy-only fixture placed a tile outside its actor's footprint.
     put('SPIRAM',96064+100*8,struct.pack('<6BH',21,50,20,0,10,1,6))
     for address,value in ((0x10a,100),(0x3e4,128),(0x464,20),(0x4e4,84),(0x564,200)):
      put('SPIRAM',97088+address,bytes([value]))
     data=bytearray(12);struct.pack_into('<HHBB',data,side*6,cx*2,cy*2,5,63)
     put('SRAM',sym['shots'],data)
     api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
     hp=api.memory('SPIRAM',96064+100*8+4,1)[0]
     life=api.memory('SRAM',sym['shots']+side*6+5,1)[0]
     assert hp==10-(damage if collide else 0) and bool(life)!=collide,(hero,side,cx,cy,collide,hp,life)
     cases.append(dict(hero=hero,upgrade=upgrade,damage=damage,side=side,cx=cx,cy=cy,collision=collide,hp=hp,life=life))
     api.command('STEP_INTO');run('MonstersTick')
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='36 native demon inclusive right/top edge probes against NES $a466: inside, edge and outside, both owners and base/upgraded wizard shots.')
  (ROOT/'build/shot5331-contact-avr.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'NES/native projectile edge cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
