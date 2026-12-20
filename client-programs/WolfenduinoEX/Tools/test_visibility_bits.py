"""Exercise the production PVS helper's AVR code against its original shifts."""
from pathlib import Path
import json, os, subprocess
import audio_avr_model as avr

root = Path(__file__).resolve().parents[1]
out = root/'build/visibility-bits-test'; out.mkdir(exist_ok=True)
avrbin = Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
renderer = (root/'Game/Renderer.c').read_text()
begin = renderer.index('/* Keep the bit selector in flash;')
end = renderer.index('static void Renderer_drawTileCell', begin)
helper = renderer[begin:end]
source = out/'visibility.c'
source.write_text('#include <stdint.h>\n#include <avr/pgmspace.h>\n#define WOLF3D_RENDER_BATCHING 1\nuint8_t *sBuffer;\n'
    + helper + '\nuint8_t probe(int8_t x,int8_t z){return Renderer_potentiallyVisible(x,z);}\n'
    + '#define WOLF3D_REFERENCE_VISIBILITY_BITS 1\n'
    + helper.replace('Renderer_potentiallyVisible','Reference_potentiallyVisible')
    + '\nuint8_t reference(int8_t x,int8_t z){return Reference_potentiallyVisible(x,z);}\n')
elf = out/'visibility.elf'
subprocess.run([str(avrbin/'avr-gcc'),'-mmcu=atmega644','-Os','-nostartfiles','-Wl,-e,probe',str(source),'-o',str(elf)],check=True)
for suffix, tool, options in (('.lss','avr-objdump',['-d','-z']),('.sym','avr-nm',['-n'])):
    (out/('visibility'+suffix)).write_bytes(subprocess.check_output([str(avrbin/tool),*options,str(elf)]))
subprocess.run([str(avrbin/'avr-objcopy'),'-O','binary',str(elf),str(out/'visibility.bin')],check=True)
avr.artifact = lambda name,suffix: out/('visibility'+suffix)
cpu = avr.AVR('visibility'); symbols = avr.symbols('visibility')
binary = (out/'visibility.bin').read_bytes(); cpu.flash[:len(binary)] = binary
base = 0x1fd  # Exercise carries across SRAM pages at every row/byte boundary.
cpu.mem[symbols['sBuffer']:symbols['sBuffer']+2] = base.to_bytes(2,'little')
cpu.mem[base:base+1024] = bytes((i*37+91)&255 for i in range(1024))
cases = 0; times = []; reference_times = []
def verify(x,z,value):
    global cases
    address = base+512+z*8+(x>>3)
    cpu.mem[address] = value
    expected = value & (1<<(x&7))
    for entry, durations in (('probe',times),('reference',reference_times)):
        cpu.r[:] = range(32); cpu.r[1] = 0
        cpu.r[24] = x; cpu.r[22] = z; saved = cpu.r[:]
        cpu.stack = []; cpu.calls = []; cpu.cycles = 0
        memory = bytes(cpu.mem)
        cpu.run(symbols[entry],-1)
        assert cpu.r[24]==expected,(entry,x,z,value,cpu.r[24],expected)
        assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30],(entry,'ABI')
        assert not cpu.stack and cpu.mem==memory,(entry,'memory')
        durations.append(cpu.cycles+4)
    cases += 1
for z in range(64):
    for x in range(64): verify(x,z,(x*29+z*53)&255)
for bit in range(8):
    for value in range(256): verify((value&56)|bit,(value*13+bit*7)&63,value)
report = dict(passed=True,cases=cases,all_map_cells=True,all_byte_values_per_bit=True,
              mean_cycles=sum(times)/len(times),mean_reference_cycles=sum(reference_times)/len(reference_times),
              min_cycles=min(times),max_cycles=max(times))
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
