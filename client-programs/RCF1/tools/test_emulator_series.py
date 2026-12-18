"""Exercise release menus, mirrored banks, series advancement and upgrades."""
import json,re,socket,time,os
from pathlib import Path
R=Path(__file__).resolve().parents[1]
symbols=(R/'default/RcProAm.map').read_text().split('Linker script and memory map',1)[-1]
def address(name):
 m=re.search(r'\.(?:bss|data)\.'+name+r'\s+0x([0-9a-f]+)',symbols) or re.search(r'0x([0-9a-f]+)\s+'+name+r'\s*$',symbols,re.M)
 assert m,name
 return int(m[1],16)-0x800000
with socket.create_connection(('127.0.0.1',int(os.environ.get('RCP_EMULATOR_PORT','24680'))),timeout=10) as connection:
 stream=connection.makefile('rwb');json.loads(stream.readline())
 def command(s):
  stream.write((s+'\n').encode());stream.flush();v=json.loads(stream.readline());assert v.get('ok'),v;return v
 def read(name,n=1):return command(f'READ_MEM SRAM {address(name)} {n}')['values']
 def write(name,values,offset=0):command(f'WRITE_MEM SRAM {address(name)+offset} '+' '.join(map(str,values)))
 def press(button):
  command(f'SET_INPUT 0 {button} 12');time.sleep(.25);command('CLEAR_INPUT 0');time.sleep(.25)
 def screenshot(name):command('SCREENSHOT '+(R/f'default/series-{name}.bmp').as_posix())
 assert command('GET_ROM_INFO')['name']=='RCF1'
 deadline=time.monotonic()+60
 while read('rcproam_vm_ready')!=[1]:
  assert time.monotonic()<deadline;time.sleep(.1)
 assert read('ui')[0]==0;screenshot('title')
 press(8);assert read('ui')[0]==1;screenshot('setup')
 press(8);assert read('ui')[0]==2
 for track in range(7):
  assert read('ui',6)[5]==track and read('rcp_track_bank')==[18+2*track]
  press(4);assert read('ui',6)[5]==128+track and read('rcp_track_bank')==[32+2*track]
  screenshot('mirror'+str(track+1));press(4)
  press(128)
 assert read('ui',6)[5]==0
 press(1);assert read('ui')[0]==1
 for i in range(3):press(32)
 press(128);assert read('ui',6)[5]==64
 press(8);assert read('ui')[0]==2;screenshot('gp-preview')
 press(8);assert read('ui')[0]==7 and read('rcp_series',22)[16]==0
 press(256);assert read('rcp_series',22)[3]==0;screenshot('car-before')
 for round in range(3):
  if round:
   balance=read('rcp_series',22)[16];press(256)
   assert read('rcp_series',22)[3]==round
   assert read('rcp_series',22)[16]==balance-2*round
   screenshot('car-round'+str(round+1))
  press(8);assert read('ui')[0]==5 and read('race_phase')==[255]
  assert read('rcp_track_bank')==[[18,34,22][round]]
  time.sleep(9);assert read('race_phase')[0] in (1,2)
  startlate=read('rcp_mux_late')[0];command('SET_INPUT 0 1 240');time.sleep(4);command('CLEAR_INPUT 0')
  assert read('rcp_late_prepares')==[0]
  assert read('rcp_mux_late')[0]==startlate,'sprite deadline counter increased during driving'
  print('Round',round+1,'sprite deadline counter',startlate,read('rcp_mux_late')[0],flush=True)
  screenshot('race'+str(round+1))
  # Completed-result fixture tests the UI state transition, not lap simulation.
  command('PAUSE');write('results',[1,2,3,4],40);write('results',[15,0],44)
  write('race_phase',[4]);command('RESUME')
  deadline=time.monotonic()+6
  while read('ui')[0]!=6:
   assert time.monotonic()<deadline;time.sleep(.1)
  totals=read('results',36)[28:36];assert totals==[10*(round+1),0,6*(round+1),0,4*(round+1),0,2*(round+1),0]
  screenshot('analysis'+str(round+1));press(8)
  assert read('ui')[0]==(7 if round<2 else 1)
 print('PASS release: all normal/mirror banks, 3 GP rounds, per-race setup, purchases, cumulative points, final results and menu return')
 command('QUIT')
