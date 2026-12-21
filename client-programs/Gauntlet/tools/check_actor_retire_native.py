"""Real SPI/list/render helpers: removal equivalence, ABI and local cycles."""
import hashlib,json,struct
from emulator_calls import Calls,ROOT
OUT=ROOT/'build/remove-asm'
def run(firmware,folder):
 rows=[]
 with Calls(firmware,folder) as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
  c.put('s240_enabled',0);c.put('s240_busy',1)
  pointer=(c.sym['s240_pair_lut']&4095)+200
  for kind in (3,18,19,22,24,25,26,27,28,30,40,45):
   c.write('SPIRAM',0,bytes(131072));slot=90
   mem=bytearray(2048);mem[0x100:0x120]=bytes([128])*32;mem[0x380:0x400]=bytes([128])*128
   mem[0x10a]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=mem[0x500+slot]=80
   mem[0x580+slot]=3;mem[0x65]=100;mem[0x180:0x183]=bytes([91,slot,92])
   c.write('SPIRAM',97088,mem);c.call('NesCache',[(24,1,1)])
   # Patterned permanent floor layers expose wrong addresses/order.
   c.write('SPIRAM',80704,bytes(range(256))*30)
   c.write('SPIRAM',15808+slot,bytes([kind]))
   record=struct.pack('<6BH',20,20,kind,2,3,1,9)
   c.write('SRAM',pointer,record);c.write('SPIRAM',96064+slot*8,record)
   # Dragon removal must only clear its own shots, including slot five.
   shotptr=(c.sym['s240_pair_lut']&4095)+220
   for i in range(6):
    c.write('SRAM',shotptr,struct.pack('<HHBB',80+i,120+i,i,91 if i%2 else 92))
    c.call('FireballPut',[(24,i,1),(22,shotptr,2)])
   for name,value in (('monster_active',7),('cached_x',255),('cached_y',255),('sprite_count',0)):
    c.put(name,value)
   _,cycles=c.call('Remove',[(24,slot,1),(22,pointer,2)])
   state=dict(record=list(c.api.memory('SRAM',pointer,8)),active=list(c.api.memory('SRAM',c.sym['monster_active'],1)),spi=hashlib.sha256(c.api.memory('SPIRAM',0,131072)).hexdigest(),cache=hashlib.sha256(c.api.memory('SRAM',c.sym['s240_cache'],640)).hexdigest())
   rows.append(dict(kind=kind,cycles=cycles,state=state))
  walk=[]
  for kind in (0,1,3,7,10,13,14,18,26,62,70,79,80,255):
   c.put('player_keys',9);value,cycles=c.call('Walkover',[(24,kind,1)])
   walk.append(dict(kind=kind,value=value,cycles=cycles))
  return dict(cases=rows,walk=walk,stack_guard=c.minimum_guard)
before=run(OUT/'before',OUT/'calls-before');after=run(ROOT/'default',OUT/'calls-after')
for a,b in zip(before['cases'],after['cases']):assert a['state']==b['state'],(a,b)
for a,b in zip(before['walk'],after['walk']):assert a['value']==b['value'],(a,b)
report=dict(passed=True,before=before,after=after,savings=[dict(kind=a['kind'],cycles=a['cycles']-b['cycles']) for a,b in zip(before['cases'],after['cases'])],walk_savings=[dict(kind=a['kind'],cycles=a['cycles']-b['cycles']) for a,b in zip(before['walk'],after['walk'])])
(OUT/'native.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before','after')}))
