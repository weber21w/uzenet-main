from emulator_fixture import startup_info
"""A/B loading hints with a rate-limited emulator; ROM on disk is unchanged."""
import hashlib,json,os,shutil,socket,struct,subprocess,time,zlib
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
SOURCE=R/'default/cuzebox-speed.exe'
symbols={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=R/'default/MORTALK1.UZE';blob=rom.read_bytes()
marker=bytes.fromhex('04c0554358450100feff')
program=blob[512:61952];address=program.index(marker)
assert program.count(marker)==1 and bytes.fromhex('04c0554358450000ffff') in program
results=[]
for enabled in (False,True):
 d=O/('speed-hint-on' if enabled else 'speed-hint-off');d.mkdir(exist_ok=True)
 for src in (SOURCE,R/'default/SDL2.dll',rom):shutil.copy2(src,d/src.name)
 if not enabled:
  # Diagnostic copy only: invalidate the fast marker, preserving the RJMP.
  control=bytearray(blob);control[512+address+2]=84
  size=len((O/'MK.bin').read_bytes())
  struct.pack_into('<I',control,334,zlib.crc32(control[512:512+size])&0xffffffff)
  (d/rom.name).write_bytes(control)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=1\nFastFlash=0\nDisplayGameOnly=1\nSystemMessages=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=100\n')
 startup=startup_info()
 # Match RunActors.cmd: keep the CPU limiter, remove SDL's second limiter.
 env=dict(os.environ,SDL_RENDER_VSYNC='0')
 proc=subprocess.Popen([str(d/SOURCE.name),str(d/rom.name)],cwd=d,env=env,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);api=None
 try:
  for _ in range(125):
   try:api=Api(port,False);break
   except OSError:time.sleep(.2)
  assert api
  def run(name):
   # Step past a breakpoint only when resuming at that same address.
   if api.command('READ_REGS')['pc']&0x7fff==symbols[name]//2:
    api.command('STEP_INTO');api.wait()
   api.command(f'RUN_TO {symbols[name]//2}');api.wait()
  def write(name,values):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,values)))
  run('mk_loading_ready')
  start=time.monotonic();run('mk_front_ready');boot=time.monotonic()-start
  write('mk_game_mode',[1]);write('mk_front_state',[4]);run('mk_loading_ready')
  run('mk_loading_ready') # Skip the separate presentation-cache transfer.
  start=time.monotonic();run('mk_assets_loaded');match=time.monotonic()-start
  run('mk_presented')
  start=time.monotonic();api.frames(120);play=time.monotonic()-start
  for name in ('walk_error','walk_missed','mk_audio_underflows'):
   assert api.memory('SRAM',symbols[name]&4095,1)==b'\0',name
  assert 1.7<play<4.5,('normal speed not restored',enabled,play)
  results.append(dict(hints_enabled=enabled,boot_wall_seconds=boot,match_load_wall_seconds=match,normal_120_fields_wall_seconds=play))
  print(results[-1],flush=True)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
assert results[1]['match_load_wall_seconds']<results[0]['match_load_wall_seconds']*.8,results
report=dict(passed=True,rom_sha256=hashlib.sha256(blob).hexdigest(),emulator_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),sdl_render_vsync=0,frame_rate_limiter=1,fast_flash=0,results=results)
(O/'speed-hint-checks.json').write_text(json.dumps(report,indent=2))
