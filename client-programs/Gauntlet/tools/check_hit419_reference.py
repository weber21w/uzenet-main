"""Execute original NES actor dispatch for the grunt's first action and hit."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes());ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8000:0xa000])==prg[8192:16384]
def dispatch(tick,disable_grunt=False):
 mem=rom.copy();mem[:2048]=ram[tick*2048:(tick+1)*2048]
 if disable_grunt:mem[0x654]=1
 m=MPU(memory=mem);m.pc=0xc49a;m.x=0;m.sp=0xfd;order=[];writes=[]
 for _ in range(100000):
  if m.pc==0xc4d5:return dict(order=order,health=mem[0xb2]+256*mem[0xb4],grunt_cooldown=mem[0x654],grunt_position=[mem[0x4d4]*2,mem[0x554]*2],damage_writes=writes)
  if m.pc==0x8fc0:order.append(m.y)
  pc=m.pc;hp=mem[0xb2]+256*mem[0xb4];m.step()
  if hp!=mem[0xb2]+256*mem[0xb4]:writes.append(dict(pc=pc,slot=m.y,before=hp,after=mem[0xb2]+256*mem[0xb4]))
 raise AssertionError(hex(m.pc))
first=dispatch(310);hit=dispatch(418);control=dispatch(418,True)
assert first['order']==hit['order']==[60,84]
assert first['grunt_cooldown']==hit['grunt_cooldown']==18
assert first['grunt_position']==hit['grunt_position']==[32,320]
assert hit['health']==659 and control['health']==663 and control['order']==[60]
assert hit['damage_writes']==[dict(pc=0x8f70,slot=84,before=663,after=659)]
report=dict(passed=True,update311=first,update419=hit,cooldown_control=control,scope='Full original player/actor dispatch without stubs. Delaying only grunt84 cooldown removes exactly the four-health hit; native equivalent is slot83.')
(ROOT/'build/hit419-reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
