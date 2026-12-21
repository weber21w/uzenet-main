"""Compare composed sprite pixels against the saved pre-optimization firmware."""
import hashlib,json,shutil,socket,struct,subprocess,time,sys,os,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
 d=ROOT/'build/render-handoff'/label;d.mkdir(exist_ok=True)
 for p in OUT.glob('*.DAT'):
  target=d/p.name
  if target.exists() and not os.path.samefile(p,target):target.unlink()
  if not target.exists():os.link(p,target)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,d/name)
 sym0={v[2]:int(v[0],16) for line in (d/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 rom=bytearray((d/'GAUNT128.UZE').read_bytes())
 struct.pack_into('<HH',rom,512+sym0['RenderDeadline'],0x2788,0x9508)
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
  def put(region,address,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(address+i)&4095 if region=="SRAM" else address+i} '+' '.join(map(str,data[i:i+128])))
  def write(name,value,size=1):put('SRAM',sym[name]&4095,value.to_bytes(size,'little'))
  def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  guard_start=sym['__bss_end']&65535
  guard_end=min(4352,api.command('READ_REGS')['sp']-64)
  assert guard_end-guard_start>=64,('insufficient guard area',guard_start,guard_end)
  put('SRAM',guard_start&4095,bytes([165])*(guard_end-guard_start))
  write('room_frames',0,2);write('monster_paused',2);write('monster_work_limit',0);write('s240_x',0,2);write('s240_y',0,2)
  cases=[];timing=[]
  art_cases=[]
  if '--all-aligned-art' in sys.argv:
   banks=(OUT/'HEROES.DAT').read_bytes()
   art_cases=[(hero,pose,hurt,banks[16+hero*3204+4+pose*128:16+hero*3204+4+(pose+1)*128]) for hero in range(4) for pose in range(24) for hurt in (0,1)]
  shot_grid='--shot-grid' in sys.argv
  if shot_grid:
   put('SPIRAM',4128,bytes(128+(i%128) for i in range(3840)))
   put('SPIRAM',7968,bytes([4])*3840)
  for case in range(len(art_cases) if art_cases else 128 if shot_grid else 16):
   offset=0 if art_cases or shot_grid else case%8;players=2 if art_cases or shot_grid else 1+case//8;write('player_count',players)
   other=struct.pack('<7H19B',120,96,9999,0,0,0,0,7,6,0,0,0,offset,0,0,0,0,0,0,0,0,3,0,0,0,0)
   put('SRAM',sym['other']&4095,other)
   write('player_px',112+offset,2);write('player_py',80+offset,2);write('player_pose',offset);write('monster_tick',offset,2)
   if art_cases:
    hero,pose,hurt,art=art_cases[case]
    put('SPIRAM',120256,art);put('SPIRAM',123328,art)
    write('player_invulnerable',15 if hurt else 0);put('SRAM',(sym['other']+21)&4095,bytes([15 if hurt else 0]))
    write('monster_tick',4,2);put('SRAM',(sym['hero_colors']+16)&4095,b'\xff')
   shot=struct.pack('<HHBB',132+offset,84+offset,offset,40)
   projectiles=shot+(struct.pack('<HHBB',142+offset,108+offset,7-offset,40) if players==2 else bytes(6))
   if '--player-shots' in sys.argv:
    number=int(sys.argv[sys.argv.index('--player-shots')+1])
    projectiles=projectiles[:number*6]+bytes(max(0,12-number*6))
   put('SRAM',sym['shots']&4095,projectiles)
   put('SPIRAM',120160,b''.join(struct.pack('<HHBB',96+i*12+offset,88+offset,i,40) for i in range(4)))
   if shot_grid:
    fx,fy=case&7,(case>>3)&7;x,y=42+fx,50+fy
    put('SPIRAM',120160,b''.join(struct.pack('<HHBB',x,y,i,40) for i in range(6)))
    # FireballGet reverses the four NES lobber slots. All share this origin;
    # the drawing budget still selects exactly one rotating shot.
    put('SPIRAM',97088+0x39,bytes([7])*4)
    put('SPIRAM',97088+0x43,bytes([x>>1])*4)
    put('SPIRAM',97088+0x4d,bytes([y>>1])*4)
    put('SPIRAM',97088+0x57,bytes([0])*4)
    put('SPIRAM',97088+0x5b,bytes([0])*4)
    put('SPIRAM',97088+0x2f,bytes([8])*4)
    write('monster_tick',8 if case>=64 else 0,2)
   if '--empty-enemies' in sys.argv:
    put('SPIRAM',120160,bytes(36));put('SPIRAM',97088+0x39,bytes([128])*4)
    put('SRAM',sym['render_enemy_shots']&4095,b'\0')
   # Include values above display widths: only low decimal digits may appear.
   write('player_health',1234,2);write('player_keys',8);write('player_bombs',9);write('hud_valid',0)
   write('player_treasure',567,2)
   api.command('STEP_INTO');run('PlayerSpritesDraw')
   if '--draw-enemies' in sys.argv:
    write('s240_busy',1);write('hud_valid',1);write('hud_health',0,2);write('render_enemy_shots',1)
   flags=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {flags if '--with-interrupts' in sys.argv else flags&127}')
   begin=api.command('READ_REGS')['cycle'];points=[]
   for name in (['hero0-bg','hero0-compose']+(['hero1-bg','hero1-compose'] if players==2 else [])+['shots','hud']):
    run('RenderCheckpoint');points.append((name,api.command('READ_REGS')['cycle']))
    api.command('STEP_INTO')
   run('gauntlet_frame_ready');end=api.command('READ_REGS')['cycle']
   measurements={name:(points[i+1][1] if i+1<len(points) else end)-value for i,(name,value) in enumerate(points)}
   measurements.update(players=players,offset=offset,setup=points[0][1]-begin,total=end-begin)
   if shot_grid:measurements.update(fx=fx,fy=fy,lobber=case>=64)
   if art_cases:measurements.update(hero=hero,pose=pose,hurt=hurt)
   timing.append(measurements)
   flags=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {flags|128}')
   count=api.memory('SRAM',sym['sprite_count'],1)[0]
   pixels=b''.join(api.memory('SRAM',sym['s240_cache']+y*256,count*4) for y in range(8))
   cells=api.memory('SRAM',sym['sprite_cells'],(count*3+1)//2)
   # The unused half of the last packed cell is deliberately unspecified.
   if count&1:cells=cells[:-1]+bytes([cells[-1]&15])
   hud=api.memory('SRAM',sym['s240_hud_map'],31)
   hud_pixels=b''.join(api.memory('SRAM',sym['s240_cache']+y*256+int(tile)-96,4) for y in range(8) for tile in sorted(set(hud)))
   # Descriptors 200..252 address cache byte offsets 104..156.
   cases.append((count,cells.hex(),hashlib.sha256(pixels).hexdigest(),hud.hex(),hashlib.sha256(hud_pixels).hexdigest()))
  guard=api.memory('SRAM',guard_start,guard_end-guard_start)
  untouched=next((i for i,b in enumerate(guard) if b!=165),len(guard))
  assert untouched>=32,('sprite stack guard',untouched)
  return cases,timing,untouched
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

suffix=('-shots'+sys.argv[sys.argv.index('--player-shots')+1]) if '--player-shots' in sys.argv else ''
suffix+='-enemies' if '--draw-enemies' in sys.argv else ''
suffix+='-aligned-art' if '--all-aligned-art' in sys.argv else ''
suffix+='-shot-grid' if '--shot-grid' in sys.argv else ''
cases,rows,guard=capture(OUT,('batch-profile-irq' if '--with-interrupts' in sys.argv else 'batch-profile')+suffix)
report=dict(cases=len(rows),rows=rows,maxima={key:max(r.get(key,0) for r in rows) for key in ['hero0-bg','hero0-compose','hero1-bg','hero1-compose','shots','hud','setup','total']},stack_guard=guard,interrupts_enabled='--with-interrupts' in sys.argv,scope='Production render batches; patched deadline predicate returns false; both player counts, all fine offsets, two player shots in co-op, enemy shots and fourteen distinct HUD glyphs')
(ROOT/(('build/render-handoff/batch-profile-irq'+suffix+'.json') if '--with-interrupts' in sys.argv else ('build/render-handoff/batch-profile'+suffix+'.json'))).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='rows'},indent=2))
