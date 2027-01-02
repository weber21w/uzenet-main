#!/usr/bin/env python3
"""Verify actual native shader video-beam output, not just VRAM contents."""
from pathlib import Path
import argparse,hashlib,json,os,re,socket,subprocess,sys,time
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'verification/mode74-native';OUT.mkdir(exist_ok=True)
EMU=ROOT/'build/emulator-current';sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
parser=argparse.ArgumentParser();parser.add_argument('--debug',action='store_true');args=parser.parse_args()
elf=ROOT/'mode74/Qbert-mode74-native-test.elf';rom=elf.with_suffix('.uze')
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())==4}
config=OUT/'config.cfg';config.write_text('ResidentBootloader=0\nRenderPath=3\nEspAtFirmwareProfile="2"\nSpiRamPagesMode=3\nSerialRoute="1"\nEspEmulationModel="1"\nBaud="9600"\nUartProfile="1"\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--data-dir',str(OUT/'runtime'),'--config',str(config),'--api-port',str(port),str(rom)],env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=CUzeboxEXApi(port=port,timeout=30)
try:
 api.wait_ready(20);api.command('DIAGNOSTICS ENABLE');api.command('DIAGNOSTICS MASK 5');api.command('SCANLINE_PROFILE ENABLE');api.command('STACK_PROBE ON');api.command('VIDEO_BEAM ENABLE')
 api.command('SCREENSHOT_SETTINGS PRESET WIDTH256');api.command('SCREENSHOT_SETTINGS SET X_WIDTH 576');api.command('SCREENSHOT_SETTINGS SET Y_SCALE 2')
 def read(name):return bytes(api.command(f'READ_MEM SRAM {symbols[name][0]} {symbols[name][1]}')['values'])
 def frames(n):api.command(f'RUN_FRAMES {n}');api.wait_run_complete(60)
 frames(30)
 assert api.command('SCREENSHOT '+str(OUT/'native-shader.png')).get('ok')
 api.command('SCREENSHOT_SETTINGS SET X_WIDTH 1440');api.command('SCREENSHOT_SETTINGS SET Y_SCALE 1');api.command('SCREENSHOT_SETTINGS SET BYPASS_FILTERS 1');api.command('SCREENSHOT_SETTINGS SET SAMPLING NEAREST')
 world=np.frombuffer((ROOT/'mode74/native-test-world.bin').read_bytes(),dtype=np.uint8).reshape(136,136)
 header=(ROOT/'data/QbertCoprocAssets.h').read_text();palette=[int(x) for x in re.search(r'cp_palette\[\].*?=\s*\{(.*?)\};',header,re.S)[1].replace('\n','').split(',') if x.strip()]
 rgb=np.array([[(v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*85] for v in palette],dtype=np.uint8)
 rows=np.array([i*8+j for i in range(16) for j in [0,0,1,1,2,2,3,4,4,5,5,6,6,7]])
 phases=[];cycle_bytes=0
 for fy in range(8):
  for fx in range(8):
   api.command(f'WRITE_MEM SRAM {symbols["native_fine_x"][0]} {fx}')
   api.command(f'WRITE_MEM SRAM {symbols["native_fine_y"][0]} {fy}')
   frames(3)
   assert list(read('native_late'))==[0,0,0],('Missed scanline deadline',fx,fy,list(read('native_late')))
   path=OUT/'cycles.png';assert api.command('SCREENSHOT '+str(path)).get('ok')
   im=Image.open(path);meta=json.loads(im.info['CUEX.Capture']);assert meta['cycle_exact_x'] and meta['source_valid'],meta
   actual=np.array(im.convert('RGB'));assert actual.shape==(225,1440,3),actual.shape
   expected=np.repeat(rgb[world[rows+fy,fx:fx+128]],9,axis=1)
   crop=actual[:224,58:58+1152]
   mismatch=np.argwhere(np.any(crop!=expected,axis=2))
   if len(mismatch):
    details=[dict(physical_y=int(y),logical_y=int(rows[y]+fy),cycle_x=int(x),logical_x=float(x/9+fx),actual=crop[y,x].tolist(),expected=expected[y,x].tolist()) for y,x in mismatch[:12]]
    (OUT/'pixel-failure.json').write_text(json.dumps(dict(fine_x=fx,fine_y=fy,mismatched_cycles=len(mismatch),samples=details),indent=2)+'\n')
    raise AssertionError(('Native shader pixel/timing mismatch',fx,fy,len(mismatch),details[:3]))
   assert not np.any(actual[:224,:58]) and not np.any(actual[:224,58+1152:]),('Viewport leaked into border',fx,fy)
   cycle_bytes+=crop.size;phases.append([fx,fy])
  print(f'Checked fine camera y={fy}: 8 phases',flush=True)
 scan=[]
 for start in range(20,244,50):scan+=api.command(f'SCANLINE_PROFILE ROWS {start} {min(50,244-start)}')['rows']
 assert all(r['valid'] and r['line_cycles']==1820 for r in scan),scan
 assert api.command('DIAGNOSTICS STATUS')['events']==0
 result=dict(late=list(read('native_late')),fields=int.from_bytes(read('native_fields'),'little'),updates=int.from_bytes(read('native_updates'),'little'),stack=api.command('STACK_PROBE STATUS'),scan=api.command('SCANLINE_PROFILE ROWS 80 8'),beam=api.command('VIDEO_BEAM STATUS'),diagnostics=api.command('DIAGNOSTICS STATUS'))
 result.update(result='PASS',complete_game_port=False,gameplay_fps_measured=False,native_canvas=[128,128],physical_rows=224,pixel_cycles=9,fine_camera_phases=len(phases),emitted_rgb_bytes_compared=cycle_bytes,scanline_rows_checked=len(scan),rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
 (OUT/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k not in ['scan','beam','stack','diagnostics']},indent=2))
finally:
 api.close();proc.terminate();proc.wait(timeout=10);log.close()
