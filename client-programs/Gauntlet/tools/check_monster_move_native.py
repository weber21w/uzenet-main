"""Actual helpers/SPI and call cycles before and after the Move conversion."""
import json,hashlib,struct,sys
from emulator_calls import Calls,ROOT
OUT=ROOT/'build/move-asm'

def check(firmware,folder):
 rows=[]
 with Calls(firmware,folder) as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
  c.put('s240_enabled',0);c.put('s240_busy',1);c.put('cached_x',255);c.put('cached_y',255)
  c.write('SPIRAM',0,bytes(131072));pointer=(c.sym['s240_pair_lut']&4095)+200
  for kind in (3,18,19,20,21,22,23,24):
   for scenario in ('moving','blocked','contact'):
    slot=90;near=scenario=='contact';wall=scenario=='blocked'
    mem=bytearray(2048);mem[0x100:0x120]=bytes([128])*32;mem[0x380:0x400]=bytes([128])*128
    mem[0x300:0x380]=bytes([255 if wall else 0])*128
    mem[0x10a]=slot;mem[0x400+slot]=kind;mem[0x480+slot]=mem[0x500+slot]=80
    mem[0x580+slot]=3;mem[0x75]=mem[0x73]=slot;mem[0x65]=100
    mem[0x39:0x43]=bytes([128])*10;mem[0x2f:0x39]=bytes([128])*10
    c.write('SPIRAM',97088,mem);c.call('NesCache',[(24,1,1)])
    for address,size in ((4128,3840),(7968,3840),(88384,3840),(92224,3840),(96064,1024),(15808,128)):
     c.write('SPIRAM',address,bytes(size))
    c.write('SPIRAM',15808+slot,bytes([kind]))
    # Nonzero art and armour tables exercise real drawing/damage transfers.
    c.write('SPIRAM',16192,bytes(range(160)));c.write('SPIRAM',16352,bytes([7])*24)
    c.write('SPIRAM',107384,bytes([41,42,43,44,0])*8)
    record=struct.pack('<6BH',20,20,kind,0,3,1,0)
    c.write('SRAM',pointer,record);c.write('SPIRAM',96064+slot*8,record)
    for name,value,size in (('player_count',1,1),('player_enabled',1,1),('player_health',500,2),('player_px',168 if near else 224,2),('player_py',168 if near else 224,2),('player_invulnerable',0,1),('player_effects',0,4),('player_class',3,1),('player_upgrades',0,1),('player_repellent',0,1),('game_frame',0,2),('monster_animation_phase',4,1),('sprite_count',0,1),('monster_active',1,1)):
     c.put(name,value,size)
    _,cycles=c.call('Move',[(24,slot,1),(22,pointer,2)])
    state=dict(record=list(c.api.memory('SRAM',pointer,8)),health=list(c.api.memory('SRAM',c.sym['player_health'],2)),spi=hashlib.sha256(c.api.memory('SPIRAM',0,131072)).hexdigest())
    rows.append(dict(kind=kind,scenario=scenario,cycles=cycles,state=state))
 return dict(cases=rows,minimum_stack_guard=c.minimum_guard)

def main():
 before=json.loads((OUT/'native.json').read_text())['before'] if '--reuse-baseline' in sys.argv else check(OUT/'before',OUT/'calls-before')
 after=check(ROOT/'default',OUT/'calls-after')
 for a,b in zip(before['cases'],after['cases']):assert a['state']==b['state'],(a,b)
 report=dict(passed=True,before=before,after=after,savings=[dict(kind=a['kind'],scenario=a['scenario'],cycles=a['cycles']-b['cycles']) for a,b in zip(before['cases'],after['cases'])])
 (OUT/'native.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(dict(passed=True,savings=report['savings'],guards=[before['minimum_stack_guard'],after['minimum_stack_guard']])))
if __name__=='__main__':main()
