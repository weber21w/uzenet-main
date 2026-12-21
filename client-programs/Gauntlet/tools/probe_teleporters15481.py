"""Diagnostic: compare the five interrupted-scan actions from captured NES states."""
import json,socket,subprocess,time,shutil,sys
import check_emulator
from check_emulator import Api,ROOT
OUT=ROOT/'default'
FIRMWARE=ROOT/sys.argv[1] if len(sys.argv)>1 else OUT
check_emulator.OUT=FIRMWARE

def main():
 d=ROOT/('build/scan15481/teleporter-probe-'+('c' if FIRMWARE!=OUT else 'asm'));d.mkdir(exist_ok=True)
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
  dst=sym['s240_pair_lut']&4095
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  pack=(OUT/'LVL043.DAT').read_bytes();put('SPIRAM',0,pack)
  differences=[]
  for snapshot in sorted((ROOT/'build/scan15481/teleporters').glob('*.cpu')):
   pc=0x8fc0;slot=int(snapshot.stem.split('-')[-1])
   mem=list(snapshot.read_bytes())
   native=bytearray(1024)
   for i in range(128):
    kind=mem[0x400+i];hp=mem[0x580+i]
    if kind in (3,18,19,20,22,24,25,26) or 28<=kind<=42:
     struct.pack_into('<6BH',native,i*8,mem[0x480+i]//4,mem[0x500+i]//4,kind,0,hp,0 if kind==22 and hp&128 else 1,mem[0x600+i])
   put('SPIRAM',96064,native);put('SPIRAM',97088,bytes(mem[:2048]));put('SPIRAM',15808,bytes(mem[0x400:0x480]));call('NesCache',((24,1),))
   for name,value,size in (
    ('player_px',mem[0x480]*2,2),('player_py',mem[0x500]*2,2),('player_x',mem[0x480]//4,1),('player_y',mem[0x500]//4,1),
    ('player_count',1,1),('player_class',mem[0xa6],1),('player_enabled',1,1),('player_health',689,2),('player_invulnerable',0,1),('player_upgrades',mem[0xac],1),('player_repellent',int(bool(mem[0xaa]&2)),1),('game_frame',mem[5]+mem[6]*256,2)):
    write(name,value,size)
   for skip in (0xc248,0xc9b9):mem[skip]=0x60
   cpu=MPU(memory=mem);cpu.pc=pc;cpu.y=slot;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   for _ in range(200000):
    if cpu.pc==0x7fff:break
    cpu.step()
   else:raise AssertionError(hex(cpu.pc))
   call('NativeActor',((24,1 if pc==0x9aab else 0),(22,slot)));call('NesCache',((24,0),))
   actual=api.memory('SPIRAM',96064,1024);state=api.memory('SPIRAM',97088,2048)
   changed=[]
   for i in range(2,128):
    if not actual[i*8+2]:continue
    x,y,k,direction,h,f,t=struct.unpack_from('<6BH',actual,i*8)
    expect=[mem[0x480+i]//4,mem[0x500+i]//4,mem[0x400+i],mem[0x580+i],mem[0x600+i]]
    got=[x,y,k,h,state[0x600+i]]
    if got!=expect:changed.append(dict(slot=i,expected=expect,actual=got))
   q={hex(i):[state[i],mem[i]] for i in (0x65,0x6e,0x6f,0x75,0x85,0x86) if state[i]!=mem[i]}
   result=dict(snapshot=snapshot.name,pc=pc,slot=slot,actors=changed,queue=q);print(result,flush=True);differences.append(result)
   if changed or q:break
  assert all(not r['actors'] and not r['queue'] for r in differences),differences
  counts['probes']=differences
  report=dict(passed=True,**counts,timing=timing,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='timing'}))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()

