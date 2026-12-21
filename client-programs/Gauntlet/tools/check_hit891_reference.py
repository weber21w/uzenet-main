"""Read-only execution of the ROM's movement scratch and demon-hit paths."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()

def tick(index,preserve_cursor=False):
    mem=ROM.copy();mem[:2048]=RAM[index*2048:(index+1)*2048]
    cpu=MPU(memory=mem);cpu.pc=0xc49a;cpu.x=0;cpu.sp=0xfd
    cursor=mem[0x75];events=[]
    for _ in range(100000):
        if cpu.pc==0x98fd:
            events.append(dict(event='scan',cursor=mem[0x75]))
            if preserve_cursor:mem[0x75]=cursor
        if cpu.pc==0x9aab:events.append(dict(event='generate',slot=cpu.y))
        if cpu.pc==0xb2c3:
            events.append(dict(event='projectile_hit',target=cpu.y,source=mem[0x73]))
        if cpu.pc==0xc48c:
            # Skip the NMI wait/input poll; neither mutates projectile geometry.
            cpu.pc=0xc495
        cpu.step()
        if cpu.pc==0xc49a:return mem,events
    raise AssertionError(hex(cpu.pc))

normal,events=tick(592)
control,control_events=tick(592,True)
assert events[0]==dict(event='scan',cursor=0)
assert not any(e['event']=='generate' for e in events)
assert any(e==dict(event='generate',slot=25) for e in control_events)
actual,hit_events=tick(890)
assert actual[0xb2]+256*actual[0xb4]==652
assert dict(event='projectile_hit',target=0,source=100) in hit_events
# $a466's ordered point probe accepts offsets 0..8 in half-pixel units.
# Execute the actual lookup with only the player in the column lists.
cases=0
for hero in range(4):
 for odd in (0,1):
  for dx in range(-2,21):
   for dy in (-2,0,8,16,18,20):
    mem=ROM.copy();mem[:2048]=RAM[890*2048:891*2048]
    mem[0x300:0x380]=[0]*128
    mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128
    mem[0x480]=99;mem[0x500]=199;mem[0x400]=0x49;mem[0xa6]=hero
    mem[0x100+(99>>3)]=0
    mem[0x88]=(198+odd+dx)//2;mem[0x89]=(398+odd+dy)//2
    mem[0x73]=100;mem[0x76]=128
    cpu=MPU(memory=mem);cpu.pc=0xa466;cpu.sp=0xfd
    mem[0x1fe:0x200]=[0xfe,0x7f]
    for _ in range(5000):
     if cpu.pc==0x7fff:break
     cpu.step()
    else:raise AssertionError(hex(cpu.pc))
    expected=0<=((odd+dx)//2)<=8 and 0<=((odd+dy)//2)<=8
    assert (cpu.a==0x49)==expected,(hero,odd,dx,dy,cpu.a)
    cases+=1
assert ROM[0x9f2e:0x9f32]==[4,3,5,4]
report=dict(passed=True,update593_events=events,cursor_preserved_control=control_events,
            update891_events=hit_events,health=652,point_probe_cases=cases,
            base_demon_damage=ROM[0x9f2e:0x9f32],
            scope='Original ROM movement/scheduler scratch interaction and demon projectile contact; no actor outcomes injected. NMI wait skipped in tick execution.')
(ROOT/'build/hit891-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
