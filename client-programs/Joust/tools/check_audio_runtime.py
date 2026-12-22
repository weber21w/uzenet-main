"""Run actual ROM SD/SPI loading, dual audio and no-BL startup in CUzeBox."""
import argparse,json,os,re,shutil,socket,subprocess,time
from pathlib import Path
from controller8 import kernel_buttons
from emulator_api import Api
from stack_probe import StackProbe
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--audio-pack-dir',type=Path,default=ROOT/'default/audio-complete');p.add_argument('--corrupt',action='store_true');p.add_argument('--no-spi',action='store_true');p.add_argument('--out',type=Path,default=Path('/tmp/joust-audio-runtime'));p.add_argument('--stack-guard',type=int,default=48,choices=range(1,129));args=p.parse_args()
b=args.build_dir.resolve();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
syms={a[2]:int(a[0],16) for l in subprocess.check_output(['avr-nm',str(b/'JOUST78.elf')],text=True).splitlines() if len(a:=l.split())==3}
report={}
for resident in (True,False):
 if args.corrupt and not resident:continue
 folder=out/('with-bl5' if resident else 'without-bl5');folder.mkdir(exist_ok=True)
 cart=folder/'JOUST78.UZE';shutil.copyfile(b/'JOUST78.UZE',cart)
 pack=(args.audio_pack_dir/'JOUST.SFX').read_bytes()
 assert not (folder/'JOUST.SFX').exists(),'Use a fresh output directory: single-file test must not have a sidecar'
 assert cart.read_bytes()[61952:61952+len(pack)]==pack,'Appended sound pack mismatch'
 if args.corrupt:
  # The UZE also carries sector padding and score storage beyond audio.
  damaged=bytearray(cart.read_bytes());damaged[61952+len(pack)-1]^=1;cart.write_bytes(damaged)
 # Fast card initialization isolates the sample engine from CUzeBox's known
 # 500 ms ACMD41 model / resident Bootloader5 retry-loop mismatch.
 config=folder/'config.cfg';config.write_text(f'ResidentBootloader={int(resident)}\nSpiRamPagesMode={1 if args.no_spi else 3}\nSdTimingPreset=3\nRenderPath=3\nAudioMasterVolume=0\n')
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=(folder/'emulator.log').open('w');api=None
 proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=folder,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
 try:
  for _ in range(150):
   try:api=Api(port,False);break
   except OSError:time.sleep(.1)
  assert api is not None
  def read(name,n=1):return api.memory('SRAM',syms[name],n)
  # BL5 itself uses its own SRAM layout before entering the application.
  # Start the application's guard check at main, before its cold SD loader.
  probe=StackProbe(api,syms,args.stack_guard)
  if args.corrupt:
   notice_pc=syms['JoustFrontend_BootError']//2
   api.command(f'RUN_TO {notice_pc}');api.wait()
   assert (api.command('READ_REGS')['pc']&0x7fff)==notice_pc
   assert read('joust_audio_status')==b'\7','Loader did not report CRC failure'
  if not resident:
   api.frames(30)
   assert read('joust_audio_status')==b'\1'
   assert read('joust_audio_enabled')==b'\2'
   rom=cart.read_bytes()[512:]
   for text,x,y in (('SYNTH SOUND',4,9),('NO SAMPLE AUDIO',2,11)):
    glyph=lambda c:0 if c==' ' else 0x21+ord(c)-48 if c.isdigit() else 0x37+ord(c)-65
    expected=bytes(128+rom[syms['JoustUzeboxTileBankBgRemap']+glyph(c)] for c in text)
    assert api.memory('SRAM',syms['vram']+20*y+x,len(text))==expected,('Missing notice',text)
   api.screenshot(folder/'synth-notice.png')
  # The status byte is deliberately reused after the startup notice.
  startup_status=7 if args.corrupt else 3 if resident and args.no_spi else 0 if resident else 1
  for _ in range(30):
   api.frames(30)
   if read('joust_native_prepare_stage')[0] in (4,5):break
  else:raise AssertionError(('No title',read('joust_audio_status'),api.command('SD_STATUS')))
  if args.corrupt:assert read('joust_audio_enabled')==b'\2','Corrupt sample image was accepted'
  if resident and not args.corrupt and not args.no_spi:
   assert read('joust_audio_enabled')==b'\1',('Sound load failed',read('joust_audio_status'),api.command('SD_STATUS'))
   assert api.memory('SPIRAM',0,len(pack))==pack,'SD to SPI copy differs'
   api.command('AUDIO_SCOPE ENABLE');api.command('AUDIO_SCOPE CLEAR')
   # Exercise independent low/high-nibble phases with two real sample streams.
   manifest=json.loads((args.audio_pack_dir/'manifest.json').read_text())
   for seat,index in enumerate((2,16)):
    clip=manifest['samples'][index]
    descriptor=clip['offset'].to_bytes(3,'little')+clip['bytes'].to_bytes(2,'little')+b'\2'
    api.command(f'WRITE_MEM SRAM {(syms["joust_audio_voices"]+seat*8)&4095} '+' '.join(map(str,descriptor)))
   api.frames(4)
   assert all(read('joust_audio_voices',16)[seat*8+5]==1 for seat in range(2)),'Both voices did not start'
   scope=api.command('AUDIO_SCOPE SOURCE 1024')
   (folder/'audio-scope.json').write_text(json.dumps(scope,indent=2)+'\n')
   assert read('joust_audio_voices',16)[7]!=128 or read('joust_audio_voices',16)[15]!=128,'Silent decoders'
   api.frames(60)
   assert all(read('joust_audio_voices',16)[seat*8+5]==0 for seat in range(2)),'Sample did not stop at end'
   if manifest.get('format_version')>=2:
    for index in (3,8,13):
     clip=manifest['samples'][index]
     # Exercise foreground dispatch, then the real ISR through the final byte.
     api.command(f'WRITE_MEM SRAM {syms["joust_audio_pending"]&4095} {index} 255')
     api.frames(4)
     voice=read('joust_audio_voices',8)
     assert voice[5]==1 and clip['offset']<=int.from_bytes(voice[:3],'little')<clip['offset']+clip['bytes'],('Supplement did not start',index,list(voice))
     api.frames(int(clip['duration_seconds']*60)+5)
     assert read('joust_audio_voices',8)[5]==0,('Supplement did not end',index)
    report['supplemental_effects']=[10,14,17]
   if manifest.get('format_version')>=3:
    for index in (0,6,7,10,12):
     clip=manifest['samples'][index]
     api.command(f'WRITE_MEM SRAM {syms["joust_audio_pending"]&4095} {index} 255')
     api.frames(4)
     voice=read('joust_audio_voices',8)
     assert voice[5]==1 and clip['offset']<=int.from_bytes(voice[:3],'little')<clip['offset']+clip['bytes'],('Arcade variant did not start',index,list(voice))
     api.frames(int(clip['duration_seconds']*60)+5)
     assert read('joust_audio_voices',8)[5]==0,('Arcade variant did not end',index)
    report['arcade_variant_clips']=[0,6,7,10,12]
  fallback=not resident or args.corrupt or args.no_spi
  if fallback:
   assert read('joust_audio_enabled')==b'\2','Fallback was not selected'
   from native_synth_codegen import recipes
   synth=recipes()
   from joust_ram_layout import RamLayout
   layout=RamLayout.from_symbols(syms)
   def game_address(address):return (syms['ram']+layout.offset(address))&4095
   # No Frame runs at the title: injected cursors stay fixed while the real
   # foreground service publishes both descriptors and the ISR renders them.
   constants={name:int(value,16) for name,value in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
   scopes=[]
   for index,rows in enumerate(synth):
    for channel in range(2):
     api.command(f'WRITE_MEM SRAM {game_address(constants["SFXChannel0Index"]+channel)} {index}')
     api.command(f'WRITE_MEM SRAM {game_address(constants["SFXPitchCursorBase"]+channel)} 0')
    api.command('AUDIO_SCOPE ENABLE');api.command('AUDIO_SCOPE CLEAR');api.frames(2)
    voices=read('joust_audio_voices',16)
    for channel in range(2):
     inc,shape=rows[0];base=channel*8
     assert (voices[base+1],voices[base+6],voices[base+7])==(inc,shape&63,shape>>7),('Bad synth recipe',index,channel,list(voices))
    scope=api.command('AUDIO_SCOPE SOURCE 1024');scopes.append(dict(index=index,min=scope['min'],max=scope['max']))
    if rows[0][1]&63:assert scope['max']>scope['min'],('Silent fallback',index,scope)
   for channel in range(2):api.command(f'WRITE_MEM SRAM {game_address(constants["SFXChannel0Index"]+channel)} 255')
   api.command('AUDIO_SCOPE CLEAR');api.frames(2)
   scope=api.command('AUDIO_SCOPE SOURCE 512');assert scope['min']==scope['max']==128,('Synth did not stop',scope)
   (folder/'synth-scopes.json').write_text(json.dumps(scopes,indent=2)+'\n')
   report['synth_effects_checked']=19
  api.command('SCANLINE_PROFILE ENABLE');api.frames(30)
  rows=api.command('SCANLINE_PROFILE ROWS 20 184')['rows']
  deviation=max(abs(row['line_cycles']-1820) for row in rows if row['valid'] and row['line_cycles'])
  assert deviation<=6,('Video line drift',deviation)
  if fallback:
   api.command(f'SET_INPUT 0 {kernel_buttons(256)} 8');api.frames(8)
   api.command('SET_INPUT 0 0 8');api.frames(8)
   assert read('joust_frontend_mode')==b'\2','Fallback game could not start'
   assert read('joust_native_prepare_stage')[0] in (4,5),'Fallback compositor did not complete'
  hit=api.command('WATCH HIT')
  assert not hit.get('hit'),('Cold loader/playback stack guard overwritten',hit)
  report[str(resident)]=dict(status=startup_status,audio_enabled=bool(read('joust_audio_enabled')[0]),title_reached=True,fallback_game_started=fallback,backend=read('joust_audio_enabled')[0],corrupted_tail=args.corrupt,max_line_cycle_deviation=deviation,stack_guard=48)
  report[str(resident)].update(probe.result())
  api.screenshot(folder/'title.png')
  print('resident',resident,report[str(resident)],flush=True)
 finally:
  if api:api.close()
  proc.terminate()
  try:proc.wait(timeout=3)
  except subprocess.TimeoutExpired:proc.kill()
  log.close()
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
