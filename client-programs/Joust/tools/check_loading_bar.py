"""Exercise the real SD-to-SPI loader, its one-line bar and borrowed stack."""
import argparse,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path)
p.add_argument('--out',type=Path,default=ROOT/'default/native/loading36')
a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
b=ROOT/'default';syms={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(b/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
shutil.copy2(b/'JOUST78.UZE',out/'JOUST78.UZE')
(out/'config.cfg').write_text('ResidentBootloader=1\nSpiRamPagesMode=3\nSdTimingPreset=3\nRenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w');api=None
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(out/'config.cfg'),'--api-port',str(port),str(out/'JOUST78.UZE')],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
try:
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:time.sleep(.1)
 assert api
 def run(name):api.command(f'RUN_TO {syms[name]//2}');api.wait()
 def mem(name,n=1):return api.memory('SRAM',syms[name],n)
 run('JoustAudio_LoadPack')
 guard=(syms['ram_tiles']&4095)+576
 api.command(f'WATCH SET 0 SRAM W {guard} {guard+47}')
 samples=[];previous=0
 for _ in range(600):
  run('JoustAudio_LoadProgress');filled=api.command('READ_REGS')['regs'][24]
  api.command('STEP_OUT');api.wait()
  assert 0<=previous<=filled<=20;previous=filled
  assert mem('render_lines_count')==b'\1'
  assert mem('first_render_line')==bytes([112])
  assert mem('vram',20)==bytes([17]*filled+[16]*(20-filled))
  assert mem('palette',4)==bytes([255,255,7,7])
  if filled in (0,8,16) and filled not in samples:
   # Stop after the next actual bar scanline, while foreground cannot mutate it.
   api.command('RASTER_BREAK SET 112 1745');api.command('RESUME');api.wait()
   api.command('RASTER_BREAK CLEAR')
   api.screenshot(out/f'bar-{filled}.png');samples.append(filled)
  if filled==20:break
 else:raise AssertionError('Progress never completed')
 run('ColdInit')
 assert not api.command('WATCH HIT').get('hit'),'Borrowed loader stack reached bar guard'
 api.command('WATCH CLEAR ALL')
 assert mem('render_lines_count')==bytes([184])
 assert mem('joust_audio_enabled')==b'\1'
 pack=(b/'audio-complete/JOUST.SFX').read_bytes()
 assert api.memory('SPIRAM',0,len(pack))==pack
 pixel_checks=[]
 for filled in samples:
  path=out/f'bar-{filled}.png';blob=path.read_bytes()
  # CUzeBox may return a BMP payload even when the requested suffix is .png.
  width,height=struct.unpack_from('<ii',blob,18) if blob[:2]==b'BM' else struct.unpack('>II',blob[16:24])
  pixels=subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-f','rawvideo','-pix_fmt','rgb24','pipe:1'])
  rows=[pixels[y*width*3:(y+1)*width*3] for y in range(height)]
  lit=[row for row in rows if any(row)]
  assert len(lit)==2,('Unexpected non-black scanlines',filled,len(lit))
  colors=[lit[0][x:x+3] for x in range(0,len(lit[0]),3) if any(lit[0][x:x+3])]
  assert set(colors)<= {b'\xff\x00\x00',b'\xff\xff\xff'},set(colors)
  red=colors.count(b'\xff\x00\x00');white=colors.count(b'\xff\xff\xff')
  assert white and (not filled or red)
  assert colors==[b'\xff\x00\x00']*red+[b'\xff\xff\xff']*white
  pixel_checks.append(dict(progress=filled,red_pixels=red,white_pixels=white,lit_rows=2))
 report=dict(progress_monotonic=True,completed=20,screenshots=samples,pixel_checks=pixel_checks,single_rendered_line=True,
             white=255,red=7,borrowed_stack_guard=48,exact_spi_copy=True,full_raster_restored=184)
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 proc.terminate()
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.kill();proc.wait()
 log.close()
