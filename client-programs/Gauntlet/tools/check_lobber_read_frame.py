"""Real SPI projectile reads, ABI and cycles versus the preceding cartridge."""
import json,struct
from emulator_calls import Calls,ROOT,OUT
folder=ROOT/'build/lobber-read-frame'
def run(firmware,name):
 rows=[]
 with Calls(firmware,folder/name) as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
  c.put('s240_enabled',0);c.put('s240_busy',1)
  scratch=c.sym['s240_workspace']
  for seed in range(16):
   ram=bytes((seed*17+i*73)&255 for i in range(256))
   flat=bytes((seed+i*19)&255 for i in range(36))
   c.write('SPIRAM',97088,ram);c.write('SPIRAM',120160,flat)
   for slot in range(10):
    c.write('SRAM',scratch,bytes([165]*8))
    _,cycles=c.call('FireballGet',[(24,slot,1),(22,scratch+1,2)])
    actual=c.api.memory('SRAM',scratch,8)
    expected=bytes([165]*5)+b'\0'
    if slot<6:expected=flat[slot*6:slot*6+6]
    elif not ram[0x42-slot]&128:
     expected=struct.pack('<HHBB',ram[0x4c-slot]*2+(ram[0x60-slot]>>7),
       ram[0x56-slot]*2+(ram[0x64-slot]>>7),ram[0x2e-slot]>>2,(ram[0x38-slot]+1)&255)
    assert actual==b'\xa5'+expected+b'\xa5',(seed,slot,actual,expected)
    rows.append(dict(seed=seed,slot=slot,data=actual.hex(),cycles=cycles))
  return rows,c.minimum_guard
old,old_guard=run(folder/'before','old-calls');new,new_guard=run(OUT,'new-calls')
saved=[]
for a,b in zip(old,new):
 assert a['data']==b['data']
 difference=a['cycles']-b['cycles']
 assert difference==(16 if a['slot']>=6 else 0),(a,b)
 if a['slot']>=6:saved.append(difference)
report=dict(passed=True,cases=len(new),lobber_cases=len(saved),saved_cycles_per_lobber_read=16,
 old_stack_guard=old_guard,new_stack_guard=new_guard)
(folder/'measurements.json').write_text(json.dumps(dict(before=old,after=new))+'\n')
(folder/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
