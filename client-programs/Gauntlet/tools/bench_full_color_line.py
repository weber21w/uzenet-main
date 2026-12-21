"""Run the bounded line on CUzeBox's AVR core in a standalone disposable ROM.

Measures execution/return timing; does not validate sync or a displayed frame.
Reuses default/cuzebox.exe and never patches the normal cartridge.
"""
import argparse,hashlib,json,re,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls
from generate_full_color_line import generate

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/line-probe'

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--fine',type=int,choices=range(8),default=0)
    parser.add_argument('--compact',action='store_true')
    options=parser.parse_args();fine=options.fine
    OUT.mkdir(parents=True,exist_ok=True)
    generate(OUT/'bounded-scanline.S',fine,options.compact)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes()
    # A tiny standalone startup reaches the call gate without game code.
    # Four bytes above SP are reserved for the debugger's return trampoline.
    (OUT/'startup.S').write_text('''#include <avr/io.h>
.section .text
.global _start,LoadWorld,__bss_end
.set __bss_end,0x800e00
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
.org 0x1000
#include "bounded-scanline.S"
.org 0x4000
.rept 4096
    .byte 0x5b
.endr
''')
    def wsl(*args):return subprocess.check_output(['wsl.exe','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/line-probe/'
    wsl('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0',
        '-Wl,-e,_start','-Iexperiments/full-color',stem+'startup.S','-o',stem+'probe.elf')
    wsl('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    (OUT/'Gauntlet.sym').write_text(wsl('avr-nm',stem+'probe.elf'))
    binary=(OUT/'probe.bin').read_bytes();header=bytearray(original[:512])
    struct.pack_into('<I',header,8,len(binary));struct.pack_into('<I',header,334,zlib.crc32(binary))
    (OUT/'GAUNT128.UZE').write_bytes(header+binary)
    codec=(ROOT/'player_codec.h').read_text()
    seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',codec)[1].split(',')))
    records=[];head_stack_bytes=0
    with Calls(OUT,OUT/'emulator',resident_bootloader=False,spiram_pages_mode=4) as c:
        c.write('SRAM',0x400,bytes(i*17 for i in seq))
        c.write('SRAM',0x600,bytes(range(256))*8)
        for row in range(8):
            lines=[[0]*30,[63]*30,[64]*30,[127]*30,[0,63,64,127,31,95]*5]
            if fine:
                lines=[ids+[ids[0]] for ids in lines]
                # Exercise both tail entry sites for both tile sources,
                # including every extreme RAM/flash transition at the edge.
                lines += [[0]*29+[previous,last]
                          for previous in (0,63,64,127) for last in (0,63,64,127)]
            for ids in lines:
                descriptor_base=0x522 if options.compact else 256
                c.write('SRAM',descriptor_base,bytes(ids[1:]+[0]))
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym['fc_line_begin']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                values={2:0,17:0,22:0x40+row*2,23:6+row,27:4,28:descriptor_base&255,29:descriptor_base>>8,
                    30:(ids[0]*4)&255,31:(0x40+row*2 if ids[0]>=64 else 6+row)}
                commands=[f'WRITE_REG R{k} {v}' for k,v in values.items()]
                for start in range(0,len(commands),8):c.api.commands(commands[start:start+8])
                c.api.command(f'WRITE_MEM IO 95 {int(ids[0]>=64)}')
                before=c.api.command('READ_REGS')
                c.api.command('STEP_INTO')
                if options.compact and fine and not records:
                    c.api.command(f'RUN_TO {c.sym["FullColorHeadDecode"]//2}');c.api.wait()
                    head_state=c.api.command('READ_REGS')
                    head_stack_bytes=c.sp+2-head_state['sp']
                    assert head_stack_bytes==2,head_state
                c.api.command(f'RUN_TO {c.gate//2}');c.api.wait()
                after=c.api.command('READ_REGS')
                cycles=(after['cycle']-before['cycle'])&0xffffffff
                assert cycles==1497,(row,ids,cycles)
                assert after['sp']==c.sp+4
                extra=bool(fine and fine >= (1 if ids[30]>=64 else 2))
                assert after['regs'][28]+after['regs'][29]*256==descriptor_base+30+extra
                assert c.api.memory('IO',0x28,1)==b'\0','PORTC did not end black'
                records.append(dict(row=row,first_descriptor=ids[0],mixed=len(set(ids))>1,cycles=cycles))
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,cases=len(records),fine_x=fine,compact=options.compact,cycles_including_gate_ret=1497,
        line_cycles=1493,head_stack_bytes=head_stack_bytes,normal_uze_sha256=hashlib.sha256(original).hexdigest(),
        scope='Isolated CUzeBox AVR execution, no interrupts/sync/frame integration',samples=records)
    report=('result-compact.json' if fine==0 else f'result-fine{fine}-compact.json') if options.compact else ('result.json' if fine==0 else f'result-fine{fine}.json')
    (OUT/report).write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
