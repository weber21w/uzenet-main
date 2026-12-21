"""Exhaust every stream offset through the maintained AVR address adapters."""
from pathlib import Path
import json
import os
import re
import subprocess

root=Path(__file__).resolve().parents[1]
out=root/'build/shared-checkpoints/join-stream'
out.mkdir(parents=True,exist_ok=True)
source=(root/'normal-asm/link.S').read_text()
parts=[]
for name in ('JoinStreamRead','JoinStreamWrite'):
    start=source.index('\t.section\t.text.'+name+',')
    end=source.index('\n\t.section',start+1)
    parts.append(source[start:end]+'\n.global '+name+'\n')
(out/'stream.S').write_text('\n'.join(parts))
elf=out/'test.elf'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g',
                str(root/'tests/join_stream_test.c'),str(out/'stream.S'),
                '-o',str(elf)],check=True)
result=subprocess.run([os.environ.get('AVR_GDB','avr-gdb'),'-q','-batch',str(elf),
    '-ex','target sim','-ex','load','-ex','break test_done','-ex','run',
    '-ex','printf "RESULT %u %u %lu\\n", passed, failure, cases'],
    capture_output=True,text=True,timeout=120)
(out/'result.log').write_text(result.stdout+result.stderr)
result.check_returncode()
assert re.search(r'RESULT 1 0 524288\b',result.stdout),result.stdout+result.stderr
report=dict(passed=True,cases=524288,all_16bit_offsets=True,
            sizes=[0,1,32,255],read_and_write=True)
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
