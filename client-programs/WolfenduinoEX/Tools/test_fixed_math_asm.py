"""Run compiled AVR transform instructions against signed C arithmetic.

Includes every 16-bit coordinate for +/-128 rotation coefficients, boundary
products for all view coefficients, arbitrary signed inputs, and ABI checks.
"""
from pathlib import Path
import json, os, random, subprocess
import audio_avr_model as avr

root=Path(__file__).resolve().parents[1]
out=root/'build/fixed-math-test'
out.mkdir(exist_ok=True)
avrbin=Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
source=out/'math.c'
source.write_text('#include "FixedMath.h"\nint16_t probe(int16_t a,int16_t b){return FixedMath_mulShift7(a,b);}\n')
for name,extra in (('asm',[]),('reference',['-DWOLF3D_REFERENCE_FIXED_MATH=1'])):
    elf=out/(name+'.elf')
    subprocess.run([str(avrbin/'avr-gcc'),'-mmcu=atmega644','-Os','-I'+str(root/'Game'),'-I'+str(root/'DataHeaders'),
                    '-nostartfiles','-Wl,-e,probe',*extra,str(source),'-o',str(elf)],check=True)
    (out/(name+'.lss')).write_bytes(subprocess.check_output([str(avrbin/'avr-objdump'),'-d','-z',str(elf)]))
    (out/(name+'.sym')).write_bytes(subprocess.check_output([str(avrbin/'avr-nm'),'-n',str(elf)]))
avr.artifact=lambda name,suffix:out/(name+suffix)
cpu=avr.AVR('asm')
entry=avr.symbols('asm')['probe']
cases=0
cycles=set()
def verify(a,b):
    global cases
    cpu.r[:]=range(32);cpu.r[1]=0
    cpu.setword(24,a);cpu.setword(22,b)
    preserved=cpu.r[:]
    cpu.calls=[];cpu.stack=[];cpu.cycles=0
    cpu.run(entry,-1)
    expected=((a*b)>>7)&65535
    assert cpu.word(24)==expected,(a,b,cpu.word(24),expected)
    assert cpu.r[1]==0 and cpu.r[2:18]==preserved[2:18] and cpu.r[28:30]==preserved[28:30],(a,b,'ABI')
    assert not cpu.stack
    cycles.add(cpu.cycles+4)
    cases+=1
for a in (-128,128):
    for b in range(-32768,32768):verify(a,b)
edges=(-32768,-32767,-4096,-2048,-129,-128,-127,-1,0,1,127,128,129,2048,4096,32766,32767)
for a in range(-128,129):
    for b in edges:verify(a,b)
rng=random.Random(7)
for i in range(20000):verify(rng.randrange(-32768,32768),rng.randrange(-32768,32768))
assert len(cycles)==1,cycles
reference=avr.AVR('reference')
reference.r[1]=0;reference.setword(24,-128);reference.setword(22,2047)
reference.run(avr.symbols('reference')['probe'],-1)
assert reference.word(24)==((-128*2047)>>7)&65535
report=dict(passed=True,cases=cases,asm_cycles_including_ret=next(iter(cycles)),
            reference_cycles_including_ret=reference.cycles+4)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
