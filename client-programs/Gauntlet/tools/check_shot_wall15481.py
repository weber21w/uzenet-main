"""Diagnostic: compare the five interrupted-scan actions from captured NES states."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/scan15481/projectile-probe-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  import hashlib,struct
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  counts={};timing={}
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  pack=(OUT/'LVL043.DAT').read_bytes();put('SPIRAM',0,pack)
  differences=[]
  for kind,wall_state,free,corner in [(k,h,f,c) for k,states in ((4,(0,3,31,56)),(5,(1,2,3))) for h in states for f in (0,1,2) for c in (0,1,2)]:
   mem=list((ROOT/'build/scan15481/probe-15478-c4d5-11.cpu').read_bytes())
   mem[0x43b]=kind;mem[0x5bb]=wall_state
   if free==0:mem[0x65]=128
   elif free==1:mem[0x380+mem[0x65]]=128
   if corner:mem[0x4a]=232
   if corner==2:mem[0x34f]|=32
   records=bytearray(1024)
   for i in range(128):
    actor_kind=mem[0x400+i];hp=mem[0x580+i]
    if actor_kind in (3,18,19,20,22,24,25,26) or 28<=actor_kind<=42:
     struct.pack_into('<6BH',records,i*8,mem[0x480+i]//4,mem[0x500+i]//4,actor_kind,0,hp,1,mem[0x600+i])
   put('SPIRAM',96064,records);put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',97088+0x34f,bytes([mem[0x34f]|16]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));put('SPIRAM',15936,bytes(mem[0x580:0x600]));call('NesCache',((24,1),))
   for name,value,size in (('player_px',mem[0x480]*2,2),('player_py',mem[0x500]*2,2),('player_count',1,1),('player_class',3,1),('player_health',511,2),('player_invulnerable',0,1),('player_upgrades',54,1),('player_repellent',0,1),('interaction_work',0,1),('exit_next',0,1),('game_frame',mem[5]+mem[6]*256,2)):
    write(name,value,size)
   put('SRAM',cache+512+56,bytes([mem[0x5f]]))
   shots=bytearray(36)
   for i in range(4):
    j=i+4
    struct.pack_into('<HHBB',shots,i*6,mem[0x43+j]*2,mem[0x4d+j]*2,mem[0x25+j],mem[0x2f+j]+1 if mem[0x39+j]<128 else 0)
   put('SPIRAM',120160,shots)
   mem[0xc248]=mem[0xc9b9]=0x60
   cpu=MPU(memory=mem);cpu.pc=0xb0d6;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(200000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('FireballsTick',((24,0),));call('NesCache',((24,0),))
   state=api.memory('SPIRAM',97088,2048)
   mismatch=[(hex(a),state[a],mem[a]) for a in [0x65,0x6e]+list(range(0x400,0x480)) if state[a]!=mem[a]]
   print('case',kind,wall_state,free,corner,'differences',mismatch,flush=True)
   assert not mismatch,(kind,wall_state,free,corner,mismatch)
   assert read('exit_next')==(mem[0x6a]+1 if mem[0x6a]<128 else 0),(kind,wall_state,free,corner,'deferred wall')
   if kind==5 and not mem[0x5bb]&128:
    assert api.memory('SPIRAM',15936+59,1)[0]==mem[0x5bb],(wall_state,corner,'wall strength')
   native_shots=api.memory('SPIRAM',120160,36)
   assert [bool(native_shots[i*6+5]) for i in range(4)]==[mem[0x3d+i]<128 for i in range(4)],(kind,wall_state,free,corner,'shot termination')
   differences.append(dict(kind=kind,state=wall_state,free=free,corner=corner))
  counts['cases']=differences
  counts['scope']='Original full projectile collision pass versus native enemy shots hitting hidden/breakable walls, with empty, final-slot and ordinary free lists.'
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()


