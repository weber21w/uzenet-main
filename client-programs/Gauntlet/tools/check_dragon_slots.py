"""Six-slot dragon firing equivalence and cycles against the saved cartridge."""
import json,struct
from emulator_calls import Calls,ROOT,OUT
folder=ROOT/'build/dragon-slots'
def run(firmware,name):
 rows=[]
 with Calls(firmware,folder/name) as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
  c.put('s240_enabled',0);c.put('s240_busy',1)
  scratch=c.sym['s240_pair_lut']+200
  original=bytearray((ROOT/'build/levels/099.cpu').read_bytes()[:2048])
  for state in (16,64,72):
   for mask in range(64):
    ram=original.copy();ram[0x180:0x183]=bytes([61,66,71]);ram[0x187]=state
    ram[0x600+61]=0;ram[0x480+61]=88;ram[0x500+61]=96
    c.write('SPIRAM',97088,ram)
    shots=b''.join(struct.pack('<HHBB',300+i,400+i,2,77 if mask&(1<<i) else 0) for i in range(6))
    c.write('SPIRAM',120160,shots);c.call('NesCache',[(24,1,1)])
    c.write('SRAM',scratch,struct.pack('<6BH',22,24,27,state,100,1,0))
    c.put('player_px',216,2);c.put('player_py',272,2);c.put('game_frame',19,2)
    _,cycles=c.call('Dragon',[(24,61,1),(22,scratch,2)])
    c.call('NesCache',[(24,0,1)])
    result=c.api.memory('SPIRAM',120160,36)
    free=next((i for i in range(5,-1,-1) if not mask&(1<<i)),None)
    if free is None or state==72:assert result==shots
    else:
     for i in range(6):
      expected=struct.pack('<HHBB',184,200,128,62) if i==free else shots[i*6:i*6+6]
      assert result[i*6:i*6+6]==expected,(state,mask,i)
    rows.append(dict(state=state,mask=mask,cycles=cycles,shots=result.hex(),
      mirror=c.api.memory('SPIRAM',97088,2048).hex(),actor=c.api.memory('SPIRAM',96064+61*8,8).hex()))
 return rows
before=run(folder/'before','old-calls');after=run(OUT,'new-calls')
saved=[]
for a,b in zip(before,after):
 saved.append(a['cycles']-b['cycles'])
 assert {k:v for k,v in a.items() if k!='cycles'}=={k:v for k,v in b.items() if k!='cycles'},(a['state'],a['mask'])
assert min(saved)>0
report=dict(passed=True,cases=len(after),cycle_saving_min=min(saved),cycle_saving_max=max(saved),cycle_saving_total=sum(saved))
(folder/'dragon-cases.json').write_text(json.dumps(dict(before=before,after=after))+'\n')
(folder/'dragon-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
