"""Generate independently auditable AVR SPI probes. Gaps are instruction-start cycles."""
from pathlib import Path
root=Path(__file__).resolve().parent
s=['#include <avr/io.h>','.text']
h=['#ifndef SPI_TIMING_PROBES_H','#define SPI_TIMING_PROBES_H','#include <stdint.h>','#include <avr/pgmspace.h>',
   'typedef uint16_t (*pair_fn)(uint8_t,uint8_t);','typedef uint16_t (*read_fn)(uint8_t);',
   'typedef uint16_t (*stream_fn)(uint8_t*,uint16_t);',
   'extern const pair_fn pair_probes[13] PROGMEM,hold_probes[13] PROGMEM;',
   'extern const read_fn read_probes[13] PROGMEM;',
   'extern const stream_fn write_probes[13] PROGMEM;',
   'extern const stream_fn read_stream_probes[13][13] PROGMEM;']
c=['#include "probes.h"']
def begin(name,args):
    s.extend([f'.global {name}',f'.type {name},@function',f'{name}:'])
    h.append(f'uint16_t {name}({args});')
def nops(n):s.extend([f'.rept {n}','nop','.endr'])
def end(name):s.extend(['ret',f'.size {name},.-{name}'])
def status():s.extend(['in r25,_SFR_IO_ADDR(SPSR)','in r18,_SFR_IO_ADDR(SPDR)'])
for g in range(12,25):
    name=f'pair_{g}';begin(name,'uint8_t a,uint8_t b')
    s.append('out _SFR_IO_ADDR(SPDR),r24');nops(g-1)
    s.append('out _SFR_IO_ADDR(SPDR),r22');nops(32)
    status();s.append('mov r24,r18');end(name)
    name=f'read_{g}';begin(name,'uint8_t dummy')
    s.append('out _SFR_IO_ADDR(SPDR),r24');nops(g-1)
    s.extend(['in r24,_SFR_IO_ADDR(SPDR)','mov r20,r24']);nops(32)
    status();s.append('mov r24,r20');end(name)
    name=f'hold_{g}';begin(name,'uint8_t a,uint8_t b')
    s.append('out _SFR_IO_ADDR(SPDR),r24');nops(g-3)
    s.append('sbi _SFR_IO_ADDR(PORTA),4');nops(32)
    status();s.append('mov r24,r18');end(name)
    name=f'write_{g}';begin(name,'uint8_t *data,uint16_t length')
    s.extend(['movw r30,r24','ld r18,Z+',f'.L{name}:','out _SFR_IO_ADDR(SPDR),r18','ld r18,Z+'])
    nops(g-7);s.extend(['subi r22,1','sbci r23,0',f'brne .L{name}'])
    nops(32);status();s.append('mov r24,r18');end(name)
    for spacing in (16,17,18,19,20,24):
        if g not in (15,16,17,18) or spacing<=g:continue
        name=f'rstream_{g}_{spacing}';begin(name,'uint8_t *data,uint16_t length')
        s.extend(['movw r30,r24','ldi r18,255','clr r20'])
        # Unrolled pipeline: retain each sample in r20, store it at the
        # start of the next interval. No branch/status load in the stream.
        for i in range(32):
            s.extend(['out _SFR_IO_ADDR(SPDR),r18','st Z+,r20']);nops(g-3)
            s.append('in r20,_SFR_IO_ADDR(SPDR)');nops(spacing-g-1)
        s.append('st Z,r20')
        nops(32);status();s.append('mov r24,r18');end(name)
for typ,names in [('pair_fn','pair'),('pair_fn','hold'),('read_fn','read'),('stream_fn','write')]:
    c.append(f'const {typ} {names}_probes[13] PROGMEM={{'+','.join(f'{names}_{g}' for g in range(12,25))+'};')
c.append('const stream_fn read_stream_probes[13][13] PROGMEM={'+','.join('{'+','.join(f'rstream_{g}_{sp}' if g in (15,16,17,18) and sp in (16,17,18,19,20,24) and sp>g else '0' for sp in range(12,25))+'}' for g in range(12,25))+'};')
h.append('#endif')
(root/'probes.S').write_text('\n'.join(s)+'\n');(root/'probes.h').write_text('\n'.join(h)+'\n');(root/'tables.c').write_text('\n'.join(c)+'\n')
