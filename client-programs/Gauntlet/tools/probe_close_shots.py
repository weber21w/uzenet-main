"""Compare close-range projectile collision with the actual NES instructions."""
import sys,json,struct,itertools
from emulator_calls import Calls,ROOT
from export_special_art import DESTINATION,data
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
OUT=ROOT/'build/fire-overlap'
def oracle(mem,pc,x=0):
 cpu=MPU(memory=mem);cpu.pc=pc;cpu.x=x;cpu.sp=253;mem[0x1fe:0x200]=[254,127]
 for _ in range(100000):
  if cpu.pc==0x7fff:return
  cpu.step()
 raise AssertionError(hex(cpu.pc))
def main():
 rows=[];misses=[]
 with Calls(ROOT/'default',OUT/'native') as c:
  c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
  c.put('s240_enabled',0);c.put('s240_busy',1)
  c.write('SPIRAM',0,bytes(131072));c.write('SPIRAM',DESTINATION,data())
  for hero,direction,ox,oy in itertools.product((3,) if '--odd' in sys.argv else range(4),range(8),(-9,-7,-1,1,7,9) if '--odd' in sys.argv else (-8,0,8),(-9,-7,-1,1,7,9) if '--odd' in sys.argv else (-8,0,8)):
   mem=ROM.copy();mem[:2048]=bytes(2048)
   mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128
   mem[0x65]=127;mem[0x6a]=128;mem[0x106]=20
   mem[0x414]=18;mem[0x494]=48;mem[0x514]=48;mem[0x594]=20
   mem[0xa6]=hero;mem[0xa7]=128;mem[0x400]=73
   mem[0x480]=(96+ox)//2;mem[0x500]=(96+oy)//2
   mem[0x39:0x43]=[128]*10;mem[0x2f:0x39]=[128]*10
   mem[0x41]=hero*8+direction;mem[0x37]=0;mem[0x2d]=direction
   mem[0x4b]=(96+ox)//2+4;mem[0x55]=(96+oy)//2+4
   mem[0xc248]=mem[0xc9b9]=0x60
   c.write('SPIRAM',97088,bytes(mem[:2048]));c.call('NesCache',[(24,1,1)])
   c.write('SPIRAM',96064+20*8,struct.pack('<6BH',12,12,18,0,20,1,0))
   c.write('SPIRAM',15808+20,bytes([18]))
   for name,value in (('player_count',1),('player_class',hero),('player_upgrades',0),('player_effects',0),('interaction_work',0),('exit_next',0)):
    c.put(name,value)
   c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',102+ox,102+oy,direction,64)+bytes(6))
   oracle(mem,0x9c85);oracle(mem,0xb0d6)
   c.call('ShotsTick')
   hp=c.api.memory('SPIRAM',96064+20*8+4,1)[0];life=c.api.memory('SRAM',(c.sym['shots']+5)&4095,1)[0]
   row=dict(hero=hero,direction=direction,offset=[ox,oy],expected=[mem[0x594],mem[0x41]<128],actual=[hp,life!=0])
   rows.append(row)
   if row['expected']!=row['actual']:misses.append(row)
 report=dict(cases=len(rows),mismatches=misses,rows=rows)
 (OUT/('close-probe-odd.json' if '--odd' in sys.argv else 'close-probe.json')).write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(dict(cases=len(rows),mismatches=len(misses),first=misses[:8]),indent=2))
if __name__=='__main__':main()
