"""Wrapped wall redraws compared with original ROM $ad56."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/wall-wrap2538-avr';d.mkdir(exist_ok=True)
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
  rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
  cases=[];slot=12
  write('player_enabled',1);write('player_px',64,2);write('player_py',64,2)
  write('player_x',8);write('player_y',8);write('player_health',1000,2)
  for kind in (5,7,8,9):
   for x in (0,2,30,62):
    for y in (0,2,28,58):
     mem=rom.copy();mem[:2048]=bytes(2048);mem[0x100:0x120]=[128]*32
     mem[0x65]=100;mem[0x6a]=slot;mem[0x6b:0x6d]=[128,128]
     mem[0x400+slot]=kind;mem[0x480+slot]=x*4;mem[0x500+slot]=y*4;mem[0x580+slot]=128
     mem[0x100+(x>>1)]=slot;mem[0x380+slot]=128
     for dx in (-2,0,2):
      for dy in (-2,0,2):
       xx=(x+dx)&62;yy=(y+dy)&62
       mem[0x300+(yy>>1)*4+(xx>>4)]|=1<<((xx>>1)&7)
     initial=bytes(mem[:2048]);c=MPU(memory=mem);c.pc=0xad56;c.y=slot;c.sp=253;mem[0x1fe:0x200]=[254,127]
     for _ in range(100000):
      if c.pc==0x7fff:break
      c.step()
     else:raise AssertionError(hex(c.pc))
     put('SPIRAM',97088,initial);put('SPIRAM',15808,initial[0x400:0x480])
     interaction=bytearray(3840);interaction[y*64+x]=slot+1;put('SPIRAM',11840,interaction)
     groups=bytearray(128);groups[slot]=3;put('SPIRAM',15680,groups)
     put('SPIRAM',120236,bytes(3));put('SPIRAM',off['LEVEL_BASE_MAP'],bytes(3840))
     write('door_group',3);write('door_cursor',slot);write('player_transition',0)
     api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('HealthTick')
     actual=api.memory('SRAM',(sym['s240_cache']&4095)+520+14,1)[0]
     assert actual==mem[0x6e],(kind,x,y,actual,mem[0x6e])
     assert api.memory('SPIRAM',15808+slot,1)==b'\0'
     # Both sides of the horizontal seam must receive actual wall art.
     tiles=api.memory('SPIRAM',off['LEVEL_BASE_MAP'],3840)
     for dx in (-2,0,2):
      for dy in (-2,0,2):
       xx=(x+dx)&63;yy=y+dy
       if (dx or dy) and 0<=yy<60:assert tiles[yy*64+xx],(kind,x,y,xx,yy,'missing art')
     cases.append(dict(kind=kind,x=x,y=y,draws=actual))
     api.command('STEP_INTO');run('MonstersTick')
  report=dict(passed=True,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='ROM/AVR wall removal: four wall kinds at both horizontal seams, top/bottom edges and interior; redraw counts and visible neighbor art.')
  (ROOT/'build/wall-wrap2538-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'ROM/AVR wrapped wall cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
