"""Offline extraction of original SMS presentation paths, never game playback."""
import json
from pathlib import Path
from source_game import SourceGame,ROOT
OUT=ROOT/'assets/presentation/reference'

def begin(entry,stage=0,rescued=5):
 g=SourceGame();s=g.sms;s.cpu.clear_breakpoint(0xff00)
 for at,value in ((0xc102,stage),(0xc14c,rescued),(0xc14e,rescued),(0xc040,0),(0xc092,0),(0xc089,0)):
  g.set(at,value)
 s.cpu.pc=entry;s.cpu.sp=0xdff0;s.joy=255
 return g

def main():
 OUT.mkdir(parents=True,exist_ok=True)
 # Capture every other actual source field of the parachute intro, beginning
 # at its own first script call rather than including ROM decompression time.
 g=begin(0x020d);s=g.sms;s.cpu.set_breakpoint(0x027f)
 for _ in range(262*500):
  s.run_scanline()
  if s.cpu.pc==0x027f:break
 else:raise RuntimeError('Intro entry not reached')
 s.cpu.clear_breakpoint(0x027f);s.cpu.set_breakpoint(0x028b)
 intro=OUT/'intro';intro.mkdir(exist_ok=True)
 for frame in range(500):
  s.run_frame()
  if not frame%2:s.render().save(intro/f'{frame:03}.png')
  if g.get(0xc040):break
 else:raise RuntimeError('Intro did not finish')
 for stale in intro.glob('*.png'):
  if int(stale.stem)>frame:stale.unlink()
 (intro/'timing.json').write_text(json.dumps({'source_fields':frame+1,'sampling_fields':2,'source_entry':'$027f/$3474'},indent=2)+'\n')
 print('intro',frame+1,flush=True)
 cases=[(f'entry{i}',0x0339,i,5)for i in range(6)]+[('supplies',0x0339,0,5)]
 for name,entry,stage,rescued in cases:
  g=begin(entry,stage,rescued);s=g.sms
  for _ in range(180):s.run_frame()
  if name=='supplies':
   g.set(0xc069,0);g.set(0xc040,0);g.set(0xc060,0);g.set(0xc061,0);s.cpu.pc=0x03a4;s.cpu.sp=0xdff0
   for _ in range(120):s.run_frame()
  s.render().save(OUT/(name+'.png'));print(name,hex(s.cpu.pc),flush=True)
 # Run each original decompressor and script; no temporary probe outputs
 # are needed to reproduce the checked-in artwork.
 cases=[(f'brief{i}',0x02b1,i,5)for i in range(6)]+[(f'post{i}',0x05ff,i,5)for i in range(6)]+[(f'end{i}',0x06ab,5,i)for i in (0,1,2,4)]
 for name,entry,stage,rescued in cases:
  g=begin(entry,stage,rescued);s=g.sms
  for _ in range(120):s.run_frame()
  s.render().save(OUT/(name+'.png'));print(name,flush=True)
 g=begin(0x076d);g.set(0xc078,1)
 for _ in range(150):g.sms.run_frame()
 g.sms.render().save(OUT/'no-rescue.png')
 for rescued in (0,1,2,4,5):
  g=begin(0x06ab,5,rescued);s=g.sms
  for _ in range(180):s.run_frame()
  g.set(0xc068,2);g.set(0xc060,0);g.set(0xc061,0)
  for _ in range(120):s.run_frame()
  s.render().save(OUT/f'tally{rescued}.png');print('tally',rescued,flush=True)
if __name__=='__main__':main()
