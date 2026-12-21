"""Starting-center pickups with adjacent melee versus original NES dispatch."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/key15612/contact-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  original=list(next((ROOT/'build/key15612').glob('probe-15611-c49a-*.cpu')).read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  cases=[];slot=9
  for hero,upgrade,kind,hp,recovering,(px,py,pad,buttons),item in itertools.product(range(4),(0,4),(31,),(1,3),(False,),((416,32,2,64),),(46,48,51,53,64,65,66,67,68,69)):
   mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x300:0x380]=[0]*128;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
   mem[0x400]=73;mem[0x480]=px//2;mem[0x500]=py//2;mem[0x21]=mem[0x23]=0
   mem[0x400+slot]=kind;mem[0x480+slot]=200;mem[0x500+slot]=16;mem[0x580+slot]=hp;mem[0x600+slot]=9;mem[0x119]=slot
   mem[0x11a]=0;mem[0x380]=10;mem[0x400+10]=item;mem[0x480+10]=208;mem[0x500+10]=16;mem[0x380+10]=128;mem[0x300+10]=0;mem[0x65]=38;mem[0x380+38]=128;mem[0x75]=0;mem[0xa6]=hero;mem[0xa7]=128;mem[0xac]=upgrade;mem[0xaa]=0
   mem[0x9d]=pad;mem[0x9e]=mem[0x9f]=mem[0xa0]=0;mem[4]=0;mem[0xf]=128 if recovering else 0;mem[0x10]=0;mem[0x1b]=4 if recovering else 0;mem[0x600]=0
   mem[0xae]=0;mem[0xb2]=100;mem[0xb4]=0;mem[0x5f:0x63]=[40,0,40,0];mem[0x6e]=mem[0x6f]=0
   put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
   for base in (88384,11840,92224):put('SPIRAM',base,bytes(3840))
   records=bytearray(1024)
   if kind in (19,22,28,31):struct.pack_into('<6BH',records,slot*8,50,4,kind,0,hp,1,9)
   else:
    for row in (20,21):
     put('SPIRAM',88384+row*64+20,bytes([1,1]));put('SPIRAM',11840+row*64+20,bytes([slot+1,slot+1]))
   put('SPIRAM',96064,records)
   for name,value,size in (('player_count',1,1),('player_class',hero,1),('player_upgrades',upgrade,1),('player_health',100,2),('player_px',px,2),('player_py',py,2),('player_x',px//8,1),('player_y',py//8,1),('player_repellent',0,1),('player_enabled',1,1),('player_attack',10 if recovering else 0,1),('interaction_work',0,1),('player_keys',0,1),('player_bombs',0,1),('player_treasure',0,1),('player_teleport',0,1),('player_transition',0,1),('player_exit',0,1),('player_notice',0,1),('player_dirty',0,1),('player_invulnerable',0,1),('game_frame',mem[5]+256*mem[6],2)):
    write(name,value,size)
   mem[0xb0]=0
   mem[0xc248]=mem[0xc9b9]=0x60
   cpu=MPU(memory=mem);cpu.pc=0xc49a;cpu.x=0;cpu.sp=253
   for _ in range(100000):
    if cpu.pc==0xc4b6:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('PlayerTick',((24,buttons),(25,0),(22,0)))
   actual=(read('player_px',2),read('player_py',2));expected=(mem[0x480]*2+(mem[0x23]>>7),mem[0x500]*2+(mem[0x21]>>7))
   call('NesCache',((24,0),))
   kinds=api.memory('SPIRAM',15808,128)
   actual+=(read('player_keys'),read('player_bombs'),kinds[9],kinds[10],api.memory('SPIRAM',97088+0x65,1)[0])
   expected+=(mem[0xae],mem[0xb0],mem[0x409],mem[0x40a],mem[0x65])
   case=dict(item=item,hero=hero,upgrade=upgrade,kind=kind,hp=hp,recovering=recovering,pad=pad,actual=actual,expected=expected)
   assert actual==expected,case
   cases.append(case)
  report=dict(passed=True,cases=len(cases),scope='Original full player dispatch versus PlayerTick: pickup with adjacent generator, four heroes, speed equipment, lethal/nonlethal melee, keys, treasure, potion and equipment.',binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
