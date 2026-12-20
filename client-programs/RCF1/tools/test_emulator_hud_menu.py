"""Actual release overview, racing music, live HUD and START menu regression."""
import socket,json,time,re,os
from pathlib import Path
R=Path(__file__).resolve().parents[1];s=(R/'default/RcProAm.map').read_text().split('Linker script and memory map',1)[1]
def address(n):
 m=re.search(r'\.(?:bss|data)\.'+n+r'\s+0x([0-9a-f]+)',s) or re.search(r'0x([0-9a-f]+)\s+'+n+r'\s*$',s,re.M)
 assert m,n;return int(m[1],16)-0x800000
with socket.create_connection(('127.0.0.1',int(os.environ.get('RCP_EMULATOR_PORT','24682'))),timeout=10) as sock:
 f=sock.makefile('rwb');json.loads(f.readline())
 def cmd(v):
  f.write((v+'\n').encode());f.flush();v=json.loads(f.readline());assert v.get('ok'),v;return v
 def read(n,count=1):return cmd(f'READ_MEM SRAM {address(n)} {count}')['values']
 def music_is_race():
  header=(R/'audio/title_adpcm4.h').read_text()
  count=int(re.search(r'M18_ADPCM_MENU_SEG_COUNT (\d+)U',header)[1])
  records=[tuple(map(int,r)) for r in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',header)]
  p=read('spiram_adpcm_music_stream_start',3);offset=p[0]|p[1]<<8|p[2]<<16
  return offset>=0x20000+records[count][0]
 def press(b):cmd(f'SET_INPUT 0 {b} 12');time.sleep(.25);cmd('CLEAR_INPUT 0');time.sleep(.25)
 def shot(n):cmd('SCREENSHOT '+(R/f'default/hud-{n}.bmp').as_posix())
 assert cmd('GET_ROM_INFO')['name']=='RCF1';deadline=time.monotonic()+60
 while read('rcproam_vm_ready')!=[1]:assert time.monotonic()<deadline;time.sleep(.1)
 assert read('ui')==[0];press(8);press(8)
 for track in range(7):
  assert read('ui',6)[5]==track
  assert read('rcproam_vm_analysis')==[1]
  shot('overview'+str(track+1));press(4);shot('mirror'+str(track+1));press(4);press(128)
 press(8);assert read('ui')==[7]
 assert read('rcp_series',20)[16]==14
 press(256);press(32);press(256);press(32);press(256)
 press(16);press(16);press(256);press(32);press(256)
 assert read('rcp_series',20)[16]==0 and read('rcp_series',4)==[0,1,2,2]
 press(8);time.sleep(9)
 assert read('ui')==[5] and read('rcproam_vm_band_rows')==[1] and read('rcproam_vm_hud_active')==[1]
 assert read('spiram_adpcm_music_active')==[1] and music_is_race();shot('race')
 late=read('rcp_mux_late')[0];cmd('SET_INPUT 0 1 600');time.sleep(4)
 cmd('CLEAR_INPUT 0');shot('driving');assert read('rcp_late_prepares')==[0]
 print('HUD sprite deadline counter',late,read('rcp_mux_late')[0],flush=True)
 press(8);assert read('ui')==[8] and music_is_race();shot('pause');clock=read('results',2)
 time.sleep(.7);assert read('results',2)==clock and read('rcproam_vm_analysis')==[1]
 press(8);assert read('ui')==[5];time.sleep(.5);assert read('results',2)!=clock
 assert read('rcproam_vm_analysis')==[0] and read('rcproam_vm_band_rows')==[1];shot('resume')
 press(8);press(32);press(256);assert read('ui')==[5] and read('race_phase')==[255]
 time.sleep(9);assert read('spiram_adpcm_music_active')==[1]
 press(8);press(32);press(32);press(256);assert read('ui')==[0] and not music_is_race()
 press(8);press(8);press(8);press(8);time.sleep(9)
 cmd('PAUSE');cmd(f'WRITE_MEM SRAM {address("race_prog")+1} 4');cmd('RESUME')
 deadline=time.monotonic()+2
 while read('race_phase')!=[4]:assert time.monotonic()<deadline;time.sleep(.01)
 time.sleep(.2);assert read('gui_have')==[6] and read('gui_n')==[6]
 assert read('rcp_late_prepares')==[0];shot('finish-complete')
 print('PASS normal release: 14 complete previews, permanent HUD, music during racing, sprite-free paused menu, frozen clock, resume/restart/quit')
 cmd('QUIT')
