"""Password-state generation compared with the original ROM."""
import json,socket,struct,subprocess,time,shutil,sys
from check_emulator import Api,ROOT
OUT=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'default')

def main():
 d=ROOT/'build/password-native';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  enabled=sym['gauntlet_passwords']
  assert 'password_key' in sym
  off=json.loads((OUT/'level1.json').read_text())['regions']
  off['LEVEL_INTERACTION']=11840
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('FireballsTick')
  sp=api.command('READ_REGS')['sp'];pc=sym['PlayerResults']//2
  put('SRAM',sp+1,pc.to_bytes(2,'big'));api.command('WRITE_REG R24 1');api.command('STEP_INTO');run('PlayerResults')
  api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  import sys,hashlib,random
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/selector-results4631/writer-8a0e.cpu').read_bytes());cases=[]
  rng=random.Random(4631)
  inputs=[(3,12,1,1,13,22)]
  inputs += [(hero,treasure,keys,bombs,level,key) for hero in range(4) for treasure,keys,bombs,level,key in ((0,0,0,4,0),(12,1,1,13,22),(255,10,10,19,31),(256,2,3,24,1),(8191,10,0,78,17),(9999,0,10,99,30))]
  inputs += [(rng.randrange(4),rng.randrange(10000),rng.randrange(11),rng.randrange(11),rng.randrange(4,100),rng.randrange(32)) for _ in range(71)]
  inputs=[(*case,upgrade) for case in inputs for upgrade in (0,2,63)]
  write('player_count',1);write('player_rank',0);write('player_exit',1)
  for hero,treasure,keys,bombs,level,key,upgrade in inputs:
   mem=original.copy();mem[0xa6]=hero;mem[0xa8]=level;mem[0xac]=upgrade;mem[0xae]=keys;mem[0xb0]=bombs;mem[0xb6]=treasure&255;mem[0xb8]=treasure>>8;mem[0xd8]=key
   cpu=MPU(memory=mem);cpu.pc=0x89a5;cpu.x=0;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(3000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(('ROM did not return',hex(cpu.pc)))
   for name,value,size in (('player_upgrades',upgrade,1),('player_class',hero,1),('player_treasure',treasure,2),('player_keys',keys,1),('player_bombs',bombs,1),('gauntlet_level_request',level,1)):write(name,value,size)
   if enabled:write('password_key',key,1)
   else:put('SPIRAM',120196,bytes([165])*16)
   put('SRAM',sp+1,pc.to_bytes(2,'big'));api.command('WRITE_REG R24 0');api.command('STEP_INTO');run('PlayerResults')
   contents=api.memory('SPIRAM',120196,16)
   if not enabled:assert contents==bytes([165])*16
   actual=list(contents[::2]);expected=mem[0xc8:0xd8:2] if enabled else [165]*8
   assert actual==expected,(hero,treasure,keys,bombs,level,key,actual,expected)
   cases.append(dict(hero=hero,upgrades=upgrade,treasure=treasure,keys=keys,bombs=bombs,level=level,key=key,symbols=actual))
   api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  report=dict(passed=True,passwords=bool(enabled),binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='Enabled: AVR PlayerResults versus ROM password encoder. Disabled: clue key retained and all sixteen encoded SPI bytes untouched across the same hero/inventory/equipment cases.')
  (ROOT/f'build/password-reference-tests-{enabled}.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'password cases; enabled=',enabled)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
