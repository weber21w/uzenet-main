"""Kind25 state-machine regression against the original ROM."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/slime-native';d.mkdir(exist_ok=True)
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
  sp=api.command('READ_REGS')['sp'];pc=sym['Slime']//2
  put('SRAM',sp+1,pc.to_bytes(2,'big'));api.command('WRITE_REG R24 1');api.command('STEP_INTO');run('Slime')
  api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  pointer=(sym['s240_pair_lut']&4095)+200;cache=sym['s240_cache']&4095
  import sys,hashlib
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list((ROOT/'build/move4461/probe-8723.cpu').read_bytes());cases=[]
  slot=90;x=y=20
  write('player_count',1);write('player_invulnerable',0);write('monster_active',1)
  for case in (-2,-1,0,*range(8,32),128,129,140):
   state=max(case,0)
   for hero in range(4):
    for near in (False,True):
     px,py=(166,166) if near else (240,200)
     phase=0x1234+hero*256;pad=2;desired=4 if near else 1;distance=(px//2-80)+(py//2-80)
     mem=original.copy();mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128;mem[0x300:0x380]=[0]*128
     mem[0x10a]=slot;mem[0x400+slot]=25;mem[0x480+slot]=80;mem[0x500+slot]=80;mem[0x580+slot]=state;mem[0x600+slot]=0
     mem[0x75]=mem[0x73]=slot;mem[0x76]=0;mem[0x81]=desired;mem[0x82]=distance;mem[0x93]=255 if case==-2 else 56 if case==-1 else 0;mem[0x65]=42;mem[6]=phase>>8;mem[5]=phase&255;mem[0x9d]=pad;mem[0x9e]=0;mem[0xa6]=hero;mem[0xac]=0
     mem[0xb2]=1000&255;mem[0xb4]=1000>>8;mem[0xa7]=128;mem[0xaa]=0
     cpu=MPU(memory=mem);cpu.pc=0x95b4;cpu.y=slot;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
     for _ in range(20000):
      if cpu.pc==0x7fff:break
      cpu.step()
     else:raise AssertionError(('ROM did not return',hex(cpu.pc)))
     # Native SRAM caches used by object linking and the shared scheduler.
     put('SRAM',cache,bytes([128])*64);put('SRAM',cache+256,bytes([128])*64)
     cols=bytearray([128]*32);cols[10]=slot;put('SRAM',cache+768,cols)
     put('SRAM',cache+512+8+5,bytes([42]));put('SRAM',cache+1280+slot-64,bytes([80]));put('SRAM',cache+1792+slot-64,bytes([0]))
     terrain=bytearray([255 if case==-2 else 0]*128)
     if case==-1:terrain[18//2*4+20//16]|=1<<((20//2)&7)
     put('SPIRAM',97088+0x300,terrain);put('SPIRAM',97088+0x400,bytes(128));put('SPIRAM',97088+0x400+slot,b'\x19')
     put('SPIRAM',92224,bytes(3840));put('SPIRAM',96064,bytes(1024))
     actor=struct.pack('<6BH',x,y,25,8,state,1,0);put('SRAM',pointer,actor);put('SPIRAM',96064+slot*8,actor)
     write('player_px',px,2);write('player_py',py,2);write('player_class',hero);write('player_health',1000,2);write('game_frame',phase,2);write('previous',64,2);write('player2_buttons',0,2)
     put('SRAM',sp+1,pc.to_bytes(2,'big'))
     for reg,value in ((24,slot),(22,pointer&255),(23,pointer>>8)):api.command(f'WRITE_REG R{reg} {value}')
     api.command('STEP_INTO');run('Slime')
     actual=list(struct.unpack('<6BH',api.memory('SPIRAM',96064+slot*8,8)));health=read('player_health',2)
     expected=[mem[0x480+slot]//4,mem[0x500+slot]//4,mem[0x400+slot],mem[0x81],mem[0x580+slot],mem[0x600+slot]]
     assert actual[:3]==expected[:3],(state,hero,near,actual,expected)
     if actual[2]:assert actual[3:5]+[actual[6]]==expected[3:],(state,hero,near,actual,expected)
     assert health==mem[0xb2]+256*mem[0xb4],(state,hero,near,health,mem[0xb2]+256*mem[0xb4])
     cases.append(dict(obstruction=mem[0x93],state=state,hero=hero,near=near,actual=actual,health=health))
     api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,scope='Original $95b4 versus compiled AVR: movement stages, contact entry, continuation, expiry and leaving range, all four heroes.')
  (ROOT/'build/slime-reference-tests.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',len(cases),'kind25 ROM/native cases')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
