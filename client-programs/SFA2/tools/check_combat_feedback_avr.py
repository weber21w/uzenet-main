"""AVR feedback integration: HUD damage fill, meter flash cadence, dual SFX, KO backdrop."""
import hashlib,json,shutil,socket,struct,subprocess,time,re
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from walk_reference import unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'feedback-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
m=json.loads((O/'assets.json').read_text());clips={c['label']:c for c in m['audio_sfx_clips'] if c['fighter']=='Misc'}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,v,off=0):api.command(f'WRITE_MEM SRAM {(sym[n]+off)&4095} '+' '.join(map(str,v)))
 run();api.frames(300);run('GameStep');write('game_mode',[1]);write('presentation_mode',[0]);write('game_prefight',[0,0])
 # Preserve the compact production Game ABI, and set idle actors apart.
 write('game',[64,0,0,0,0,144,0,0,0,0]);write('game',[176,0,0,0,1,72,0,0,0,0],10)
 # Resolve these field offsets from native layout used by all AVR fixtures.
 write('game',[48,96],135);write('game_meter_flash',[0,0]);write('hud_defer',[0])
 for _ in range(12):run()
 # Life bars have one white cap each side and exactly 62 interior pixels.
 a=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
 assert np.all(a[:3,4:66]==m['hud_colors']['LIGHT'])
 assert np.all(a[:3,94:125]==m['hud_colors']['LIGHT']) and np.all(a[:3,125:156]==m['hud_colors']['LIFE'])
 write('game',[72],5)
 for _ in range(12):run()
 a=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
 assert np.all(a[:3,4:35]==m['hud_colors']['LIFE']) and np.all(a[:3,35:66]==m['hud_colors']['LIGHT'])
 run('AudioGameEvents');write('game_sfx',[9,8]);write('game_voice',[255,255]);run()
 assert read('spiram_adpcm_music_active') and read('spiram_adpcm_sfx_active',2)==257
 seen=set();flashes=set();write('game_meter_flash',[32,0]);write('game_super_ko',[150])
 backdrop=unpack((R/'assets/effects/super-ko.bin').read_bytes(),400)
 frames=0;both=0;colours=set();phase_changes=[];previous=None
 for frame in range(180):
  run();both+=read('spiram_adpcm_sfx_active',2)==257
  hud=unpack(api.memory('SPIRAM',m['hud_offset']+320,160),160)
  flashes.add(int(hud[0,5]));phase=read('hud_phase')
  value=read('hud_flash');
  if previous is not None and value!=previous:phase_changes.append(phase);assert phase==3
  previous=value
  bg=api.memory('SRAM',sym['history_bg'],2)[read('walk_front',2)-61];seen.add(bg)
  if bg==253:
   actual=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)
   expected=backdrop[:,120:280];mask=np.ones((128,160),dtype=bool);mask[:16]=False
   for _,w,h,x,y in struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)):
    mask[max(16,y):min(128,y+h),x:min(160,x+w)]=False
   assert np.array_equal(actual[:,120:280][mask],expected[mask]),'KO replacement pixels'
   pal=api.memory('SRAM',sym['walk_palette'],16);colours.add(pal[15]);frames+=1
   if len(colours)>0 and frame<8:
    dac=np.array(list(pal),dtype=np.uint16)[actual[:,120:280]]
    rgb=np.stack(((dac&7)*255//7,((dac>>3)&7)*255//7,(dac>>6)*85),axis=-1).astype(np.uint8)
    Image.fromarray(rgb).resize((640,512),Image.Resampling.NEAREST).save(O/f'super-ko-{pal[15]}.png')
 assert both>=5,(both,'concurrent SFX')
 assert seen=={0,253} and colours=={7,245,255},(seen,colours)
 assert flashes=={m['hud_colors']['LIFE'],m['hud_colors']['LIGHT']} and phase_changes,(flashes,phase_changes)
 assert not read('audio_music_underruns') and not read('audio_sfx_underruns',2) and not read('walk_missed')
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),damage_fill=True,flash_only_existing_hud_phase=True,both_sfx_active_scenes=both,ko_backdrop_scenes=frames,ko_colours=sorted(colours),stage_restored=True,audio_underruns=0,spi_misses=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'combat-feedback-checks.json').write_text(json.dumps(report,indent=2))
print(report)
