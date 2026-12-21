"""Six-shot capacity and unchanged demon allocation."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/shot-capacity';d.mkdir(exist_ok=True)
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
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('MonstersInit')
  put('SPIRAM',120160,bytes([91])*36)
  run('FireballsTick')
  assert api.memory('SPIRAM',120160,36)==bytes(36), 'All six slots must clear on room entry'
  state=api.command('READ_REGS');sp=state['sp'];pc=sym['FireballsTick']//2
  write('player_health',0,2);write('player_count',1)
  put('SRAM',sym['s240_cache']+768,bytes([128])*32)
  def invoke(name,args=()):
   target=sym[name]//2
   put('SRAM',sp+1,target.to_bytes(2,'big'))
   for reg,value in args:api.command(f'WRITE_REG R{reg} {value}')
   api.command('STEP_INTO');run(name)
   api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  password=bytes(range(16));put('SPIRAM',120196,password)
  shots=b''.join(struct.pack('<HHBB',88+i*16,88,0,91) for i in range(6))
  put('SPIRAM',120160,shots);invoke('FireballsTick',((24,1),))
  moved=api.memory('SPIRAM',120160,36)
  assert all(struct.unpack_from('<HHBB',moved,i*6)==(88+i*16,90,0,91) for i in range(6))
  walls=bytearray(128)
  for i in range(6):
   x=(88+i*16)//16;y=90//16;walls[y*4+x//8]|=1<<(x%8)
  put('SPIRAM',97088+0x300,walls);invoke('FireballsTick',((24,0),))
  assert all(api.memory('SPIRAM',120165+i*6,1)[0]==0 for i in range(6))
  # Transfer control through a normal AVR return to probe demon allocation.
  put('SRAM',sp+1,(sym['DemonFire']//2).to_bytes(2,'big'))
  api.command('WRITE_REG R24 1');api.command('STEP_INTO');run('DemonFire')
  api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  pointer=(sym['s240_pair_lut']&4095)+200
  put('SRAM',pointer,struct.pack('<6BH',10,10,20,0,3,1,0))
  write('player_px',160,2);write('player_py',80,2)
  occupied=b''.join(struct.pack('<HHBB',200+i*8,200,0,91) for i in range(4))+bytes(12)
  args=((24,90),(22,pointer&255),(23,pointer>>8),(20,2))
  put('SPIRAM',120160,occupied);invoke('DemonFire',args)
  assert api.memory('SPIRAM',120160,36)==occupied,'Demons must not allocate dragon-reserved capacity'
  put('SPIRAM',120165+3*6,b'\0');invoke('DemonFire',args)
  assert api.memory('SPIRAM',120165+3*6,1)==b'[' and api.memory('SPIRAM',120184,12)==bytes(12)
  # Exercise the compacted serializer through its public entry points.
  invoke('MonstersSave',args)
  write('player_health',4321,2);write('player_keys',7);write('monster_tick',54321,2);write('password_key',0x1e16,2)
  put('SPIRAM',120160,shots)
  invoke('MonstersLoad')
  write('player_health',1,2);write('player_keys',0);write('monster_tick',0,2);write('password_key',0,2)
  invoke('MonstersLoad')
  assert (read('player_health',2),read('player_keys'),read('monster_tick',2))==(4321,7,54321)
  assert api.memory('SPIRAM',120160,36)==shots
  assert read('password_key',2)==0x1e16 and api.memory('SPIRAM',120196,16)==password
  # Existing UART snapshot tail covers the expanded pool without new blocks.
  snapshot_end=120000+30592-(7680+4224+16384+2048)
  assert 120160+36<=snapshot_end and 120160+36<=120224
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),slots=6,demon_limit=4,initialization=True,movement=True,wall_collision=True,demon_allocation=True,state_save_load=True,snapshot_end=snapshot_end,scope='Compiled AVR six-slot initialization, simultaneous movement/collision, unchanged four-slot demon allocation and state save/load. Snapshot range audited; full UART pair and dragon AI not tested.')
  (ROOT/'build/shot-capacity.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
