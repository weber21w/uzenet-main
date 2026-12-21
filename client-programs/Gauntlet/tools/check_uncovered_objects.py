"""Previously uncovered enemy and pickup behavior versus original ROM instructions."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/'build/object-audit/native';d.mkdir(parents=True,exist_ok=True)
 for pattern in ('GAUNT128.UZE','LVL000.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 shutil.copy2(FIRMWARE/'GAUNT128.UZE',d/'GAUNT128.UZE')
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
  sym={v[2]:int(v[0],16) for line in (FIRMWARE/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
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
  import hashlib,struct,itertools
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/levels/078.cpu').read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def oracle(m,pc,a=0,x=0,y=12):
   cpu=MPU(memory=m);cpu.pc=pc;cpu.a=a;cpu.x=x;cpu.y=y;cpu.sp=253;m[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if cpu.pc==0x7fff:return
    cpu.step()
   raise AssertionError(hex(cpu.pc))
  def fixture(kind,hp=3):
   m=original.copy();m[0x100:0x120]=[128]*32;m[0x300:0x380]=[0]*128;m[0x380:0x400]=[128]*128
   m[0x400:0x480]=[0]*128;m[0x600:0x680]=[0]*128
   m[0x10a]=12;m[0x40c]=kind;m[0x48c]=m[0x50c]=80;m[0x58c]=hp
   m[0x73]=m[0x75]=12;m[0x76]=0;m[0x65]=60;m[0x6e]=m[0x6f]=0
   m[0xa5]=0;m[0xa6]=2;m[0xa7]=128;m[0xaa]=m[0xac]=m[0xf]=m[0xc6]=0;m[5]=0
   m[0xb2]=232;m[0xb4]=3
   return m
  pointer=(sym['s240_pair_lut']&4095)+200
  def install(m):
   put('SPIRAM',97088,bytes(m[:2048]));put('SPIRAM',15808,bytes(m[0x400:0x480]));call('NesCache',((24,1),))
   put('SPIRAM',96064,bytes(1024));put('SPIRAM',92224,bytes(3840));put('SPIRAM',11840,bytes(3840))
   record=struct.pack('<6BH',20,20,m[0x40c],0,m[0x58c],1,0)
   put('SPIRAM',96064+12*8,record);put('SRAM',pointer,record)
   for n,v,z in [('player_px',m[0x480]*2,2),('player_py',m[0x500]*2,2),('player_health',1000,2),('player_class',2,1),('player_upgrades',m[0xac],1),('player_repellent',0,1),('player_invulnerable',0,1),('player_count',1,1),('player_enabled',1,1),('game_frame',0,2),('interaction_work',0,1)]:write(n,v,z)
  cases=[]
  for flags,target,wall in itertools.product((0,2,32,34),((56,80),(104,104),(84,84),(80,80)),(False,True)):
   m=fixture(23);m[0xc6]=flags;m[0x480],m[0x500]=target
   if wall:m[0x300+10*4+1]=1<<1
   install(m);oracle(m,0x8fc0)
   call('Move',((24,12),(22,pointer&255),(23,pointer>>8)));call('NesCache',((24,0),))
   record=api.memory('SPIRAM',96064+12*8,8);native=api.memory('SPIRAM',97088,2048)
   expected=(m[0x48c],m[0x50c],m[0x60c],m[0x6e],m[0xb2]+256*m[0xb4])
   actual=(record[0]*4,record[1]*4,native[0x60c],native[0x6e],read('player_health',2))
   assert actual==expected,(flags,target,wall,actual,expected)
   cases.append(dict(type='kind23-movement-contact',flags=flags,target=target,wall=wall))
  for strength,hero,armour in itertools.product((1,2,3),range(4),(0,32)):
   m=fixture(23,strength);m[0x480]=m[0x500]=84;m[0xa6]=hero;m[0xac]=armour
   install(m);write('player_class',hero);oracle(m,0x8fc0)
   call('Move',((24,12),(22,pointer&255),(23,pointer>>8)))
   assert read('player_health',2)==m[0xb2]+256*m[0xb4],('contact',strength,hero,armour)
   cases.append(dict(type='strong-grunt-damage',strength=strength,hero=hero,armour=armour))
  for frame,pending in itertools.product(range(4),(0,9,10,15)):
   m=fixture(72,frame);m[0x6e]=pending;install(m)
   tail=bytes(m[a+m[0xbbd8]+f] if a!=0xb942 else m[a+m[0xbbd8]+f]&3 for f in range(8) for a in (0xb54e,0xb62b,0xb708,0xb7e5,0xb942))
   put('SPIRAM',97408,tail)
   oracle(m,0x9038)
   call('DragonTail',((24,12),));call('NesCache',((24,0),))
   native=api.memory('SPIRAM',97088,2048)
   actual=tuple(native[a] for a in (0x48c,0x58c,0x60c,0x6e))
   expected=tuple(m[a] for a in (0x48c,0x58c,0x60c,0x6e))
   assert actual==expected,('tail',frame,pending,actual,expected)
   if pending<10:
    for side in range(2):
     f=((frame+1)&3)+side*4;x=18+side*2
     for row in range(2):
      refs=api.memory('SPIRAM',4128+(20+row)*64+x,2)
      assert refs==tail[f*5+row*2:f*5+row*2+2],('tail tiles',frame,side,row,list(refs))
   cases.append(dict(type='dragon-tail',frame=frame,pending=pending))
  for kind,count in itertools.product((51,52,53,75),(0,9,10,11)):
   m=fixture(kind);m[0xae]=m[0xb0]=count;m[0xac]=count&1;m[0x480]=m[0x500]=80
   install(m);write('player_keys',count);write('player_bombs',count)
   oracle(m,0x8204,x=kind,y=12)
   call('Touch',((24,13),));call('NesCache',((24,0),))
   native=api.memory('SPIRAM',97088,2048)
   actual=(read('player_keys'),read('player_bombs'),read('player_upgrades'),native[0x40c])
   expected=(m[0xae],m[0xb0],m[0xac],m[0x40c])
   assert actual==expected,(kind,count,actual,expected)
   cases.append(dict(type='pickup',kind=kind,count=count))
  m=fixture(75);m[0x480]=72;m[0x500]=80;install(m)
  for row in range(2):
   put('SPIRAM',88384+(20+row)*64+20,bytes((1,1)))
   put('SPIRAM',11840+(20+row)*64+20,bytes((13,13)))
  call('PlayerObstruction',((24,160),(25,0),(22,160),(23,0)))
  regs=api.command('READ_REGS')['regs'];assert regs[24]==regs[25]==0,'Kind 75 must be walk-over equipment'
  cases.append(dict(type='kind75-walkover'))
  report=dict(passed=True,cases=cases,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),scope='Native kind-23 movement, contact, speed masks and blocked paths; capped pickups and kind-75 equipment, compared with original ROM instructions.')
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'uncovered-object cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
