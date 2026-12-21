"""Native SFX decoding matches original streams after SPI relocation."""
import json,socket,struct,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def main():
 d=ROOT/'build/spi-sfx-native';d.mkdir(exist_ok=True)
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
  sp=api.command('READ_REGS')['sp']
  def invoke(name,arg=0):
   put('SRAM',sp+1,(sym[name]//2).to_bytes(2,'big'));api.command(f'WRITE_REG R24 {arg}')
   api.command('STEP_INTO');run(name);api.command('WRITE_MEM IO 93 '+str(sp&255)+' '+str(sp>>8))
  invoke('GameSound',1)
  from sfx_storage import streams,SPI
  sources={int(k):v for k,v in json.loads((ROOT/'tools/sfx_source.json').read_text()).items()}
  def frames(data,mask):
   i=0;state=bytearray(8);out=[]
   while data[i]:
    duration,changed=data[i:i+2];i+=2
    for c in range(4):
     if changed&(1<<c):
      if mask&(1<<c):state[4 if c==3 else 0:8 if c==3 else 4]=data[i:i+4]
      i+=4
    out.extend([bytes(state)]*duration)
   return out
  cases=[]
  for n,data in streams().items():
   mask=9 if n==0x22 else 8 if n in (0x17,0x1b,0x1c,0x15,0x24) else 1
   expected=frames(sources[n],mask);assert expected==frames(data,mask)
   if n in SPI:assert api.memory('SPIRAM',SPI[n][1],len(data))==data
   invoke('GameAudioTick',n)
   for frame,target in enumerate(expected):
    invoke('GameAudioTick',0)
    actual=api.memory('SRAM',sym['effect_state'],8)
    assert actual==target,(hex(n),frame,list(actual),list(target))
   invoke('GameAudioTick',0);assert read('game_sfx')==0
   cases.append(dict(id=n,frames=len(expected),spi=n in SPI))
   invoke('GameSound',1)
  # Exercise the actual collision callers as well as the decoder: a shared
  # Damage cue previously made projectile impacts sound like melee attacks.
  slot=8;ram=off['LEVEL_NES_RAM']
  def target(kind):
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
   put('SPIRAM',ram+0x100,bytes([128])*32)
   put('SPIRAM',ram+0x380,bytes([128])*128)
   put('SPIRAM',ram+0x400,bytes(128))
   put('SPIRAM',ram+0x100+10,bytes([slot]))
   put('SPIRAM',ram+0x480+slot,bytes([80]))
   put('SPIRAM',ram+0x500+slot,bytes([48]))
   put('SPIRAM',off['LEVEL_BLOCKED'],bytes(3840))
   put('SPIRAM',11840,bytes(3840))
   put('SPIRAM',off['LEVEL_ACTORS']+slot*8,struct.pack('<6BH',20,12,kind,0,3,1,0))
   put('SPIRAM',ram+0x400+slot,bytes([kind]))
   put('SPIRAM',15808+slot,bytes([kind]))
   write('player_class',3);write('player_count',1);write('player_enabled',1);write('monster_work_limit',0)
   write('player_px',144,2);write('player_py',96,2)
  def update(buttons):
   api.command('STEP_INTO');run('MonstersTick')
   api.command(f'WRITE_REG R24 {buttons&255}');api.command(f'WRITE_REG R25 {buttons>>8}')
   run('gauntlet_frame_ready')
  target(19)
  for _ in range(6):update(256|128)
  assert read('game_sfx')==0x17,(read('game_sfx'),list(api.memory('SRAM',sym['shots'],6)))
  assert api.memory('SPIRAM',off['LEVEL_ACTORS']+slot*8+4,1)==b'\2'
  target(19);update(128);assert read('game_sfx')==0x1b
  for kind,expected in ((19,0x17),(20,0)):
   target(kind);write('player_py',80,2)
   put('SPIRAM',120160,struct.pack('<HHBB',166,102,2,1)+bytes(30))
   update(0);assert read('game_sfx')==expected,(kind,read('game_sfx'))
  import hashlib
  report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),cases=cases,impact_dispatch=dict(player_projectile=0x17,melee=0x1b,enemy_projectile=0x17,same_family_absorption='silent'),scope='Every decoded frame of every exported SFX matches the ROM-derived streams on the borrowed channels; compiled AVR SPI/flash decoders and termination exercised.')
  (ROOT/'build/spi-sfx-tests.json').write_text(json.dumps(report,indent=2)+'\n');print('Passed',sum(c['frames'] for c in cases),'SFX frames')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()
