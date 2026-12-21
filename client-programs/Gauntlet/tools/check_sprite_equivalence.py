"""Compare composed sprite pixels against the saved pre-optimization firmware."""
import hashlib,json,shutil,socket,struct,subprocess,time,sys,os
import check_emulator as em
import emulator_host
from check_emulator import Api,ROOT,OUT
from pathlib import Path

def capture(firmware,label):
 d=ROOT/'build'/('sprite-equivalence-'+('hurt-' if '--hurt' in sys.argv else '')+label);d.mkdir(exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,d/name)
 em.OUT=d
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 log=(d/'emulator.log').open('w');proc=emulator_host.launch(d/'GAUNT128.UZE',d,log);api=None
 try:
  for _ in range(200):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  assert Path(api.command('GET_ROM_INFO')['path']).resolve()==(d/'GAUNT128.UZE').resolve()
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
   if '--hurt' in sys.argv:
    write('player_invulnerable',15);put('SRAM',(sym['other']+21)&4095,b'\x0f');put('SRAM',(sym['hero_colors']+16)&4095,b'\x73')
   shot=struct.pack('<HHBB',132+offset,84+offset,offset,40)
   put('SRAM',sym['shots']&4095,shot+bytes(6))
   put('SPIRAM',120160,b''.join(struct.pack('<HHBB',96+i*12+offset,88+offset,i,40) for i in range(4)))
   if 'render_enemy_shots' in sym:write('render_enemy_shots',1)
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

before,old_cycles,old_guard=capture(ROOT/(sys.argv[1] if len(sys.argv)>1 else 'build/before-movement396'),'before')
after,new_cycles,new_guard=capture(OUT,'after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,scope='AVR sprite pixels, HUD and packed cell descriptors; both player counts, all fine offsets, hero poses, arrows and alternating demon fireballs',binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
report.update(before_stack_guard=old_guard,after_stack_guard=new_guard)
(ROOT/('build/sprite-equivalence-hurt.json' if '--hurt' in sys.argv else 'build/sprite-equivalence.json')).write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
