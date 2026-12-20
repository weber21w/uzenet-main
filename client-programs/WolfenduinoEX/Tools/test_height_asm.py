"""Exhaust every valid depth through the compiled AVR constant divider."""
from pathlib import Path
import argparse, hashlib, json, os, subprocess
import audio_avr_model as avr

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--linked', action='store_true', help='Also exhaust the actual production-linked helper')
args = parser.parse_args()
out = root/'build/height-test'; out.mkdir(exist_ok=True)
avrbin = Path(os.environ.get('AVR_BIN', 'C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
source = out/'height.c'
source.write_text('#include <stdint.h>\nint16_t reference(int16_t depth){return 3552/depth;}\n')
elf = out/'height.elf'
subprocess.run([str(avrbin/'avr-gcc'), '-mmcu=atmega644', '-Os', '-nostartfiles', '-Wl,-e,FixedMath_height3552',
                str(source), str(root/'Kernel/wolf_math.s'), '-o', str(elf)], check=True)
for suffix, command in (('.lss','avr-objdump'), ('.sym','avr-nm')):
    options = ['-d','-z'] if suffix=='.lss' else ['-n']
    (out/('height'+suffix)).write_bytes(subprocess.check_output([str(avrbin/command), *options, str(elf)]))
avr.artifact = lambda name, suffix: out/('height'+suffix)
cpu = avr.AVR('height'); symbols = avr.symbols('height')

def verify(depth, entry='FixedMath_height3552'):
    cpu.r[:] = range(32); cpu.r[1] = 0
    cpu.setword(24, depth); saved = cpu.r[:]
    cpu.stack = []; cpu.calls = []; cpu.cycles = 0
    cpu.run(symbols[entry], -1)
    assert cpu.word(24)==3552//depth, (depth, entry, cpu.word(24))
    assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30], (depth, 'ABI')
    assert not cpu.stack
    return cpu.cycles+4

cycles = [verify(depth) for depth in range(1,32768)]
comparison = [dict(depth=d, asm_cycles=verify(d), reference_cycles=verify(d,'reference'))
              for d in (1,16,32,127,255,256,512,1024,3552,3553,32767)]
report = dict(passed=True, cases=len(cycles), min_cycles=min(cycles), max_cycles=max(cycles), comparison=comparison)
if args.linked:
    production = root/'build/adpcm'
    avr.artifact = lambda name, suffix: production/('Wolfenduino'+suffix)
    cpu = avr.AVR('height')
    symbols = {p[-1]:int(p[0],16) for line in (production/'Wolfenduino.sym').read_text().splitlines()
               if len(p:=line.split()) in (3,4)}
    for depth in range(1,32768): verify(depth)
    report['linked_cases'] = 32767
    report['rom_sha256'] = hashlib.sha256((production/'Wolfenduino.bin').read_bytes()).hexdigest()
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
