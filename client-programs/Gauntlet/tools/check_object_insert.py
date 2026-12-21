"""Ordered column-list insertion, including the full byte slot domain."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/restore-reads/insert';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'actor-probes.S').read_text();a=s.index('.section .text.ObjectInsert,');b=s.index('.section ',a+1)
(out/'kernel.S').write_text(s[a:b])
# Both production accessors preserve r19/r21; ordinary C mocks need an adapter.
(out/'mocks.S').write_text('''
.global NesReadSlow
NesReadSlow:
    push r19
    push r21
    call ReadModel
    pop r21
    pop r19
    ret
.global NesWriteSlow
NesWriteSlow:
    push r19
    push r21
    call WriteModel
    pop r21
    pop r19
    ret
''')
elf=base+'/build/restore-reads/insert/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 base+'/tests/object_insert_test.c',base+'/build/restore-reads/insert/kernel.S',
 base+'/build/restore-reads/insert/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],
 text=True,capture_output=True,timeout=45)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 3072\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=3072,slot_bytes=256,x_edges=12,ordered_read_and_two_writes=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
