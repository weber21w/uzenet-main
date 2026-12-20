"""Actual AVR SD boot: full-height init, one-line progress, sync and recovery."""
from pathlib import Path
import json,os,shutil,socket,subprocess,time
from emulator_api import Api
from PIL import Image
R=Path(__file__).resolve().parents[1];D=R/'build/loading-avr';D.mkdir(parents=True,exist_ok=True)
symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(R/'default/RcProAm.elf')],text=True).splitlines() if len(v:=line.split())==3}
rom=D/'RcProAm.uze';shutil.copy2(R/'default/RcProAm.uze',rom)
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\nSdTimingPreset=3\n')
log=(D/'emulator.log').open('w');a=None
p=subprocess.Popen([str(R/'build/emulator-sd/cuzebox'),str(rom)],cwd=D,stdout=log,stderr=log,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
def mem(name,n=1,offset=0):return a.memory('SRAM',symbols[name]+offset,n)
def trace():
 a.command('LOGIC_TRACE MASK 6');a.command('LOGIC_TRACE CLEAR');a.command('LOGIC_TRACE ENABLE');a.frames(1);a.command('LOGIC_TRACE DISABLE')
 status=a.command('LOGIC_TRACE STATUS');events=[];seq=status['first_seq']
 while seq<status['first_seq']+status['count']:
  reply=a.command(f'LOGIC_TRACE READ {seq} 256');events+=reply['events'];seq=reply['next_seq']
 falls=[e for e in events if e['type']=='SYNC' and not e['value']]
 intervals=[b['abs_cycle']-a['abs_cycle'] for a,b in zip(falls,falls[1:])]
 edges=[e for e in events if e['type']=='PORTC']
 print('LOAD_TRACE',json.dumps(dict(intervals=sorted(set(intervals)),edges=edges)),flush=True)
 (D/'sync-trace.json').write_text(json.dumps(events,indent=2))
 assert all(v in (910,1819,1820,1821) for v in intervals),sorted(set(intervals))
 if edges:
  assert len(edges) in (2,3),edges
  assert edges[0]['value'] in (7,255) and edges[-1]['value']==0,edges
  assert edges[-1]['abs_cycle']-edges[0]['abs_cycle']==224*6,edges
 if len(edges)==3:
  assert [e['value'] for e in edges]==[7,255,0]
  assert (edges[1]['abs_cycle']-edges[0]['abs_cycle'])%6==0
 return edges
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:assert p.poll() is None;time.sleep(.1)
 assert a is not None
 a.command('LOAD_ROM WAIT '+str(rom));a.command(f'RUN_TO {symbols["SetRenderingParameters"]//2}');a.wait();a.command("STEP_OUT");a.wait()
 assert mem('render_lines_count')==bytes([224]) and mem('first_render_line')==bytes([20])
 a.command('STACK_PROBE CLEAR')
 for init_field in range(600):
  a.frames(1)
  if mem('render_lines_count')==b'\x01':break
 else:raise AssertionError('one-line loader did not start')
 assert mem('render_lines_count')==bytes([1]) and mem('first_render_line')==bytes([120])
 assert mem('rcproam_vm_ram_tiles',224,512)==bytes([255])*224
 widths=[];captured=False;edge_checks=0
 for fields in range(0,1800,20):
  a.frames(20)
  if mem('rcproam_vm_ready')==b'\x01':break
  assert mem('render_lines_count')==b'\x01'
  row=mem('rcproam_vm_ram_tiles',224,512);width=row.count(7)
  assert row==bytes([7])*width+bytes([255])*(224-width)
  assert not widths or width>=widths[-1];widths.append(width)
  if 80<=width<=160 and not captured:
   a.screenshot(D/'loading.png');trace();edge_checks+=1;captured=True
   im=Image.open(D/'loading.png').convert('RGB')
   red_rows=[y for y in range(im.height) if any(im.getpixel((x,y))==(255,0,0) for x in range(im.width))]
   assert len(red_rows)==1,red_rows
   values=[im.getpixel((x,red_rows[0])) for x in range(im.width)]
   strip=[v for v in values if v!=(0,0,0)];n=strip.count((255,0,0))
   assert strip==[(255,0,0)]*n+[(255,255,255)]*(len(strip)-n) and 0<n<len(strip)
 else:raise AssertionError('boot did not finish')
 assert captured and max(widths)>200,widths
 assert mem('render_lines_count')==bytes([192]) and mem('first_render_line')==bytes([36])
 a.screenshot(D/'title.png')
 stack=a.command('STACK_PROBE');gap=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
 assert gap>0,(stack,gap)
 result=dict(passed=True,full_height_sd_init=True,one_loading_line=True,white_then_red=True,monotonic_widths=widths,sync_checks=edge_checks,screen_pixel_check=True,title_restored=True,stack_gap=gap,hardware_tested=False)
 (D/'results.json').write_text(json.dumps(result,indent=2));print(json.dumps(result),flush=True)
finally:
 if a:a.close()
 p.terminate()
 try:p.wait(timeout=5)
 except subprocess.TimeoutExpired:p.kill();p.wait()
 log.close()
