"""Native teleport selection and timing versus original ROM."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/teleport-native';d.mkdir(exist_ok=True)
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
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move5576/probe-82c6.cpu').read_bytes());cases=[]
  def rom(entry,source,keys,bombs,phase,camera):
   mem=original.copy();mem[0xae]=keys;mem[0xb0]=bombs;mem[5]=phase;mem[0x5f]=camera[0];mem[0x61]=camera[1]
   mem[0x70]=mem[0x480+source];mem[0x71]=mem[0x500+source];mem[0x73]=source;mem[0x76]=0
   cpu=MPU(memory=mem);cpu.pc=entry;cpu.x=0;cpu.y=source;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(20000):
    if cpu.pc==0x7fff:return cpu.a
    cpu.step()
   raise AssertionError('ROM portal routine did not return')
  for camera in ((99,79),(70,40),(130,90)):
   for keys,bombs in ((0,0),(1,0),(9,9)):
    for phase in (152,153):
     for source in (35,36,45):
      mem=bytearray(original[:2048]);mem[0x5f]=camera[0];mem[0x61]=camera[1]
      put('SPIRAM',97088,mem);call('NesCache',((24,1),));put('SRAM',cache+568,bytes([camera[0]]))
      write('player_keys',keys);write('player_bombs',bombs);write('game_frame',phase,2)
      for fn,entry in (('PortalExits',0xa003),('PortalTarget',0x8520)):
       expected=rom(entry,source,keys,bombs,phase,camera)
       call(fn,((24,source),));actual=api.command('READ_REGS')['regs'][24]
       assert actual==expected,(fn,source,keys,bombs,phase,camera,expected,actual)
       cases.append(dict(function=fn,source=source,keys=keys,bombs=bombs,phase=phase,camera=camera,result=actual))
  put('SPIRAM',97088,bytes(original[:2048]));call('NesCache',((24,1),));put('SRAM',cache+568,bytes([original[0x5f]]))
  write('player_px',320,2);write('player_py',280,2);write('player_keys',1);write('player_bombs',1);write('player_attack',0);write('player_teleport',0);write('game_frame',152,2)
  rows=[json.loads(s) for s in (ROOT/'build/tas/reference.jsonl').read_text().splitlines()]
  timeline=[]
  for tick in range(92):
   bits=rows[5575+tick]['input'];mask=sum(native for nes,native in ((128,256),(64,1),(32,4),(16,8),(8,16),(4,32),(2,64),(1,128)) if bits&nes)
   call('TeleportTick',((24,mask&255),(25,mask>>8),(22,0)))
   timeline.append(dict(update=5576+tick,x=read('player_px',2),y=read('player_py',2),timer=read('player_attack'),state=read('player_teleport')))
  assert timeline[0]['state']==37 and timeline[0]['timer']==58,timeline[0]
  assert timeline[30]['x']==400 and timeline[30]['y']==224 and timeline[30]['state']==255,timeline[30]
  write('player_teleport',37);write('player_attack',58)
  call('PlayerSwap');write('player_teleport',255);write('player_attack',59);call('PlayerSwap')
  assert (read('player_teleport'),read('player_attack'))==(37,58)
  call('PlayerSwap');assert (read('player_teleport'),read('player_attack'))==(255,59);call('PlayerSwap')
  canary=bytes(range(64));put('SPIRAM',120160,canary)
  call('MonstersSave');write('player_teleport',0);call('PlayerSwap');write('player_teleport',0);call('PlayerSwap');call('MonstersLoad')
  assert (read('player_teleport'),read('player_attack'))==(37,58)
  call('PlayerSwap');assert (read('player_teleport'),read('player_attack'))==(255,59);call('PlayerSwap')
  assert api.memory('SPIRAM',120160,64)==canary
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,timeline=timeline,two_player_swap=True,snapshot_persistence=True,snapshot_canary=True,scope='108 original-ROM/native portal exit-mask and destination probes, plus departure/arrival timeline. Full replay checks actual inputs and actors.')
  (ROOT/'build/teleport-native.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'portal probes')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
