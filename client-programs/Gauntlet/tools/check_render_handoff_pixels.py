"""Compare composed sprite pixels against the saved pre-optimization firmware."""
import hashlib,json,shutil,socket,struct,subprocess,time,sys,os,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label,forced):
 d=ROOT/'build/render-handoff'/label;d.mkdir(exist_ok=True)
 for p in OUT.glob('*.DAT'):
  target=d/p.name
  if target.exists() and not os.path.samefile(p,target):target.unlink()
  if not target.exists():os.link(p,target)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,d/name)
 syms={v[2]:int(v[0],16) for line in (d/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 rom=bytearray((d/'GAUNT128.UZE').read_bytes())
 # False predicate disables handoffs; true predicate keeps the enabled guard.
 struct.pack_into('<HH',rom,512+syms['RenderDeadline']+(8 if forced else 0),0xe081 if forced else 0x2788,0x9508)
 size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
 (d/'GAUNT128.UZE').write_bytes(rom)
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
  cases=[];timing=[];start_miss=api.memory('SRAM',sym['s240_missed'],1)[0];start_yields=api.memory('SRAM',sym['s240_yields'],1)[0]
  for case in range(16):
   offset=case%8;players=1+case//8;write('player_count',players)
   other=struct.pack('<7H19B',120,96,9999,0,0,0,0,7,6,0,0,0,offset,0,0,0,0,0,0,0,0,3,0,0,0,0)
   put('SRAM',sym['other']&4095,other)
   write('player_px',112+offset,2);write('player_py',80+offset,2);write('player_pose',offset);write('monster_tick',offset,2)
   shot=struct.pack('<HHBB',132+offset,84+offset,offset,40)
   put('SRAM',sym['shots']&4095,shot+bytes(6))
   put('SPIRAM',120160,b''.join(struct.pack('<HHBB',96+i*12+offset,88+offset,i,40) for i in range(4)))
   write('render_enemy_shots',1)
   # Include values above display widths: only low decimal digits may appear.
   write('player_health',(9999,10000,65535,820)[offset%4],2)
   write('player_treasure',(999,1000,65535,50)[offset%4],2)
   api.command('STEP_INTO');run('PlayerSpritesDraw');begin=api.command('READ_REGS')['cycle']
   if forced and case==8:
    pool=api.memory('SRAM',sym['hero_colors'],16)
    expected=bytes(value for i,a in enumerate(pool) for value in ([a]+[v for b in pool[i+1:] for v in (a,b)]))+pool[:1]
    for partial in range(5):
     run('gauntlet_partial_ready')
     assert api.memory('SRAM',sym['s240_busy'],1)==b'\0'
     assert api.memory('SRAM',sym['s240_pair_lut'],257)==expected
     run('s240_frame_ready');api.screenshot(d/f'partial-{partial}.bmp')
   run('gauntlet_frame_ready')
   timing.append(api.command('READ_REGS')['cycle']-begin)
   count=api.memory('SRAM',sym['sprite_count'],1)[0]
   pixels=b''.join(api.memory('SRAM',sym['s240_cache']+y*256,count*4) for y in range(8))
   cells=api.memory('SRAM',sym['sprite_cells'],(count*3+1)//2)
   # The unused half of the last packed cell is deliberately unspecified.
   if count&1:cells=cells[:-1]+bytes([cells[-1]&15])
   hud=api.memory('SRAM',sym['s240_hud_map'],31)
   raw=b''.join(api.memory('SRAM',sym['s240_cache']+y*256+104,56) for y in range(8))
   columns=tuple(b''.join(raw[y*56+tile-200:y*56+tile-196] for y in range(8)).hex() for tile in hud)
   cases.append((count,cells.hex(),hashlib.sha256(pixels).hexdigest(),columns))
  guard=api.memory('SRAM',guard_start,guard_end-guard_start)
  untouched=next((i for i,b in enumerate(guard) if b!=165),len(guard))
  assert untouched>=64,('sprite stack guard',untouched)
  return cases,timing,untouched,dict(misses=(api.memory('SRAM',sym['s240_missed'],1)[0]-start_miss)&255,partials=(api.memory('SRAM',sym['s240_yields'],1)[0]-start_yields)&255)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

a,ac,ag,am=capture(OUT,'pixels-no-handoff',False)
b,bc,bg,bm=capture(OUT,'pixels-forced-handoff',True)
assert a==b,[(i,x,y) for i,(x,y) in enumerate(zip(a,b)) if x!=y]
assert bm['partials']>=32 and bm['misses']>=bm['partials'],bm
r=dict(passed=True,cases=len(b),before=am,forced=bm,stack_guards=[ag,bg],scope='Final sprite pixels, HUD and packed descriptors across forced publication at every checkpoint; both player counts and all fine offsets; fixture-only deadline predicates; guarded startup')
(ROOT/'build/render-handoff/pixels.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
