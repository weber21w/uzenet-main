"""Execute original NES exit setup, rotation and timer code against TAS RAM."""
import json, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x81d6:0x8707])==prg[8192+0x1d6:8192+0x707]

def execute(mem,pc,stop=0x7fff):
    m=MPU(memory=mem);m.x=0;m.pc=pc;m.sp=0xfd
    mem[0x1fe:0x200]=[0xfe,0x7f]
    for _ in range(30000):
        if m.pc==stop:return
        m.step()
    raise AssertionError(hex(m.pc))

def snapshot(i):
    mem=rom.copy();mem[:2048]=ram[i*2048:(i+1)*2048]
    # Hardware audio and drawing are outside the tested state transition.
    for pc in (0xc248,0xa645):mem[pc]=0x60
    return mem

entry=snapshot(215)
slot=next(s for s in range(2,128) if entry[0x400+s]==17 and entry[0x480+s]==248 and entry[0x500+s]==24)
# The shot has queued removal, but the old wall still bounds this move.
mem=snapshot(211);execute(mem,0x868a,0x8cd9)
assert (mem[0x81],mem[0x82],mem[0x77])==(2,1,10)
assert mem[0x40a]==4 and mem[0x58a]==128 and mem[0x6a]==10
cases=0
for hero in range(4):
    for kind in (16,17):
        for fx in (0,128):
            for fy in (0,128):
                mem=snapshot(215);mem[0xa6]=hero;mem[0x400+slot]=kind
                mem[0x23]=fx;mem[0x21]=fy
                execute(mem,0x81d6)
                assert (mem[15],mem[0x600],mem[0x480],mem[0x500],mem[0x23],mem[0x21])==(17,60,248,24,fx,fy)
                assert mem[0xa8]==(1 if kind==16 else 4)
                cases+=1

timeline=[]
for i in range(215,245):
    mem=snapshot(i)
    execute(mem,0x81d6)
    execute(mem,0x868a)
    # Shared timer pass before the next captured player-update boundary.
    execute(mem,0x9824,0x9831)
    target=ram[(i+1)*2048:(i+2)*2048]
    for addr in (15,0x23,0x21,0x480,0x500,0x580,0x600):
        assert mem[addr]==target[addr],(i,hex(addr),mem[addr],target[addr])
    timeline.append(dict(update=i+1,timer=mem[0x600],direction=mem[0x580]))
mem=snapshot(245);execute(mem,0x868a)
assert mem[0xa6]&0xc0==0xc0 and mem[15]==0
report=dict(passed=True,entry_cases=cases,entry_update=216,last_spin_update=245,departure_update=246,
            destination_level=5,rotation=timeline,
            scope='Original exit setup for all heroes and fractional parities; TAS rotation/countdown; audio and sprite drawing stubbed.')
(ROOT/'build/exit-reference.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
