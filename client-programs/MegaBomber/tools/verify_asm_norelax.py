#!/usr/bin/env python3
"""Fail if a cycle-counted assembly object could be shrunk by linker relaxation.

The Makefile links with -mrelax (CALL->RCALL, JMP->RJMP) to save flash in C
code.  Those swaps change instruction timing by one cycle, which would break
the cycle-exact video/mixer kernels, so every .s object must be assembled with
-Wa,-mno-link-relax.  GNU as marks objects that the linker may relax with
EF_AVR_LINKRELAX_PREPARED (0x80) in the ELF header e_flags; that bit must be
clear on all objects passed here.
"""
import struct, sys
EF_AVR_LINKRELAX_PREPARED = 0x80
bad = []
for path in sys.argv[1:]:
    with open(path, 'rb') as f:
        h = f.read(52)
    if h[:4] != b'\x7fELF' or h[4] != 1:
        raise SystemExit(f'ERROR: {path} is not an ELF32 object')
    end = '<' if h[5] == 1 else '>'
    flags = struct.unpack_from(end + 'I', h, 0x24)[0]
    if flags & EF_AVR_LINKRELAX_PREPARED:
        bad.append(path)
if bad:
    raise SystemExit('ERROR: relaxable cycle-counted asm objects (missing -Wa,-mno-link-relax): ' + ' '.join(bad))
print(f'asm relax guard: {len(sys.argv)-1} objects OK (not relaxable)')
