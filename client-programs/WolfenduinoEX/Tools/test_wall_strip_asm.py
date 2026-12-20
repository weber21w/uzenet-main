"""Execute compiled wall raster instructions against a per-pixel sampler.

All wall widths, every initial page-bit offset, texture packing, clipped tops,
partial-page preservation, destination address carries, and AVR ABI are checked.
"""
from pathlib import Path
import json, os, random, subprocess
import audio_avr_model as avr

root=Path(__file__).resolve().parents[1];out=root/'build/wall-strip-test';out.mkdir(exist_ok=True)
avrbin=Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
elf=out/'wall.elf'
subprocess.run([str(avrbin/'avr-gcc'),'-mmcu=atmega644','-nostartfiles','-Wl,-e,WolfWall_drawPacked',
                str(root/'Kernel/wolf_wall.s'),'-o',str(elf)],check=True)
(out/'wall.lss').write_bytes(subprocess.check_output([str(avrbin/'avr-objdump'),'-d','-z',str(elf)]))
(out/'wall.sym').write_bytes(subprocess.check_output([str(avrbin/'avr-nm'),'-n',str(elf)]))
subprocess.run([str(avrbin/'avr-objcopy'),'-O','binary',str(elf),str(out/'wall.bin')],check=True)
avr.artifact=lambda name,suffix:out/('wall'+suffix)
cpu=avr.AVR('wall');rom=(out/'wall.bin').read_bytes();cpu.flash[:len(rom)]=rom
entry=avr.symbols('wall')['WolfWall_drawPacked'];rng=random.Random(255)
cases=0;durations=[]
for width in range(2,256):
 for offset in range(8):
    first=32-width//2;error=width//2
    hidden=max(0,-first);first=max(0,first)
    count=min(63,32+width//2-1)-first+1
    error-=hidden*15
    source=0x40fc+(width&3)  # Include packed-byte reads crossing flash pages.
    packed=bytes(rng.randrange(256) for _ in range(4));cpu.flash[source:source+4]=packed
    texels=[(packed[i//4]>>(2*(i&3)))&3 for i in range(16)]
    patterns=bytes(rng.randrange(256) for _ in range(8))
    cpu.mem[:]=bytes((i*37+width)&255 for i in range(65536))
    pattern_base=0x1fc;cpu.mem[pattern_base:pattern_base+8]=patterns
    parity=width&1
    # Offset the column in SRAM so pointer carries occur on page advances.
    buffer=0x600+(width&127)
    sy=first+offset;dst=buffer+(sy//8)*128
    expected=bytearray(cpu.mem)
    sample=0;reference_error=width//2
    for y in range(32-width//2,first):
        reference_error-=15
        while reference_error<0:sample+=1;reference_error+=width
    for y in range(first,first+count):
        bit=(y+offset)&7;address=buffer+((y+offset)//8)*128
        assert sample<16,(width,y,sample)
        value=(patterns[texels[sample]*2+parity]>>bit)&1
        expected[address]=(expected[address]&~(1<<bit))|(value<<bit)
        reference_error-=15
        while reference_error<0:sample+=1;reference_error+=width
    cpu.r[:]=range(32);cpu.r[1]=0
    cpu.setword(24,dst);cpu.setword(22,source);cpu.setword(20,pattern_base+parity)
    cpu.r[18]=width;cpu.r[16]=sy&7;cpu.r[14]=count;cpu.setword(12,error)
    saved=cpu.r[:];cpu.stack=[];cpu.calls=[];cpu.cycles=0
    cpu.run(entry,-1)
    assert cpu.mem==expected,(width,offset,[(i,a,b) for i,(a,b) in enumerate(zip(cpu.mem,expected)) if a!=b][:8])
    assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30],(width,offset,'ABI')
    assert not cpu.stack
    durations.append(cpu.cycles+4);cases+=1
report=dict(passed=True,cases=cases,widths=254,page_offsets=8,min_cycles=min(durations),max_cycles=max(durations))
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
