"""Native AVR foreground helpers and speed-adjusted melee recovery."""
import json,socket,subprocess,time,shutil
from check_emulator import Api,ROOT
OUT=ROOT/'default'

def check_replay(continuation):
 samples={c['update']:c for c in continuation}
 return all(i in samples and not samples[i]['differences'] for i in (13176,13177)) and samples[13176]['actual']['y']==96 and samples[13177]['actual']['y']==92 and samples[13177]['actual']['keys']==3

def main():
 d=ROOT/'build/foreground13177-native';d.mkdir(exist_ok=True)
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
  import hashlib,itertools,random,sys
  sys.path.insert(0,str(ROOT/'build/python'))
  from py65.devices.mpu6502 import MPU
  original=list(next((ROOT/'build/move13177').glob('probe-*-8c30-*.cpu')).read_bytes())
  def write(n,v,z=1):put('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  scratch=sym['s240_pair_lut']&4095
  counts={}
  # Both contact dispatches use the ROM's shared $8b80 timer rule.
  for hero,equipment,contact in itertools.product(range(4),range(8),('BumpObject','BumpMonster')):
   mem=original.copy();mem[0xa6]=hero;mem[0xac]=equipment
   cpu=MPU(memory=mem);cpu.x=0;cpu.pc=0x8b80;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
   while cpu.pc!=0x7fff:cpu.step()
   for name,value in (('player_class',hero),('player_upgrades',equipment),('player_attack',0),('player_firing',0),('interaction_work',0),('player_keys',0)):
    write(name,value)
   put('SPIRAM',15808+21,b'\x2f')
   put('SPIRAM',96064+21*8,bytes([16,16,3,0,1,0,0,0]))
   call(contact,((24,22),))
   assert read('player_attack')==18,(hero,equipment,contact,cpu.a,read('player_attack'))
   duration=cpu.a
   mem[0x76]=0;mem[0xf]=128;mem[0x1b]=7;mem[0x600]=duration-1
   # Complete the ROM's actual nine-stage dispatch, including the timer
   # that remains after the last stage clears melee mode.
   ready=None
   for tick in range(1,20):
    if not mem[0xf] and not mem[0x600]:ready=tick;break
    cpu=MPU(memory=mem);cpu.pc=0x8c21;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
    if mem[0xf]:
     while cpu.pc!=0x7fff:cpu.step()
    if mem[0x600]:mem[0x600]-=1
   assert ready==9*duration,(hero,equipment,ready,duration)

   # No directional input: the full animation/recovery must expire after
   # nine ROM stages, with the equipment-selected duration of every stage.
   write('player_px',256,2);write('player_py',256,2);write('player_health',9999,2)
   for name in ('player_teleport','player_exit','player_transition','player_count','player_repellent'):
    write(name,0)
   put('SRAM',cache+768,bytes([128])*32);put('SPIRAM',11840,bytes(3840))
   for elapsed in range(1,19):
    call('PlayerTick',((24,0),(25,0),(22,0)))
    assert read('player_attack')==max(0,18-elapsed*(3-duration)),(hero,equipment,contact,elapsed,read('player_attack'))
  counts['melee_rom_cases']=64
  counts['melee_countdown_dispatches']=1152
  # Boundaries, diagonals, and horizontal seam; C predicate is the reference.
  rng=random.Random(13177)
  cases=[(px,py,(px*8+dx)&511,py*8+dy) for px in (0,31,63) for py in (4,) for dx,dy in itertools.product((-16,-15,-12,-8,0,8,12,15,16),repeat=2)]
  cases += [(rng.randrange(64),rng.randrange(60),rng.randrange(512),rng.randrange(480)) for _ in range(64)]
  for px,py,x,y in cases:
   put('SRAM',scratch,bytes([px,py]));ax=px*8-x;ay=abs(py*8-y)
   if ax>255:ax-=512
   if ax< -256:ax+=512
   expected=int(abs(ax)<16 and ay<16 and abs(ax)+ay<24)
   call('ActorOverlap',((24,scratch&255),(25,scratch>>8),(22,x&255),(23,x>>8),(20,y&255),(21,y>>8)))
   actual=api.command('READ_REGS')['regs'][24]
   assert actual==expected,(px,py,x,y,expected,actual)
  counts['overlap_cases']=len(cases)
  for seed in range(8):
   data=bytes((i*73+seed*31)&255 for i in range(512));put('SRAM',cache+1536,data)
   expected=bytearray(data)
   for page in (0,256):
    for i in range(64):expected[page+i]=max(0,expected[page+i]-1)
   call('ActorTimers');assert api.memory('SRAM',cache+1536,512)==expected
  counts['timer_bytes_checked']=4096
  for seed in range(32):
   raw=bytes(rng.randrange(256) for _ in range(16));put('SRAM',scratch+128,raw)
   call('FireballPixels',((24,(scratch+128)&255),(25,(scratch+128)>>8),(22,scratch&255),(23,scratch>>8)))
   expected=bytearray()
   for y in range(8):
    pixels=[14 if raw[y]&(128>>x) else 15 if raw[y+8]&(128>>x) else 0 for x in range(8)]
    expected.extend(pixels[x]*16+pixels[x+1] for x in range(0,8,2))
   assert api.memory('SRAM',scratch,32)==expected
  counts['fireball_tiles']=32
  cells=sym['sprite_cells']&4095
  rows=api.memory('FLASH',sym['s240_map_rows'],50)
  for slot in range(26):
   x=(slot*7)%31;y=(slot*3)%25;pal=slot%4
   data=bytearray([165]*39);put('SRAM',cells,data);write('sprite_count',slot)
   offset=slot+slot//2
   if slot&1:data[offset]=(data[offset]&15)|(x<<4)&255;data[offset+1]=(x>>4)|(y<<1)|(pal<<6)
   else:data[offset]=x|(y<<5)&255;data[offset+1]=(y>>3)|(pal<<2)
   call('SpriteCell',((24,x),(22,y),(20,pal),(18,slot)))
   assert api.memory('SRAM',cells,39)==data,(slot,'packed cell')
   row=int.from_bytes(rows[y*2:y*2+2],'little')
   assert api.memory('SRAM',row+x,1)==bytes([96+slot*4])
   assert read('sprite_count')==slot+1
  counts['sprite_cells']=26
  # Exercise cold loads, repeated raw references, palette changes, expanded
  # tile reuse, invalidation after composition, and wrapped world columns.
  write('cached_x',60);write('cached_y',3);write('sprite_count',0)
  palettes=bytes(rng.randrange(256) for _ in range(64))
  put('SRAM',sym['hero_background']&4095,palettes[:32]);put('SRAM',scratch+160,palettes[32:])
  put('SRAM',scratch+153,bytes(4))
  rawtiles=[bytes(rng.randrange(256) for _ in range(16)) for _ in range(4)]
  saved={r:(r*13+7)&255 for r in [*range(2,18),28,29]}
  bg_cycles=[]
  for slot in range(26):
   x=(60+slot)%64;y=3+slot%25;pal=(slot//3)%4;ref=slot//6%4
   put('SPIRAM',4128+y*64+x,bytes([ref]));put('SPIRAM',32+ref*16,rawtiles[ref])
   if slot%5==0:put('SRAM',scratch+155,b'\x00')
   for r,v in saved.items():api.command(f'WRITE_REG R{r} {v}')
   redirect('SpriteBackground')
   for r,v in ((24,x),(22,y),(20,pal)):api.command(f'WRITE_REG R{r} {v}')
   begin=api.command('READ_REGS')['cycle']
   redirect('PlayerOtherClass')
   regs=api.command('READ_REGS');bg_cycles.append(regs['cycle']-begin)
   assert regs['regs'][24]==slot
   assert regs['regs'][1]==0 and all(regs['regs'][r]==v for r,v in saved.items())
   expected=bytes(palettes[pal*16+n] for b in rawtiles[ref] for n in (b>>4,b&15))
   actual=b''.join(api.memory('SRAM',cache+row*256+slot*4,4) for row in range(8))
   assert actual==expected,(slot,'background pixels',list(actual),list(expected))
   assert api.memory('SRAM',scratch+153,4)==bytes([1,ref,slot+1,pal])
  counts['background_tiles']=26
  counts['background_cycles']=bg_cycles
  report=dict(passed=True,**counts,binary_sha256=hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest())
  (ROOT/'build/foreground13177-native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()
if __name__=='__main__':main()

