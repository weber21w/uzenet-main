"""Exhaust exact pitch conversion across all 16-bit inputs, host and linked AVR.

The old arithmetic is compiled separately as a cycle comparison; whole-game
render/native checks remain separate. The AVR model has no interrupts, whereas
production keeps them enabled throughout both conversion implementations.
"""
from pathlib import Path
import collections
import hashlib
import json
import random
import subprocess
import tempfile
import sfa_avr_model as avr

R = Path(__file__).resolve().parents[1]
O = R / 'build/sid-pitch-check'
O.mkdir(parents=True, exist_ok=True)
old_source = r'''
#include <stdint.h>
uint16_t pitch_reference(uint16_t freq){
 uint32_t scaled=(uint32_t)freq*10263UL;
 uint16_t step=scaled/41920UL,remain=scaled%41920UL;
 if(remain>20960||(remain==20960&&(step&1)))++step;
 return step;
}
'''
host = old_source + r'''
#include <assert.h>
#include "platform/resident_envelope.c"
struct ScoreState score;
void ScoreInit(uint8_t song){(void)song;ScoreEmit(24,0,0);}
void ScoreStep(void){}
int main(void){
 for(unsigned f=0;f<65536;f++)assert(pitch_step(f)==pitch_reference(f));
}
'''
with tempfile.TemporaryDirectory(prefix='barb-pitch-') as temp:
    t = Path(temp)
    (t / 'host.c').write_text(host)
    subprocess.run(['gcc', '-O2', '-Wall', '-Werror', '-DSCORE_IO_HOST', '-I'+str(R),
                    str(t/'host.c'), '-o', str(t/'host')], check=True)
    subprocess.run([str(t/'host')], check=True)

(O/'reference.c').write_text(old_source)
subprocess.run(['avr-gcc', '-Os', '-mmcu=atmega644', '-nostartfiles',
                '-Wl,-e,pitch_reference', str(O/'reference.c'), '-o', str(O/'Reference.elf')], check=True)
for tool, suffix in [('avr-nm', '.sym'), ('avr-objdump', '.lss')]:
    args = [tool, '-n'] if tool == 'avr-nm' else [tool, '-d']
    (O/('Reference'+suffix)).write_text(subprocess.check_output(args+[str(O/'Reference.elf')], text=True))

class Pitch(avr.AVR):
    def io_read(self, port):
        raise AssertionError(('Pitch touched IO', port))
    def io_write(self, port, value):
        raise AssertionError(('Pitch touched IO', port))
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli', 'sei')
        return False

def load(folder, stem):
    avr.artifact = lambda profile, suffix: folder/(stem+suffix)
    return Pitch('three'), avr.symbols('three')

new, ns = load(R/'default', 'Barbarian')
old, os = load(O, 'Reference')
rng = random.Random(0x9333680)
hist = collections.Counter()
old_hist = collections.Counter()
compared = 0
ties = 0
ref_corrections = 0
residuals = []

def run(cpu, sym, entry, freq):
    cpu.r[:] = [rng.randrange(256) for _ in range(32)]
    cpu.r[1] = 0
    cpu.setword(24, freq)
    saved = cpu.r[:]
    cpu.cycles = 0
    cpu.calls = []
    cpu.stack = []
    cpu.run(sym[entry], -1)
    assert cpu.r[2:18] == saved[2:18] and cpu.r[28:30] == saved[28:30]
    assert cpu.r[1] == 0 and not cpu.calls and not cpu.stack
    return cpu.word(24), cpu.cycles+4  # Include the top-level RET.

for freq in range(65536):
    expected, remain = divmod(freq*10263, 41920)
    expected += remain > 20960 or remain == 20960 and expected & 1
    actual, cycles = run(new, ns, 'pitch_step', freq)
    assert actual == expected, (freq, actual, expected)
    hist[cycles] += 1
    approx = (freq*32089+65536) >> 17
    residual = freq*10263-approx*41920
    residuals.append(residual)
    assert -32768 <= residual <= 32767
    ref_corrections += actual != approx
    ties += remain == 20960
    # Spread the reference cycle samples across the input domain and include
    # every tie and both of its immediate neighbors.
    if freq % 257 == 0 or remain in (20960, 20960-10263, 20960+10263):
        value, before = run(old, os, 'pitch_reference', freq)
        assert value == expected, (freq, value, expected)
        old_hist[before] += 1
        compared += 1

def summary(h):
    return dict(min=min(h), max=max(h), mean=sum(k*v for k,v in h.items())/sum(h.values()))
report = dict(passed=True, rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
              host_inputs=65536, linked_avr_inputs=65536, rounding_ties=ties,
              exact_corrections=ref_corrections, residual_min=min(residuals), residual_max=max(residuals),
              baseline_avr_inputs=compared, standalone_baseline_cycles=summary(old_hist),
              linked_helper_cycles=summary(hist), abi_preserved=True, io_accesses=0)
(O/'results.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2), flush=True)
