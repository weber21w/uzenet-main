#!/usr/bin/env python3
"""Generate a linker-relaxation-safe copy of Uzebox kernel/spiram.s.

The stock library deliberately uses a four-cycle absolute CALL to spiram_address
as part of the real-hardware SPDR timing. --relax may shrink CALL to three-cycle
RCALL. Replace only that timing-critical call with NOP+RCALL: same two words,
same four cycles, and no relaxable relocation.
"""
from pathlib import Path
import re, sys
if len(sys.argv) != 3:
    raise SystemExit('usage: make_spiram_relax_safe.py INPUT OUTPUT')
src=Path(sys.argv[1]).read_text()
call_pat=re.compile(r'(?m)^(\s*)call(?:\s+)spiram_address\b')
jmp_pat=re.compile(r'(?m)^(\s*)nop(?P<c>[^\n]*)\n\1jmp(?:\s+)spiram_address\b')
call_count=0
jmp_count=0
def repl_call(m):
    global call_count
    call_count += 1
    ind=m.group(1)
    return f'{ind}nop\n{ind}rcall spiram_address'
def repl_jmp(m):
    global jmp_count
    jmp_count += 1
    ind=m.group(1)
    c=m.group('c')
    return f'{ind}nop{c}\n{ind}nop\n{ind}rjmp spiram_address'
out=call_pat.sub(repl_call,src)
out=jmp_pat.sub(repl_jmp,out)
if call_count == 0:
    raise SystemExit('ERROR: no timing-critical call spiram_address sites found')
if jmp_count == 0:
    raise SystemExit('ERROR: no timing-critical nop+jmp spiram_address site found')
Path(sys.argv[2]).write_text(out)
print(f'spiram relaxation guard: patched {call_count} call site(s), {jmp_count} tail-jump site(s)')
