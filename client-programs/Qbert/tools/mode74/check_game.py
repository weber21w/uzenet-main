#!/usr/bin/env python3
"""Exercise actual local two-player gameplay on the unmodified Mode 74 kernel."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,socket,struct,subprocess,sys,tempfile,time
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=ROOT/'verification/mode74-game');parser.add_argument('--samples',type=int,default=61);parser.add_argument('--view',type=int,choices=[0]);args=parser.parse_args()
OUT=args.output.resolve();OUT.mkdir(parents=True,exist_ok=True)
EMU=ROOT/'build/emulator-current';sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
elf=ROOT/'mode74/game/Qbert-mode74.elf';rom=elf.parent/'QBERT.UZE'
cartridge=OUT/'cartridge';cartridge.mkdir(exist_ok=True);shutil.copyfile(rom,cartridge/'QBERT.UZE');rom=cartridge/'QBERT.UZE'
nm=subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True)
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in nm.splitlines() if len(p:=l.split())==4}
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'rom.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(p)],check=True);flash=p.read_bytes()
layout=struct.unpack_from('<8H',flash,symbols['stock_layout'][0])
end=int(next(l.split()[0] for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if l.endswith(' _end')),16)&65535
assert end<=0x7e0,('BSS overlaps VRAM',hex(end))
config=OUT/'config.cfg';config.write_text('ResidentBootloader=0\nRenderPath=3\nEspAtFirmwareProfile="2"\nSpiRamPagesMode=3\nSerialRoute="1"\nEspEmulationModel="1"\nBaud="9600"\nUartProfile="1"\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--data-dir',str(OUT/'runtime'),'--config',str(config),'--api-port',str(port),str(rom)],env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=CUzeboxEXApi(port=port,timeout=30)
try:
 api.wait_ready(20);api.command('DIAGNOSTICS ENABLE');api.command('DIAGNOSTICS MASK 5');api.command('SCANLINE_PROFILE ENABLE');api.command('STACK_PROBE ON')
 api.command('WATCH SET 0 SRAM W 3888 3919')
 api.command('SCREENSHOT_SETTINGS PRESET WIDTH256');api.command('SCREENSHOT_SETTINGS SET X_WIDTH 576');api.command('SCREENSHOT_SETTINGS SET Y_SCALE 2')
 def mem(addr,n):
  out=[]
  for i in range(0,n,256):out+=api.command(f'READ_MEM SRAM {addr+i} {min(256,n-i)}')['values']
  return bytes(out)
 def read(name):return mem(*symbols[name])
 def number(name):return int.from_bytes(read(name),'little')
 def frames(n):api.command(f'RUN_FRAMES {n}');api.wait_run_complete(60);assert not number('stock_render_error'),read('stock_render_error');assert not number('nes_fault_pc'),hex(number('nes_fault_pc'));assert (number('stock_view'),number('stock_view_height'),number('stock_physical_lines'))==(0,64,64),('Viewport corrupted',read('stock_view'),read('stock_view_height'),read('stock_physical_lines'))
 def marker(name):
  api.command(f'BREAK SET {symbols[name][0]//2}');api.command('RESUME');limit=time.monotonic()+15
  while not api.get_state()['paused']:
   if time.monotonic()>limit:raise AssertionError(name+' timeout')
   time.sleep(.005)
  cyc=api.command('READ_REGS')['cycle'];api.command('BREAK CLEAR ALL');api.command('STEP_INTO');return cyc
 frames(80)
 for _ in range(20):
  if number('nes_audio_ready'):break
  frames(30)
 assert number('nes_audio_ready')==1,('audio load',number('nes_audio_error'),number('nes_audio_loaded'),api.command('SD_STATUS'))
 assert not number('nes_audio_error')
 if args.view is not None:
  for _ in range(3):
   if number('stock_view')==args.view:break
   api.command('SET_INPUT 0 128 2');frames(4);api.command('CLEAR_INPUT 0');frames(4)
  assert number('stock_view')==args.view
 api.command('SCREENSHOT '+str(OUT/'menu.png'))
 api.command('AUDIO_CAPTURE START SOURCE 3');frames(120);api.command('AUDIO_CAPTURE STOP');api.command('AUDIO_CAPTURE SAVE SOURCE '+str(OUT/'menu.wav'))
 menu_audio=api.command('AUDIO_CAPTURE STATS SOURCE')
 api.command('AUDIO_CAPTURE START SOURCE 8')
 api.command('SET_INPUT 0 8 8');frames(12);api.command('CLEAR_INPUT 0');frames(360)
 api.command('AUDIO_CAPTURE STOP');api.command('AUDIO_CAPTURE SAVE SOURCE '+str(OUT/'co-op.wav'))
 game_audio=api.command('AUDIO_CAPTURE STATS SOURCE')
 assert number('stock_screen')==1,read('stock_screen')
 api.command('SCREENSHOT '+str(OUT/'local-coop.png'))
 def measure(label,moving=False):
  if moving:api.command('SET_INPUT 0 128 10000');api.command('SET_INPUT 1 32 10000')
  events=[];draw=[];firstticks=None;lastticks=None
  for i in range(args.samples):
   start=marker('StockDrawStarted');finish=marker('StockPresented');events.append(finish);lastticks=number('stock_ticks');firstticks=lastticks if firstticks is None else firstticks;draw.append(((finish-start)&0xffffffff)/28636.36)
  elapsed=((events[-1]-events[0])&0xffffffff)/28636360
  assert not number('nes_fault_pc'),hex(number('nes_fault_pc'));assert (number('stock_view'),number('stock_view_height'),number('stock_physical_lines'))==(0,64,64),('Viewport corrupted',read('stock_view'),read('stock_view_height'),read('stock_physical_lines'))
  result=dict(scenario=label,display_fps=(args.samples-1)/elapsed,simulation_hz=(lastticks-firstticks)/(((events[-1]-events[0])&0xffffffff)/28636360),mean_draw_ms=sum(draw)/len(draw),maximum_draw_ms=max(draw))
  if moving:
   game=symbols['qbert'][0];result['input1']=list(mem(game+layout[6],6));result['input2']=list(mem(game+layout[7],6))
   api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');frames(45);api.command('SCREENSHOT '+str(OUT/'moving-coop.png'))
  print(json.dumps(result),flush=True);return result
 cases=[measure('idle'),measure('independent controllers',True)]
 assert cases[1]['input1']==[0,0,0,1,0,0],cases[1]
 assert cases[1]['input2']==[0,1,0,0,0,0],cases[1]
 frames(12)
 scan=[]
 for start in range(40,221,50):scan+=api.command(f'SCANLINE_PROFILE ROWS {start} {min(50,221-start)}')['rows']
 assert all(r['valid'] and r['line_cycles']==1820 for r in scan),scan
 diag=api.command('DIAGNOSTICS STATUS');assert diag['events']==0,diag
 assert not number('nes_audio_error') and not number('nes_audio_dropped')
 assert not number('nes_audio_missed')
 for capture in [menu_audio,game_audio]:
  assert not capture['silent'] and not capture['rail_low'] and not capture['rail_high'],capture
 assert all(c['display_fps']>59 and c['simulation_hz']>59 for c in cases),cases
 result=dict(result='PASS',renderer='Unmodified stock Uzebox Mode 74',actual_local_gameplay=True,graphics_adapted=True,gameplay='NES native translation',nes_fault_pc=number('nes_fault_pc'),viewport=number('stock_view'),logical_rows=number('stock_view_height'),physical_lines=number('stock_physical_lines'),cases=cases,ordinary_sram_bytes=end-256,game_state_bytes=layout[0],fixed_workspaces=dict(vram=192,ram_tiles=1120,row_selector=51,sprite_source_scratch=48,palette_and_restore_list=256,video_stack=16),peak_ram_tiles=number('stock_peak_tiles'),ram_tile_capacity=67,allocation_errors=number('stock_render_error'),busy_scene_alignment_adjustments=number('stock_snapped'),render_field_counter_crossings=number('stock_field_crossings'),diagnostics=diag,scanlines_checked=len(scan),rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),screenshots=['menu.png','local-coop.png','moving-coop.png'])
 result['viewport_width']=192
 result['camera']='shared locally; follows assigned teammate online'
 result['audio']={n:number('nes_audio_'+n) for n in ['ready','error','loaded','fields','requests','dropped','missed']}
 result['audio_captures']={'menu':menu_audio,'gameplay':game_audio,'files':['menu.wav','co-op.wav']}
 result['stack']=api.command('STACK_PROBE STATUS')
 result['fixed_workspaces']['audio']=97
 result['fixed_workspaces']['row_types']=32
 result['time_shared_game_tiles_bytes']=1024
 result['main_stack_safe_bytes']=496
 (OUT/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
finally:
 api.close();proc.terminate();proc.wait(timeout=10);log.close()
