"""Native display preview: terrain semantics, ABI, and immutable game memory."""
from pathlib import Path
import json,struct,hashlib
from emulator_calls import Calls,ROOT
from missing_gameplay_fixture import build

def main():
 folder=ROOT/'build/local-preview/native';cases=[]
 with Calls(build(),folder,resident_bootloader=False) as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0');c.put('s240_enabled',0);c.put('s240_busy',1)
  c.write('SPIRAM',0,bytes(131072));pointer=(c.sym['s240_pair_lut']&4095)+200
  for name,val,size in [('link_state',3,1),('player_health',900,2),('player_class',3,1),('player_upgrades',0,1),('player_attack',0,1),('player_exit',0,1),('player_teleport',0,1),('player_transition',0,1),('monster_paused',0,1),('player_effects',0,4),('player_px',100,2),('player_py',100,2),('preview_confirm',0,2),('vsync_counter',0,2),('input_latched',0,1),('preview_pad',128,2)]:c.put(name,val,size)
  spi_before=c.api.memory('SPIRAM',0,131072)
  def trial(label,start,expected,changes=()):
   for name,val,size in changes:c.put(name,val,size)
   c.write('SRAM',pointer,struct.pack('<HHB',*start));before=c.api.memory('SRAM',256,(c.sym['__bss_end']&65535)-256)
   _,cycles=c.call('PreviewLocal',[(24,pointer,2)])
   after=c.api.memory('SRAM',256,len(before));actual=struct.unpack('<HHB',after[pointer-256:pointer-251]);assert actual==expected,(label,actual,expected)
   masked=bytearray(after);masked[pointer-256:pointer-251]=before[pointer-256:pointer-251]
   assert masked==before,(label,'modified live SRAM',[(i+256,b,a) for i,(b,a) in enumerate(zip(before,masked)) if b!=a][:12])
   cases.append(dict(label=label,cycles=cycles,result=actual))
  trial('live-right',(100,100,0),(103,100,2))
  trial('pending-plus-live',(100,100,0),(106,100,2),[('local_input',128,2),('input_latched',1,1)])
  trial('wrap',(510,100,0),(4,100,2))
  trial('reverse-live',(100,100,0),(100,100,6),[('preview_pad',64,2)])
  trial('diagonal',(100,100,0),(104,104,1),[('local_input',160,2),('preview_pad',160,2)])
  for flag in ('player_attack','player_exit','player_teleport','player_transition','monster_paused'):
   trial(flag,(100,100,0),(100,100,0),[(flag,1,1)]);c.put(flag,0)
  for pad in (256,512,1,8,4):
   trial('hold-'+str(pad),(100,100,0),(100,100,0),[('input_latched',0,1),('preview_pad',pad|128,2)])
  trial('stale',(100,100,0),(100,100,0),[('preview_pad',128,2),('vsync_counter',8,2)])
  trial('clock-wrap',(100,100,0),(103,100,2),[('vsync_counter',1,2),('preview_confirm',65535,2)])
  trial('offline',(100,100,0),(100,100,0),[('link_state',0,1)])
  c.put('link_state',3);c.put('vsync_counter',0,2);c.put('preview_confirm',0,2)
  assert c.api.memory('SPIRAM',0,131072)==spi_before,'Floor preview wrote SPI state'
  # A fully solid terrain map must reject every movement without interactions.
  c.write('SPIRAM',88384,bytes([1])*3840);spi_before=c.api.memory('SPIRAM',0,131072)
  trial('solid',(100,100,0),(100,100,2))
  assert c.api.memory('SPIRAM',0,131072)==spi_before,'Preview wrote SPI state'
  report=dict(passed=True,cases=cases,minimum_stack_guard=c.minimum_guard,live_sram_unchanged=True,spi_unchanged=True)
  (folder/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
