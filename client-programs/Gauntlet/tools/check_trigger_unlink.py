"""Trigger unlinking at activation, independently compared with original ROM."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/trigger1851-avr';d.mkdir(exist_ok=True)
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
  reference=(ROOT/'build/tas/reference.ram').read_bytes()[1835*2048:1836*2048]
  cases=[]
  def linked(read_byte):
   slot=read_byte(0x10e);seen=[]
   while slot<128:
    assert slot not in seen
    seen.append(slot);slot=read_byte(0x380+slot)
   return 71 in seen
  def cached(a):
   if a<256:return api.memory('SRAM',(sym['s240_cache']&4095)+520+a-0x60,1)[0]
   page=3 if a<0x120 else 2*((a>>8)-3)+((a>>6)&1)
   offset=a&31 if a<0x120 else a&63
   return api.memory('SRAM',(sym['s240_cache']&4095)+page*256+offset,1)[0]
  for kind in (10,11,12):
   for active in (False,True):
    mem=rom.copy();mem[:2048]=reference;mem[0x447]=kind
    mem[0x6a]=42 if active else 128;mem[0x5c+kind]=42
    initial=bytes(mem[:2048]);head=mem[0x65];draws=mem[0x6e]
    c=MPU(memory=mem);c.pc=0x85b6;c.y=71;c.x=0;c.sp=0xfd;mem[0x1fe:0x200]=[254,127]
    for _ in range(10000):
     if c.pc==0x7fff:break
     c.step()
    else:raise AssertionError(hex(c.pc))
    assert linked(lambda a:mem[a])==active and mem[0x447]==kind and mem[0x65]==head and mem[0x6e]==draws
    put('SPIRAM',97088,initial);put('SPIRAM',15808,initial[0x400:0x480])
    groups=bytearray(128);groups[71]=groups[42]=3;put('SPIRAM',15680,groups)
    write('door_group',3 if active else 0);write('door_cursor',0)
    write('player_px',216,2);write('player_py',408,2);write('player_x',27);write('player_y',51)
    write('player_health',1000,2);write('health_clock',59);write('player_attack',0);write('player_transition',0)
    api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('PlayerTick')
    regs=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
    api.command('STEP_INTO');api.command(f'RUN_TO {ret}');api.wait()
    assert linked(cached)==active,(kind,active)
    assert api.memory('SPIRAM',15808+71,1)[0]==kind
    assert cached(0x65)==head and cached(0x6e)==draws
    cases.append(dict(kind=kind,already_active=active,linked=active,kind_retained=True,free_list_unchanged=True,draw_queue_unchanged=True))
    run('gauntlet_frame_ready');api.command('STEP_INTO');run('MonstersTick')
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,
              scope='Original $85b6 and compiled PlayerTick: three trigger kinds unlink without freeing or redrawing; already-active chain controls retain collision links.')
  (ROOT/'build/trigger1851-avr.json').write_text(json.dumps(report,indent=2)+'\n')
  print('Passed',len(cases),'ROM/AVR trigger activation cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
