#!/usr/bin/env python3
"""Exercise one-field keyboard/joypad taps across live raft work phases."""
import argparse,ctypes as C,hashlib,json
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed,party_from_original
from party_wire import Raft
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft']
 names=('oregon_raft_view','oregon_raft_input_field','oregon_raft_graphics_cycles','oregon_raft_presented','bufferedKey','bufferedKeyShifted');s={n:symbol(elf,n) for n in names}
 with Emulator(args.emulator,rom) as emu:
  p=party_from_original(json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())['checkpoints']['the_dalles']['state']);seed(emu,p)
  emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
  read=lambda n,count:int.from_bytes(emu.read('SRAM',s[n],count),'little')
  view=lambda:read('oregon_raft_view',1)
  emu.wait(lambda:programs.active(emu,'raft') and view()==1);emu.press(8);emu.wait(lambda:view()==3);emu.press(8);emu.wait(lambda:view()==10);emu.press(8)
  emu.wait(lambda:read('oregon_raft_input_field',2)!=0,step=1,frames=50)
  assert read('oregon_raft_graphics_cycles',4)==0,'missed the first in-progress graphics clock'
  # Both one-field inputs arrive after the first USR boundary, while foreground
  # counting is still active; both mean one pending positive steering sample.
  emu.write('SRAM',s['bufferedKeyShifted'],b'\x1c');emu.write('SRAM',s['bufferedKey'],b'\x1c');emu.command('SET_INPUT 0 128 1');emu.run(1);emu.command('CLEAR_INPUT 0')
  assert read('bufferedKey',1)==0,'VSYNC did not harvest the keyboard tap'
  r=lambda:Raft.from_buffer_copy(emu.read('SRAM',s['oregon_raft_presented'],C.sizeof(Raft)))
  emu.wait(lambda:r().tick>=2,step=1,frames=100);q=r();assert (q.tick,q.position,q.direction)==(2,15,0),(q.tick,q.position,q.direction)
  # A keyboard-only tap and then a joypad-only tap each change the next sample.
  emu.write('SRAM',s['bufferedKeyShifted'],b'\x1a');emu.write('SRAM',s['bufferedKey'],b'\x1a');emu.run(1)
  emu.wait(lambda:r().tick>=3,step=1,frames=100);q=r();assert (q.tick,q.position,q.direction)==(3,14,-1),(q.tick,q.position,q.direction)
  emu.command('SET_INPUT 0 128 1');emu.run(1);emu.command('CLEAR_INPUT 0')
  emu.wait(lambda:r().tick>=4,step=1,frames=100);q=r();assert (q.tick,q.position,q.direction)==(4,14,0),(q.tick,q.position,q.direction)
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),sd_input_files=['OREGON85.UZE'],simultaneous_one_field_taps_during_graphics_work=True,keyboard_only_one_field_tap=True,joypad_only_one_field_tap=True,scope='Actual AVR VSYNC latch with driver-level translated keyboard bytes and real emulated joypad edges; physical keyboard scan signaling remains a hardware check.')
 (ROOT/'tests/results/raft_input_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
