#!/usr/bin/env python3
"""Exhaustive AVR pitch check and Timer1/stack comparison with iteration 72.

Uses a standalone harness, not a full-game timing/stack validation. Requires
AVR GCC/binutils and the official CUzeboxEx command API.
"""
from pathlib import Path
import argparse, hashlib, tempfile, subprocess, json
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--emulator',type=Path,default=(root/'../../../cuzebox-ex/cuzebox').resolve())
parser.add_argument('--output',type=Path)
args=parser.parse_args()
# Preserve the exact iteration-72 algorithm as the independent AVR baseline.
old=r"""(uint32_t frequency){
    const uint32_t reciprocal=(349440000ULL*16777216ULL)/F_CPU;
    uint32_t step=((uint64_t)frequency*reciprocal+8388608UL)>>24;
    uint32_t remainder=frequency*349440000UL+F_CPU/2u-step*F_CPU;
    return step+(remainder>=F_CPU);
}
"""
harness=r'''
#include <avr/io.h>
#include <stdint.h>
extern uint32_t NamcoFrequencyStep(uint32_t);
volatile uint32_t completed,failed_at;
volatile uint16_t old_max,new_max;
volatile uint8_t result;
volatile uint16_t old_stack,new_stack;
extern uint8_t __bss_end;
__attribute__((noinline)) static void mark_stack(void){
    volatile uint8_t *p=&__bss_end;uint16_t top=SP;
    while((uint16_t)p<top)*p++=165;
}
__attribute__((noinline)) static uint16_t stack_used(void){
    volatile uint8_t *p=&__bss_end;
    while(*p==165)p++;
    return RAMEND+1u-(uint16_t)p;
}
__attribute__((noinline)) void done_marker(void){for(;;)__asm__ volatile("nop");}
uint32_t Reference'''+old+r'''
int main(void){
    TCCR1B=1;
    for(uint32_t f=0;f<0x100000UL;f++){
        uint16_t start=TCNT1;
        uint32_t reference=Reference(f);
        uint16_t old_cycles=TCNT1-start;
        start=TCNT1;
        uint32_t actual=NamcoFrequencyStep(f);
        uint16_t new_cycles=TCNT1-start;
        if(old_cycles>old_max)old_max=old_cycles;
        if(new_cycles>new_max)new_max=new_cycles;
        if(reference!=actual){result=2;failed_at=f;done_marker();}
        completed=f+1;
    }
    mark_stack();
    for(uint32_t f=0;f<0x100000UL;f++)completed=Reference(f);
    old_stack=stack_used();
    mark_stack();
    for(uint32_t f=0;f<0x100000UL;f++)completed=NamcoFrequencyStep(f);
    new_stack=stack_used();
    completed=0x100000UL;result=1;done_marker();
}
'''
with tempfile.TemporaryDirectory() as t:
    t=Path(t);(t/'test.c').write_text(harness)
    subprocess.run(['avr-gcc','-mmcu=atmega644','-DF_CPU=28636360UL','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-fno-toplevel-reorder','-fno-common','-Wl,--gc-sections','-I'+str(root/'arcade'),str(t/'test.c'),str(root/'arcade/namco.c'),'-o',str(t/'test.elf')],check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(t/'test.elf'),str(t/'test.hex')],check=True)
    symbols={name:int(addr,16) for addr,typ,name in (line.split() for line in subprocess.check_output(['avr-nm',str(t/'test.elf')],text=True).splitlines() if len(line.split())==3)}
    print('Running all 1048576 AVR pitch inputs and stack/timer sweeps',flush=True)
    with launch(args.emulator,t/'test.hex',t/'test.elf') as client:
        client.run_to('done_marker')
        results={}
        for name,size in [('result',1),('completed',4),('failed_at',4),('old_max',2),('new_max',2),('old_stack',2),('new_stack',2)]:
            results[name]=int.from_bytes(bytes(client.memory(name,size)),'little')
        assert results['result']==1 and results['completed']==1048576,results
        assert results['new_max']<=results['old_max'],results
        results.update(scope='Standalone AVR frequency harness; not full-game stack or timing',
                       source_sha256=hashlib.sha256((root/'arcade/namco.c').read_bytes()).hexdigest(),
                       emulator_sha256=hashlib.sha256(args.emulator.read_bytes()).hexdigest())
        print('AVR pitch: PASS '+json.dumps(results),flush=True)
        if args.output:args.output.write_text(json.dumps(results,indent=2)+'\n')
