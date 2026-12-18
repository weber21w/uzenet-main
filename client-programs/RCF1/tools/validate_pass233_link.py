#!/usr/bin/env python3
"""Exercise two consoles and audit every path of the mixer UART helpers."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def need(ok, message):
    if not ok:
        raise SystemExit('FAIL '+message)
    print('PASS '+message)

def service(source, kind, status, head, tail):
    """Execute the small AVR helpers, counting RCALL, skips and RET clocks.
    This also tests pointer wrap; no peripheral/video emulator is needed."""
    start=source.index('adpcm4_uart_'+kind+'_shared:', source.index('#if UART\nadpcm4_uart_rx_shared:'))
    end=source.index('    ret',start)+len('    ret')
    lines=[]; labels={}
    for line in source[start:end].splitlines()[1:]:
        line=line.split('/*')[0].strip()
        if not line: continue
        if line.endswith(':'): labels[line[:-1]]=len(lines)
        else: lines.append(line)
    base=0x300 if kind=='rx' else 0x400
    memory={'uart_rx_head':head,'uart_tx_head':head,'uart_tx_tail':tail,
            '_SFR_MEM_ADDR(UCSR0A)':status,'_SFR_MEM_ADDR(UDR0)':0x5a,
            base+tail:0x6e}
    regs={'r0':0,'r16':0,'r18':0,'ZL':0,'ZH':0}
    def value(v):
        if v in regs: return regs[v]
        if v.startswith('(UART_'): return 31 if kind=='rx' else 7
        if v.startswith('lo8('): return (-base)&255
        if v.startswith('hi8('): return ((-base)>>8)&255
        return int(v)
    def address(): return regs['ZL']|(regs['ZH']<<8)
    cycles=3; pc=0; zero=False; carry=0
    while pc<len(lines):
        op,*rest=lines[pc].split(None,1); pc+=1
        args=rest[0].split(',') if rest else []
        if op=='lds': regs[args[0]]=memory.get(args[1],0); cycles+=2
        elif op=='sts': memory[args[0]]=regs[args[1]]; cycles+=2
        elif op in ('mov','ldi'): regs[args[0]]=value(args[1]); cycles+=1
        elif op=='andi': regs[args[0]]&=value(args[1]); cycles+=1
        elif op=='inc': regs[args[0]]=(regs[args[0]]+1)&255; cycles+=1
        elif op in ('subi','sbci'):
            v=regs[args[0]]-value(args[1])-(carry if op=='sbci' else 0)
            carry=int(v<0); regs[args[0]]=v&255; cycles+=1
        elif op=='cp': zero=regs[args[0]]==regs[args[1]]; cycles+=1
        elif op in ('sbrc','sbrs'):
            bit=7 if args[1]=='RXC0' else 5
            skip=bool(regs[args[0]]&(1<<bit))==(op=='sbrs')
            cycles+=2 if skip else 1
            if skip: pc+=1 # next instruction is a one-word RJMP
        elif op in ('rjmp','brne'):
            taken=op=='rjmp' or not zero
            cycles+=2 if taken else 1
            if taken: pc=labels[args[0].rstrip('f')]
        elif op=='ADPCM_PAD': cycles+=int(args[0])
        elif op=='ld': regs[args[0]]=memory.get(address(),0); cycles+=2
        elif op=='st': memory[address()]=regs[args[1]]; cycles+=2
        elif op=='ret': cycles+=4; break
        else: raise AssertionError(op)
    return cycles,memory

for name in ('Stock','Vram'):
    src=(ROOT/f'scanlineMixer/soundMixerSpiRamAdpcm4{name}.s').read_text()
    cycles,mem=service(src,'rx',0x80,31,0)
    need(cycles==26 and mem['uart_rx_head']==0 and mem[0x31f]==0x5a,
         name+' RX active wraps at 32 in 26 clocks')
    cycles,mem=service(src,'rx',0,31,0)
    need(cycles==26 and mem['uart_rx_head']==31,name+' RX idle is 26 clocks')
    for ready in (False,True):
        for queued in (False,True):
            cycles,mem=service(src,'tx',0x20 if ready else 0,0 if queued else 7,7)
            active=ready and queued
            need(cycles==30 and mem['uart_tx_tail']==(0 if active else 7),
                 f'{name} TX ready={ready} queued={queued}: 30 clocks, correct wrap')
            if active: need(mem['_SFR_MEM_ADDR(UDR0)']==0x6e,name+' TX sends ring byte')

gcc=shutil.which('gcc')
need(gcc is not None,'host C compiler available')
with tempfile.TemporaryDirectory(prefix='rcproam_link_') as td:
    exe=Path(td)/('link_test.exe' if __import__('sys').platform=='win32' else 'link_test')
    command=[gcc,'-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-sign-compare',
             '-DRCP_HOST_TEST','-DRCP_HOST_FLAT_ROAD','-Itools/nes_equiv/shim','-I.',
             'tools/link_host_test.c','rcp_link.c','car_physics.c','rcp_contact.c',
             'rcp_ai.c','assets/ai_line.c','assets/track_surface.c','-o',str(exe)]
    subprocess.run(command,cwd=ROOT,check=True)
    subprocess.run([str(exe)],cwd=ROOT,check=True)

# avr-size's Data summary excludes the custom compositor sections. Check the
# actual end of allocations in the linker's SRAM address space instead.
mapfile=ROOT/'default/RcProAm.map'
if mapfile.exists():
    match=re.search(r'0x([0-9a-f]+)\s+(?:PROVIDE \()?__bss_end\b',mapfile.read_text())
    if match:
        end=int(match[1],16)-0x800000
        need(0x1100-end>=220,f'linked SRAM leaves {0x1100-end} bytes for stack')
