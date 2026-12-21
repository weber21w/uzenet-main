"""Real AVR single-player expiry versus the original projectile pass."""
import json,struct
from emulator_calls import Calls,ROOT
from probe_close_shots import ROM,oracle
OUT=ROOT/'build/fire-overlap'

def main():
 reports=[]
 for label,firmware in (('before',OUT/'lifetime-before'),('after',ROOT/'default')):
  rows=[]
  with Calls(firmware,OUT/('lifetime-calls-'+label)) as c:
   c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
   c.put('s240_enabled',0);c.put('s240_busy',1)
   c.write('SPIRAM',0,bytes(131072))
   for x,y,direction,life in ((148,102,2,1),(148,102,2,64),(252,102,2,64),(102,220,0,64),(4,102,6,64),(102,4,4,64)):
    mem=ROM.copy();mem[:2048]=bytes(2048)
    mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128
    mem[0xa6]=3;mem[0xa7]=128
    mem[0x39:0x43]=[128]*10;mem[0x2f:0x39]=[128]*10
    mem[0x41]=24+direction;mem[0x37]=0;mem[0x2d]=direction
    mem[0x4b]=(x+2)//2;mem[0x55]=(y+2)//2
    c.write('SPIRAM',97088,bytes(mem[:2048]));c.call('NesCache',[(24,1,1)])
    c.put('player_count',1);c.put('player_class',3);c.put('interaction_work',0)
    c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',x,y,direction,life)+bytes(6))
    oracle(mem,0x9c85);oracle(mem,0xb0d6);c.call('ShotsTick')
    shot=struct.unpack('<HHBB',c.api.memory('SRAM',c.sym['shots'],6))
    row=dict(input=[x,y,direction,life],expected_alive=mem[0x41]<128,actual=list(shot))
    row['matches']=bool(shot[3])==row['expected_alive'];rows.append(row)
    if label=='after':assert row['matches'],row
  reports.append(dict(label=label,cases=rows))
 assert not reports[0]['cases'][0]['matches'],'Baseline did not reproduce premature expiry'
 (OUT/'lifetime.json').write_text(json.dumps(reports,indent=2)+'\n')
 print('Baseline early expiry reproduced; all six corrected lifetime/boundary cases match NES.')
if __name__=='__main__':main()
