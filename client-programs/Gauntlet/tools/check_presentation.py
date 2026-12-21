"""Ending SPI marquee and modal clock/inputs on the actual AVR image."""
import json,struct,re,hashlib
from itertools import product
from emulator_calls import Calls,ROOT,OUT
from level_compression import decode
folder=ROOT/'build/presentation'
header=(ROOT/'ending_data.h').read_text()
def constant(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
asset=(OUT/'ENDING.DAT').read_bytes();length=struct.unpack_from('<H',asset)[0]
scene=decode(bytes(constant('ENDING_SCREEN_SIZE')),asset[4:4+length])
with Calls(OUT,folder/'calls') as c:
 c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
 c.write('SPIRAM',16,scene)
 clocks=0
 for mode,clock,room in product(range(6),(0,1,255,65535),(0,1,1800)):
  c.put('link_state',0);c.put('sync_flags',1)
  c.put('joypad1_status_lo',0x108,2);c.put('joypad2_status_lo',0x81,2)
  c.put('game_frame',clock,2);c.put('room_frames',room,2)
  c.call('RouteTick',[(24,mode,1)])
  expected=max(0,room-1) if mode==1 else max(0,clock-1) if mode==3 else (clock+1)&65535 if mode==0 else clock
  assert int.from_bytes(c.api.memory('SRAM',c.sym['game_frame'],2),'little')==expected,(mode,clock,room)
  assert int.from_bytes(c.api.memory('SRAM',c.sym['room_frames'],2),'little')==(max(0,room-1) if mode==1 else room)
  regs=c.api.command('READ_REGS')['regs'];assert regs[24]|regs[25]<<8==0x189
  clocks+=1
 frames=[0,1,2,3,4,215,216,217,255,256,511,944,constant('ENDING_SCROLL_FRAMES')-2,constant('ENDING_SCROLL_FRAMES')-1,0]
 stride=constant('ENDING_SCROLL_STRIDE')
 for frame in frames:
  c.call('SceneScroll',[(24,frame,2),(22,stride,2),(20,3189+192*62+2,2)])
  for row in range(8):
   address=constant('ENDING_SCROLL_BASE')+(frame&3)*stride*8+row*stride+(frame>>2)
   expected=scene[address-16:address-16+54]
   actual=c.api.memory('SPIRAM',3189+(192+row)*62+2,54)
   assert actual==expected,(frame,row)
  assert c.api.memory('SRAM',c.sym['s240_busy'],1)==b'\0'
 report=dict(passed=True,modal_clock_cases=clocks,marquee_frames=frames,guard=c.minimum_guard,rom_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
(folder/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
