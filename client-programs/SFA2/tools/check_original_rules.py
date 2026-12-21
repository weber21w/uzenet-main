"""Build and run recovered-rule parity tests; compile the data for ATmega644."""
import hashlib
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/recovered-combat'
AVR = Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')

def run(args):
    result = subprocess.run([str(a) for a in args], cwd=ROOT, text=True,
                            capture_output=True)
    if result.returncode:
        raise RuntimeError(result.stdout + result.stderr)
    return result.stdout + result.stderr

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    native = ROOT / 'build/test_original_rules.exe'
    run(['gcc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-O2',
         'tools/test_original_rules.c', '-o', native])
    result = run([native])
    # Compile a real PROGMEM access and all primitives with the target compiler.
    # This is a compatibility probe, not a linked gameplay or flash-cost test.
    probe = OUT / 'original-rules-avr-probe.c'
    probe.write_text('''#include "original_normal_data.h"
typedef char storage_size[(sizeof(original_y_normal)+sizeof(original_y_attack)+sizeof(original_y_hurts)==68)?1:-1];
uint8_t probe(OriginalSpeed *speed,OriginalNormal *normal,OriginalOrigin a,OriginalOrigin b){
 OriginalBox box;
 memcpy_P(&box,&original_y_attack,sizeof box);
 uint8_t count=OriginalSpeedBegin(speed);
 OriginalSpeedFinish(speed,0xa500);
 if(OriginalNormalAdvance(normal)) normal->remaining=pgm_read_byte(&original_y_normal[0][normal->entry].duration);
 return count+OriginalOverlap(a,box,b,box);
}
''')
    run([AVR/'avr-gcc.exe', '-mmcu=atmega644', '-std=gnu99', '-Os',
         '-Wall', '-Wextra', '-Werror', '-I', ROOT/'fifo_display',
         '-c', probe, '-o', OUT/'original-rules-avr-probe.o'])
    sources = ['tools/check_original_scheduler.py', 'tools/export_original_normal.py',
               'tools/check_original_rules.py', 'tools/test_original_rules.c',
               'fifo_display/original_rules.h', 'fifo_display/original_normal_data.h']
    evidence = ['scheduler-checks.json', 'scheduler-vectors.txt', 'normal-vectors.txt']
    report = dict(passed=True, native_output=result.strip().splitlines(),
                  avr_compile='ATmega644, -Os -Wall -Wextra -Werror: passed',
                  extracted_normal_data_bytes=68, gameplay_integration=False,
                  source_sha256={p:digest(ROOT/p) for p in sources},
                  evidence_sha256={p:digest(OUT/p) for p in evidence},
                  published_rom_sha256=digest(ROOT/'default/SFA2.uze'))
    (OUT/'native-rules-checks.json').write_text(json.dumps(report, indent=2)+'\n')
    print(result, end='')
    print(report['avr_compile'])

if __name__ == '__main__':
    main()
