#!/usr/bin/env python3
"""Check the real Mode 74 probe; this is not a gameplay FPS benchmark."""
import hashlib,json,os,socket,subprocess,sys,tempfile,time,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'verification/mode74';OUT.mkdir(exist_ok=True)
EMU=ROOT/'build/emulator-current';sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
elf=ROOT/'mode74/Qbert-mode74-probe.elf';rom=elf.with_suffix('.uze')
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())==4}
with tempfile.TemporaryDirectory() as d:
 binary=Path(d)/'rom.bin';subprocess.check_call(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)]);flash=binary.read_bytes()
assert flash[0x8000:0x8005]==bytes([0x18,0x81,0x81,0xa1,0x13])
config=OUT/'config.cfg';config.write_text('ResidentBootloader=0\nRenderPath=3\nEspAtFirmwareProfile="2"\nSpiRamPagesMode=3\nSerialRoute="1"\nEspEmulationModel="1"\nBaud="9600"\nUartProfile="1"\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(OUT/'emulator.log').open('w')
proc=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--data-dir',str(OUT/'runtime'),'--config',str(config),'--api-port',str(port),str(rom)],env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=CUzeboxEXApi(port=port,timeout=30)
try:
 api.wait_ready(20);api.command('DIAGNOSTICS ENABLE');api.command('DIAGNOSTICS MASK 5');api.command('SCANLINE_PROFILE ENABLE');api.command('STACK_PROBE ON')
 api.command('SCREENSHOT_SETTINGS PRESET WIDTH256');api.command('SCREENSHOT_SETTINGS SET X_WIDTH 576');api.command('SCREENSHOT_SETTINGS SET Y_SCALE 2')
 def mem(addr,n):
  v=[]
  for off in range(0,n,256):v+=api.command(f'READ_MEM SRAM {addr+off} {min(256,n-off)}')['values']
  assert len(v)==n;return bytes(v)
 def read(name):return mem(symbols[name][0],symbols[name][1])
 def frames(n):api.command(f'RUN_FRAMES {n}');api.wait_run_complete(60)
 frames(240)
 assert int.from_bytes(read('probe_frames'),'little')>20,'Probe did not run'
 assert not read('probe_error')[0],read('probe_error')
 marker=symbols['ProbePresented'][0]//2
 draw_marker=symbols['ProbeDrawStarted'][0]//2
 events=[];draw_times=[]
 for i in range(31):
  api.command(f'BREAK SET {draw_marker}');api.command('RESUME');deadline=time.monotonic()+20
  while not api.get_state()['paused']:
   if time.monotonic()>deadline:raise AssertionError('Drawing marker timeout')
   time.sleep(.01)
  start=api.command('READ_REGS')['cycle'];api.command('BREAK CLEAR ALL');api.command('STEP_INTO')
  api.command(f'BREAK SET {marker}');api.command('RESUME');deadline=time.monotonic()+20
  while not api.get_state()['paused']:
   if time.monotonic()>deadline:raise AssertionError('Probe marker timeout')
   time.sleep(.01)
  regs=api.command('READ_REGS');events.append(regs['cycle']);draw_times.append(((regs['cycle']-start)&0xffffffff)/28636.36)
  api.command('BREAK CLEAR ALL');api.command('STEP_INTO')
 elapsed=((events[-1]-events[0])&0xffffffff)/28636360
 api.command(f'WRITE_MEM SRAM {symbols["probe_animate"][0]} 0');frames(6)
 vram=mem(0x900,288);ram=mem(0xb00,768)
 actual=bytearray()
 for y in range(128):
  for x in range(64):
   tid=vram[(y//8)*18+1+x//4];off=(y%8)*4+x%4
   actual.append(flash[0x8100+tid*32+off] if tid<192 else ram[(tid-192)*32+off])
 # Compare against the firmware-generated packed image saved before tile packing.
 expected=bytearray((ROOT/'mode74/reference-background.bin').read_bytes())
 meta=json.loads((ROOT/'verification/mode74-assets.json').read_text())
 assert len(expected)==8192 and hashlib.sha256(expected).hexdigest()==meta['reference_background_sha256']
 source=(ROOT/'reference/qbert08-gfx.bin').read_bytes()
 for p,(px,py) in enumerate(zip(read('probe_x'),read('probe_y'))):
  for yy in range(16):
   for xx in range(16):
    sx=xx+8;c=(source[yy*64+sx//2]>>(4 if sx&1 else 0))&15
    if not c:continue
    if c==2:c=0
    if p:c={9:12,4:1,10:6}.get(c,c)
    x,y=px+xx,py+yy
    if 0<=x<128 and 0<=y<128:
     at=y*64+x//2;expected[at]=(expected[at]&15)|(c<<4) if not x&1 else (expected[at]&240)|c
 if actual!=expected:
  mismatches=[dict(x=(i%64)*2,y=i//64,actual=a,expected=e) for i,(a,e) in enumerate(zip(actual,expected)) if a!=e]
  (OUT/'mismatches.json').write_text(json.dumps(mismatches[:100],indent=2));raise AssertionError(('Native tile/sprite pixels differ',len(mismatches),mismatches[:4]))
 assert api.command('SCREENSHOT '+str(OUT/'native-sprites.png')).get('ok')
 scan=[]
 for start in range(40,241,50):scan+=api.command(f'SCANLINE_PROFILE ROWS {start} {min(50,241-start)}')['rows']
 bad=[r for r in scan if not r['valid'] or r['line_cycles']!=1820];assert not bad,bad
 diag=api.command('DIAGNOSTICS STATUS');assert diag['events']==0,diag
 result=dict(result='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),renderer='Stock Mode 74 native ROM/RAM tiles and sprite blitter',
  complete_game_port=False,uzenet_implemented=False,gameplay_fps_measured=False,
  scanout_probe_update_hz=30/elapsed,intervals=30,mean_probe_draw_ms=sum(draw_times)/len(draw_times),maximum_probe_draw_ms=max(draw_times),reference_pixel_bytes_compared=8192,
  max_ram_tiles_observed=read('probe_peak_tiles')[0],ram_tiles_reserved=24,
  reserved_game_bytes=symbols['probe_game_state'][1],reserved_network_state_bytes=symbols['probe_network_state'][1],
  diagnostics=diag,stack=api.command('STACK_PROBE STATUS'),
  scanline_timing=dict(rows_checked=len(scan),minimum_cycles=min(r['line_cycles'] for r in scan),maximum_cycles=max(r['line_cycles'] for r in scan)),
  native_canvas=[128,128],hardware_canvas=[144,180],screenshots=['native-sprites.png'])
 # Fixed-address workspaces do not appear in avr-size's ordinary BSS total.
 end=int([l.split()[0] for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if l.endswith(' _end')][0],16)&65535
 assert end<=0x900,hex(end)
 result['ordinary_data_bss_bytes']=end-256
 result['fixed_workspaces']=dict(vram_bytes=288,ram_tile_bytes=768,palette_bytes=256,video_stack_bytes=16)
 result['all_reserved_bytes']=end-256+288+768+256+16
 result['stack_probe_note']='Mode 74 intentionally uses SP as a VRAM pointer during scanout; this raw minimum is not the main stack high-water mark.'
 result['main_stack_safe_bytes']=0x1100-0xf10
 assert max(draw_times)<4.0,('Probe exceeded its drawing budget',draw_times)
 (OUT/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
finally:
 api.close();proc.terminate();proc.wait(timeout=10);log.close()
