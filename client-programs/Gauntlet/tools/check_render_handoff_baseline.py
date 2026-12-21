"""Compare composed sprite pixels against the saved pre-optimization firmware."""
import hashlib,json,shutil,socket,struct,subprocess,time,sys,os
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
 d=ROOT/'build/render-handoff'/('baseline-pixels-'+label);d.mkdir(exist_ok=True)
 for p in OUT.glob('*.DAT'):
  target=d/p.name
  if target.exists() and not os.path.samefile(p,target):target.unlink()
  if not target.exists():os.link(p,target)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,d/name)
 em.OUT=d
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log);api=None
 try:
  for _ in range(200):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (d/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def put(region,address,data):api.command(f'WRITE_MEM {region} {address} '+' '.join(map(str,data)))
  def write(name,value,size=1):put('SRAM',sym[name]&4095,value.to_bytes(size,'little'))
  def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  guard_start=sym['__bss_end']&65535
  guard_end=min(4352,api.command('READ_REGS')['sp']-64)
  assert guard_end-guard_start>=64,('insufficient guard area',guard_start,guard_end)
  put('SRAM',guard_start&4095,bytes([165])*(guard_end-guard_start))
  write('monster_paused',2);write('monster_work_limit',0);write('s240_x',0,2);write('s240_y',0,2)
  cases=[];timing=[]
  for case in range(16):
   offset=case%8;players=1+case//8;write('player_count',players)
   other=struct.pack('<7H19B',120,96,9999,0,0,0,0,7,6,0,0,0,offset,0,0,0,0,0,0,0,0,3,0,0,0,0)
   put('SRAM',sym['other']&4095,other)
   write('player_px',112+offset,2);write('player_py',80+offset,2);write('player_pose',offset);write('monster_tick',offset,2)
   shot=struct.pack('<HHBB',132+offset,84+offset,offset,40)
   put('SRAM',sym['shots']&4095,shot+bytes(6))
   put('SPIRAM',120160,b''.join(struct.pack('<HHBB',96+i*12+offset,88+offset,i,40) for i in range(4)))
   # Include values above display widths: only low decimal digits may appear.
   write('player_health',(9999,10000,65535,820)[offset%4],2)
   write('player_treasure',(999,1000,65535,50)[offset%4],2)
   api.command('STEP_INTO');run('PlayerSpritesDraw');begin=api.command('READ_REGS')['cycle'];run('gauntlet_frame_ready')
   timing.append(api.command('READ_REGS')['cycle']-begin)
   count=api.memory('SRAM',sym['sprite_count'],1)[0]
   pixels=b''.join(api.memory('SRAM',sym['s240_cache']+y*256,count*4) for y in range(8))
   cells=api.memory('SRAM',sym['sprite_cells'],(count*3+1)//2)
   # The unused half of the last packed cell is deliberately unspecified.
   if count&1:cells=cells[:-1]+bytes([cells[-1]&15])
   hud=api.memory('SRAM',sym['s240_hud_map'],31)
   hud_pixels=b''.join(api.memory('SRAM',sym['s240_cache']+y*256+int(tile)-96,4) for y in range(8) for tile in sorted(set(hud)))
   # Descriptors 200..252 address cache byte offsets 104..156.
   raw=b''.join(api.memory('SRAM',sym['s240_cache']+y*256+104,56) for y in range(8))
   columns=tuple(b''.join(raw[y*56+tile-200:y*56+tile-196] for y in range(8)).hex() for tile in hud)
   cases.append((count,cells.hex(),hashlib.sha256(pixels).hexdigest(),columns))
  guard=api.memory('SRAM',guard_start,guard_end-guard_start)
  untouched=next((i for i,b in enumerate(guard) if b!=165),len(guard))
  assert untouched>=64,('sprite stack guard',untouched)
  return cases,timing,untouched
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

before,old_cycles,old_guard=capture(ROOT/'build/render-handoff/before','before')
after,new_cycles,new_guard=capture(OUT,'after')
assert all(a[:3]==b[:3] for a,b in zip(before,after)), 'Sprite pixels or allocation changed'
for index,(a,b) in enumerate(zip(before,after)):
 for col,(x,y) in enumerate(zip(a[3],b[3])):
  if col in (7,11):assert set(bytes.fromhex(y))=={0},(index,col,'padding not blank')
  else:assert x==y,(index,col,'other HUD glyph changed')
r=dict(passed=True,cases=len(after),sprite_pixels_and_descriptors_identical=True,hud_changes_only_padding_columns=[7,11],stack_guards=[old_guard,new_guard])
(ROOT/'build/render-handoff/baseline-pixels.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
