"""Execute NES collision on the final-hit brick at TAS update395."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8723:0x8b47])==prg[8192+0x723:8192+0xb47]

def clearance(remove=False):
    mem=rom.copy();mem[:2048]=ram[394*2048:395*2048]
    assert (mem[0x441],mem[0x5c1])==(5,128)
    if remove:mem[0x441]=0
    mem[0x81]=2  # Rightward clearance from the real pre-update position.
    m=MPU(memory=mem);m.pc=0x8723;m.sp=0xfd
    mem[0x1fe:0x200]=[0xfe,0x7f]
    for _ in range(20000):
        if m.pc==0x7fff:return mem[0x82]
        m.step()
    raise AssertionError(hex(m.pc))

states=[dict(tick=i,kind=ram[i*2048+0x441],state=ram[i*2048+0x5c1]) for i in (393,394,395)]
assert [(s['kind'],s['state']) for s in states]==[(5,1),(5,128),(0,128)]
assert clearance()==0 and clearance(True)==16
report=dict(passed=True,update=395,slot=65,states=states,
            destroyed_brick_clearance=clearance(),removed_brick_clearance=clearance(True),
            scope='Original ROM collision from actual TAS RAM: destroyed state still blocks until kind is cleared. Removal timing is verified from successive unmodified reference snapshots.')
(ROOT/'build/brick-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
