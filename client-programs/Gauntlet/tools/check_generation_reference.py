"""Execute NES generator clearance and frame-mask selection near TAS update330."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x9aab:0x9b0f])==prg[8192+0x1aab:8192+0x1b0f]

def selected(phase):
    mem=rom.copy();mem[:2048]=ram[286*2048:287*2048];mem[5]=phase
    m=MPU(memory=mem);m.pc=0x9aab;m.y=72;m.sp=0xfd
    mem[0x1fe:0x200]=[0xfe,0x7f]
    for _ in range(20000):
        if m.pc==0x9ac2:return m.x,mem[0x93]
        if m.pc==0x7fff:return None,mem[0x93]
        m.step()
    raise AssertionError(hex(m.pc))

cases=[]
for phase in range(256):
    direction,free=selected(phase)
    allowed=free&phase
    expected=allowed.bit_length()-1 if allowed else None
    assert direction==expected,(phase,direction,free)
    cases.append(dict(phase=phase,free_mask=free,direction=direction))
assert selected(85)[0]==6 and selected(41)[0]==0
after=ram[287*2048:288*2048]
assert any(after[0x400+s]==19 and after[0x480+s]==24 and after[0x500+s]==200 and after[0x580+s]==2 for s in range(2,128))
report=dict(passed=True,cases=256,nes_spawn_update=287,nes_phase=85,old_native_phase=41,
            nes_direction=6,old_native_direction=0,nes_spawn_pixels=[48,400],
            scope='Original spatial clearance and direction selection for all byte phases on the TAS generator72 snapshot; allocation and drawing are not executed.',selections=cases)
(ROOT/'build/generation-reference.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='selections'},indent=2))
