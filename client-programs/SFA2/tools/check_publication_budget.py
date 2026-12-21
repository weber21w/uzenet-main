"""Measure the linked publication commit independently of interrupt time."""
import hashlib,json,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sys.path.insert(0,str(R.parent/'SpiRamTiles/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
class CPU(avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
 def before_step(self):
  if self.pc==sym['walk_publish_commit']:self.begin=self.cycles
  if self.pc==sym['walk_presented']:self.end=self.cycles
cpu=CPU('probe');rom=(O/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
maximum=0;cases=0
for menu in (0,1):
 for cam in range(0,241,2):
  cpu.mem[:]=bytes(len(cpu.mem));cpu.r=[0]*32;cpu.cycles=0;cpu.c=cpu.z=cpu.s=0
  for n,v in [('back',62),('walk_front',61),('camera',cam),('base_scroll',cam),('walk_ready',1),('first_render_line',73),('render_lines_count',118),('game_menu',menu),('super_bg',2 if menu else 0)]:cpu.mem[sym[n]]=v
  cpu.mem[sym['history_graphics']:sym['history_graphics']+8]=b'\xff'*8
  for i in range(2):cpu.mem[sym['frame_cache']+i*14+4]=128
  cpu.run(sym['Present'],-1);cycles=cpu.end-cpu.begin;maximum=max(maximum,cycles)
  assert cpu.mem[sym['walk_busy']]==0 and cpu.mem[sym['walk_front']]==62 and cpu.mem[sym['back']]==61
  assert cpu.mem[sym['render_lines_count']]==(110 if menu else 118)
  assert cpu.mem[sym['first_render_line']]==(80 if menu else 73)
  assert int.from_bytes(cpu.mem[sym['walk_scanstart']:sym['walk_scanstart']+2],'little')==sym['walk_scanrows']+(21 if menu else 0)
  # Eight reserved whole lines leave ample time even budgeting 650 cycles per
  # interrupt. Real interrupt interaction is checked by check_present_boundary.
  assert cycles<8*(1820-650),(menu,cam,cycles)
  cases+=1
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,max_commit_foreground_cycles=maximum,reserved_whole_scanlines=8,conservative_foreground_allowance=8*(1820-650),interrupt_timing_test='present-boundary-checks.json')
(O/'publication-budget-checks.json').write_text(json.dumps(report,indent=2));print(report)
