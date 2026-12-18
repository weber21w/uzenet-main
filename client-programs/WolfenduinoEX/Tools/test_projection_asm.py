"""Exercise the compiled exact AVR projector, including quotient overflow.

The API requires positive signed-16 depth. The result remains signed 32-bit so
sprite clipping and wall casts preserve the C reference even at depth one.
"""
from pathlib import Path
import json, os, random, subprocess
import audio_avr_model as avr

root=Path(__file__).resolve().parents[1]
out=root/'build/projection-test';out.mkdir(exist_ok=True)
avrbin=Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
source=out/'projection.c'
source.write_text('#include <stdint.h>\nint32_t reference(int16_t x,int16_t depth){return ((int32_t)x*111)/depth;}\n')
elf=out/'projection.elf'
subprocess.run([str(avrbin/'avr-gcc'),'-mmcu=atmega644','-Os','-nostartfiles','-Wl,-e,FixedMath_project111',
                str(source),str(root/'Kernel/wolf_math.s'),'-o',str(elf)],check=True)
(out/'projection.lss').write_bytes(subprocess.check_output([str(avrbin/'avr-objdump'),'-d','-z',str(elf)]))
(out/'projection.sym').write_bytes(subprocess.check_output([str(avrbin/'avr-nm'),'-n',str(elf)]))
avr.artifact=lambda name,suffix:out/('projection'+suffix)
cpu=avr.AVR('projection');symbols=avr.symbols('projection')
cases=0;durations=[]
def verify(x,depth,entry='FixedMath_project111'):
    global cases
    cpu.r[:]=range(32);cpu.r[1]=0
    cpu.setword(24,x);cpu.setword(22,depth)
    saved=cpu.r[:];cpu.calls=[];cpu.stack=[];cpu.cycles=0
    cpu.run(symbols[entry],-1)
    expected=(abs(x)*111//depth)*(-1 if x<0 else 1)
    actual=sum(cpu.r[22+i]<<(8*i) for i in range(4))
    assert actual==expected&0xffffffff,(x,depth,entry,actual,expected)
    assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30],(x,depth,'ABI')
    assert not cpu.stack
    cases+=1
    return cpu.cycles+4
# Sweep coordinates, near-plane depths and the 16/24-iteration boundary.
edges=(-32768,-32767,-4096,-2048,-257,-256,-255,-1,0,1,255,256,257,2048,4096,32766,32767)
for depth in (1,2,3,15,16,31,32,55,56,57,127,128,255,256,1024,32767):
    for x in edges:durations.append(verify(x,depth))
for depth in range(1,32768):durations.append(verify(edges[depth%len(edges)],depth))
for x in range(-32768,32768,17):
    high=abs(x)*111>>16
    for depth in {max(1,high),max(1,high+1),max(1,high-1)}:durations.append(verify(x,depth))
rng=random.Random(111)
for i in range(10000):durations.append(verify(rng.randrange(-32768,32768),rng.randrange(1,32768)))
comparison=[]
for x,depth in ((0,1),(32767,1),(-32768,1),(-32768,55),(-32768,56),(127,16),(-2047,512)):
    comparison.append(dict(x=x,depth=depth,asm_cycles=verify(x,depth),reference_cycles=verify(x,depth,'reference')))
report=dict(passed=True,cases=cases,min_cycles=min(durations),max_cycles=max(durations),comparison=comparison)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
