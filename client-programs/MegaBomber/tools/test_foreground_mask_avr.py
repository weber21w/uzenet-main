#!/usr/bin/env python3
"""Run the actual AVR foreground copier against every possible row mask.

Requires avr-gcc and avr-gdb with target sim. Builds in a temporary directory;
the test exercises all mask bytes at each row, mixed rows, buffer bounds and
ABI preservation through C callers. Also runs the previous C copier for a
simulator cycle comparison using the identical harness and compiler options.
"""
from pathlib import Path
import re
import subprocess
import tempfile

R=Path(__file__).resolve().parents[1]
source=[(i*37+11)&255 for i in range(64)]
masks=[(case+row*17)&255 for case in range(256) for row in range(8)]
harness=r'''
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
extern void MaskTileRows(uint8_t *,const char *,const char *);
const uint8_t pixels[64] PROGMEM={PIXELS};
const uint8_t masks[256*8] PROGMEM={MASKS};
volatile uint8_t result;
uint8_t guarded[66];
void __attribute__((noinline)) TestDone(void){ asm volatile("nop"); }
int main(void){
    for(uint16_t case_no=0;case_no<256;case_no++){
        memset(guarded,0xa5,sizeof guarded);
        const uint8_t *mask=masks+case_no*8;
        MaskTileRows(guarded+1,(const char *)pixels,(const char *)mask);
        for(uint8_t y=0;y<8;y++) for(uint8_t x=0;x<8;x++){
            uint8_t expected=(pgm_read_byte(mask+y)&(0x80>>x))?
                pgm_read_byte(pixels+y*8+x):0xa5;
            if(guarded[1+y*8+x]!=expected){ result=1; TestDone(); return 0; }
        }
        if(guarded[0]!=0xa5 || guarded[65]!=0xa5){ result=2; TestDone(); return 0; }
    }
    result=0; TestDone();
    for(;;){}
}
'''.replace('PIXELS',','.join(map(str,source))).replace('MASKS',','.join(map(str,masks)))
baseline=r'''
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
void MaskTileRows(uint8_t *dst,const char *src,const char *mask){
    for(uint8_t y=0;y<8;y++,dst+=8,src+=8){
        uint8_t m=pgm_read_byte(mask++);
        if(!m) continue;
        if(m==0xff){ memcpy_P(dst,src,8); continue; }
        uint8_t *d=dst; const char *sp=src;
        do{
            if(m&0x80) *d=pgm_read_byte(sp);
            d++; sp++; m<<=1;
        }while(m);
    }
}
'''
with tempfile.TemporaryDirectory(prefix='mb-foreground-avr-') as temp:
    temp=Path(temp)
    (temp/'test.c').write_text(harness)
    (temp/'baseline.c').write_text(baseline)
    (temp/'test.gdb').write_text('set confirm off\ntarget sim\nload\nbreak TestDone\nrun\nprint /d result\nquit\n')
    for label,implementation in [('compact',R/'kernel/videoMode3/foreground_mask.s'),
                                 ('unrolled',R/'kernel/videoMode3/foreground_mask.s'),
                                 ('previous',temp/'baseline.c')]:
        elf=temp/(label+'.elf')
        if implementation.suffix=='.s':
            obj=temp/(label+'.o')
            subprocess.run(['avr-gcc','-mmcu=atmega644','-x','assembler-with-cpp',
                *(['-DMB_RESIDENT_MIDI=1']if label=='compact'else[]),'-c',str(implementation),'-o',str(obj)],check=True)
            implementation=obj
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99',
                        '-mcall-prologues','-mrelax',*(['-DMB_RESIDENT_MIDI=1']if label=='compact'else[]),str(temp/'test.c'),
                        str(implementation),'-o',str(elf)],check=True)
        run=subprocess.run(['avr-gdb','-q','-batch','-x',str(temp/'test.gdb'),str(elf)],
                           text=True,capture_output=True,timeout=60,check=True)
        if not re.search(r'\$1 = 0\b',run.stdout):
            raise SystemExit(f'FAIL: {label}\n{run.stdout}\n{run.stderr}')
        print(f'PASS: {label}: all 256 mask bytes in every row, exact pixels and buffer guards')
    # Count AVR instruction cycles on an executed mixed-mask tile. The bundled
    # AVR simulator has no cycle-statistics command, so trace one function call
    # and account for taken branches / skipped instructions from successive PCs.
    (temp/'trace.gdb').write_text('set confirm off\nset pagination off\ntarget sim\nload\n'
        'break MaskTileRows\nrun\nset $entry_sp = $sp\n'
        'while $sp <= $entry_sp\nx/i $pc\nstepi\nend\nx/i $pc\nquit\n')
    totals={}
    for label in ('compact','unrolled','previous'):
        run=subprocess.run(['avr-gdb','-q','-batch','-x',str(temp/'trace.gdb'),str(temp/(label+'.elf'))],
                           text=True,capture_output=True,timeout=60,check=True)
        instructions=[]
        for line in run.stdout.splitlines():
            match=re.search(r'(?:=>\s*)?0x([0-9a-f]+)\s+<[^>]+>:\s+(\w+)',line)
            if match: instructions.append((int(match[1],16),match[2]))
        if len(instructions)<10: raise SystemExit('FAIL: no AVR instruction trace\n'+run.stdout)
        cycles=0
        for (pc,op),(nextpc,_) in zip(instructions,instructions[1:]):
            if op.startswith('br'): cost=1 if nextpc==pc+2 else 2
            elif op in ('sbrc','sbrs','sbic','sbis','cpse'): cost=1+(nextpc-pc-2)//2
            elif op in ('call','ret','reti'): cost=4
            elif op in ('rcall','jmp','lpm','elpm'): cost=3
            elif op in ('rjmp','push','pop','ld','ldd','st','std','lds','sts','adiw','sbiw','mul','muls','mulsu'): cost=2
            else: cost=1
            cycles+=cost
        totals[label]=cycles
    print(f"AVR mixed-mask tile cycles (no interrupts): previous {totals['previous']}, unrolled {totals['unrolled']}, compact {totals['compact']}")
    if totals['unrolled']>=totals['previous']: raise SystemExit('FAIL: unrolling did not reduce mixed-mask cycles')

    if totals['compact']>=totals['previous']: raise SystemExit('FAIL: compact pixel-unrolled copier regressed against the C baseline')
