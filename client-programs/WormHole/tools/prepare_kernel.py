#!/usr/bin/env python3
"""Prepare a demo-local entropy extension; never edit the shared kernel."""
import pathlib
import sys

source = pathlib.Path(sys.argv[1]).read_text()
if 'GetTrueRandomByte:' not in source:
    def replace(old, new):
        global source
        if source.count(old) != 1:
            raise SystemExit('Unsupported Uzebox kernel: cannot locate entropy hook ' + repr(old[:45]))
        source = source.replace(old, new, 1)
    replace('#include "defines.h"', '#include "defines.h"\n#ifndef TRUE_RANDOM_GEN_BYTES\n#define TRUE_RANDOM_GEN_BYTES 2\n#endif\n#if TRUE_RANDOM_GEN_BYTES != 32\n#error UzeWormhole_requires_32_startup_entropy_bytes\n#endif')
    replace('random_value:\t\t\t.space 2', 'random_value:\t\t\t.space TRUE_RANDOM_GEN_BYTES')
    replace('cpi r24,8\n\t\tbrlo wait', 'cpi r24,(TRUE_RANDOM_GEN_BYTES*4)\n\t\tbrlo wait')
    replace('\t.global WDT_vect', '''\t.global GetTrueRandomByte
\t.section .text.GetTrueRandomByte
GetTrueRandomByte:
\tandi r24,(TRUE_RANDOM_GEN_BYTES-1)
\tldi ZL,lo8(random_value)
\tldi ZH,hi8(random_value)
\tadd ZL,r24
\tclr r25
\tadc ZH,r25
\tld r24,Z
\tret

\t.global WDT_vect''')
    start = source.index('\t\t;XOR succesive timer1 LSB into a int')
    end = source.index('\n\t\tldi r16,(1<<WDIE)', start)
    source = source[:start] + '''\t\t; Spread four asynchronous samples over each pool byte.
\t\tpush ZL
\t\tpush ZH
\t\tmov ZL,r16
\t\tandi ZL,(TRUE_RANDOM_GEN_BYTES-1)
\t\tclr ZH
\t\tsubi ZL,lo8(-(random_value))
\t\tsbci ZH,hi8(-(random_value))
\t\tld r17,Z
\t\tlds r16,_SFR_MEM_ADDR(TCNT1L)
\t\teor r17,r16
\t\tst Z,r17
\t\tpop ZH
\t\tpop ZL
''' + source[end:]
pathlib.Path(sys.argv[2]).write_text(source)
