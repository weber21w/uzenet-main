#!/usr/bin/env python3
"""Generate a raw-row pixel pipeline with one-cell RGB lookahead.

The existing logical pixels/pitch are retained. No active SPI streaming is
introduced by this generator. All low registers are owned by the field raster;
the kernel saves them once around the video call.
"""
from generate_sparse_scanline import WIDTHS
import re
from rom import ROOT,write_if_changed

OUTS=[sum(WIDTHS[:i]) for i in range(8)]


def wait(out,clocks):
    out += ['rjmp .']*(clocks//2)+['nop']*(clocks%2)


def convert(registers=None):
    """Return FG/BG conversion instructions for eight colors (no output)."""
    fg=[];bg=[]
    if registers is None:
        for _ in range(4):fg += ['ld r28,X+','ld r24,Y','st Z+,r24','ldd r24,Y+1','st Z+,r24']
        for _ in range(2):
            bg += ['ld r25,X+','mov r28,r25','andi r28,15','ld r24,Y','st Z+,r24','ldd r24,Y+1','st Z+,r24',
                   'mov r28,r25','swap r28','andi r28,15','ld r24,Y','st Z+,r24','ldd r24,Y+1','st Z+,r24']
    else:
        for i in range(0,8,2):fg += ['ld r28,X+',f'ld r{registers[i]},Y',f'ldd r{registers[i+1]},Y+1']
        for i in range(0,8,4):
            bg += ['ld r25,X+','mov r28,r25','andi r28,15',f'ld r{registers[i]},Y',f'ldd r{registers[i+1]},Y+1',
                   'mov r28,r25','swap r28','andi r28,15',f'ld r{registers[i+2]},Y',f'ldd r{registers[i+3]},Y+1']
    return fg,bg


def conditional(out,flag,bit,fg,bg,label):
    # Both forms take max(BG+3,FG+4). The FG data path is six clocks shorter.
    out += [f'sbrs r{flag},{bit}',f'rjmp .L{label}_bg',*fg]
    wait(out,5)
    out += [f'rjmp .L{label}_end',f'.L{label}_bg:',*bg,f'.L{label}_end:']


def operations(cell,fg,bank,ahead=1):
    future=cell+ahead;ops=[]
    def add(text,cost=1,pixel=None):ops.append((text,cost,pixel))
    if future%2==0:add(f'lds r29,spy_packed_palrow+{future//2}',2)
    if fg:
        for i in range(0,8,2):
            add('ld r28,X+',2);add(f'ld r{bank[i]},Y',2,i)
            if i+1<7:add(f'ldd r{bank[i+1]},Y+1',2,i+1)
    else:
        for i in range(0,8,4):
            add('ld r24,X+',2);add('mov r28,r24');add('andi r28,15')
            add(f'ld r{bank[i]},Y',2,i);add(f'ldd r{bank[i+1]},Y+1',2,i+1)
            add('mov r28,r24');add('swap r28');add('andi r28,15')
            add(f'ld r{bank[i+2]},Y',2,i+2)
            if i+3<7:add(f'ldd r{bank[i+3]},Y+1',2,i+3)
    return ops


def body(out,ops,bank,limit):
    """Place fixed pixel writes and schedule lookups after old colors are read."""
    clock=0;index=0;events={t:i for i,t in enumerate(OUTS[:7])}
    while clock<limit:
        if clock in events:
            out.append(f'out VIDEO,r{bank[events[clock]]}');clock+=1;continue
        next_event=min((t for t in events if t>clock),default=limit)
        if index<len(ops):
            text,cost,pixel=ops[index]
            if clock+cost<=min(next_event,limit) and (pixel is None or clock>OUTS[pixel]):
                out.append(text);clock+=cost;index+=1;continue
        out.append('nop');clock+=1
    assert index==len(ops),('Unscheduled pixel work',limit,ops[index:])


def mixer_macros():
    # Reuse the verified AVR instruction macros literally. The standalone
    # caller-owned APIs keep their original source and independent oracle.
    mixer=(ROOT/'src/apu_inline.S').read_text()
    macros=mixer[mixer.index('.macro SPY_MIX_WAIT'):mixer.index('.section .text.spy_inline_reset')]
    assert macros.count('.macro ')==3 and macros.count('.endm')==3 and '.section' not in macros
    return macros


def generate_mixer():
    # Absolute LDS/STS have the same two-clock cost as LDD/STD. The interrupt
    # wrapper saves r0/Z; the phase register is saved here. X/Y stay untouched.
    macros=mixer_macros()
    macros=re.sub(r'(?m)^(\s*)ldd\s+([^,]+),Y\+(\d+)[ \t]*$',r'\1lds \2,spy_packed_audio+\3',macros)
    macros=re.sub(r'(?m)^(\s*)std\s+Y\+(\d+),([^\n]+)$',r'\1sts spy_packed_audio+\2,\3',macros)
    assert 'Y+' not in macros
    out=['/* Generated from the GPL-3.0-or-later SMB3/Zelda macros in src/apu_inline.S. */',macros,
         '.section .text.spy_packed_kernel_mixer,"ax",@progbits','.global update_sound','update_sound:',
         'nop','sbrc r30,0','rjmp .',
         'lds r0,spy_packed_audio+SPY_INLINE_LAST_SAMPLE','sts _SFR_MEM_ADDR(OCR2A),r0',
         'push r18','mov r18,r30','sbrc r18,0','rjmp .Lpacked_kernel_preeq',
         '.Lpacked_kernel_mix:','SPY_TONAL','SPY_NOISE','sts spy_packed_audio+SPY_INLINE_LAST_SAMPLE,r30']
    wait(out,4)
    out+=['sbrc r18,1','sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN','pop r18','ret','.Lpacked_kernel_preeq:']
    wait(out,46)
    out+=['sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN','rjmp .Lpacked_kernel_mix']
    return '\n'.join(out)+'\n'


def generate():
    macros=mixer_macros()
    macros=re.sub(r'(?m)^(\s*)ldd\s+([^,]+),Y\+(\d+)[ \t]*$',r'\1lds \2,spy_packed_audio+\3',macros)
    macros=re.sub(r'(?m)^(\s*)std\s+Y\+(\d+),([^\n]+)$',r'\1sts spy_packed_audio+\2,\3',macros)
    macros=macros.replace('ZL','r24').replace('ZH','r25')
    assert 'Y+' not in macros
    out=['/* Generated AVR code; one color bank and a Z-preserving SMB3/Zelda mixer. */',macros,
         '.section .text.spy_packed_hsync,"ax",@progbits',
         '.global spy_packed_hsync','spy_packed_hsync:',
         'cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN',
         'movw r26,r24']
    wait(out,9)
    out+=['lds r0,spy_packed_audio+SPY_INLINE_LAST_SAMPLE','sts _SFR_MEM_ADDR(OCR2A),r0',
          'SPY_TONAL','SPY_NOISE','sts spy_packed_audio+SPY_INLINE_LAST_SAMPLE,r24']
    wait(out,10)
    out += ['sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN']
    wait(out,6)
    out += ['lds r0,sync_pulse','dec r0','sts sync_pulse,r0','ret',
         '.section .text.spy_packed_prefix,"ax",@progbits','.global spy_packed_prefix','spy_packed_prefix:',
         'rjmp .','rjmp .',*[f'ld r{r},X+' for r in range(4,8)],'lds r29,spy_packed_palrow']
    for i in range(1):
        fg,bg=convert(list(range(8+i*8,16+i*8)))
        conditional(out,4,i,fg,bg,f'packed_prefix{i}')
    out += ['ret','.section .text.spy_packed_draw_line,"ax",@progbits','.global spy_packed_draw_line','spy_packed_draw_line:']
    wait(out,26)
    out += ['sbrc r4,1','rjmp .Lpacked_fg_0']
    for cell in range(32):
        bank=list(range(8,16))
        out += [f'.Lpacked_bg_{cell}:','nop']
        ops=operations(cell,False,bank) if cell<31 else []
        body(out,ops,bank,40)
        out += [f'.Lpacked_tail_{cell}:',f'out VIDEO,r{bank[7]}']
        if cell<31:out += [f'ldd r{bank[7]},Y+1']
        if cell<30:
            nxt=cell+2;out += [f'sbrc r{4+nxt//8},{nxt%8}',f'rjmp .Lpacked_fg_{cell+1}']
        elif cell==30:wait(out,2)
        else:
            wait(out,5);out += ['out VIDEO,r2','ret']
    for cell in range(31):
        bank=list(range(8,16))
        out += [f'.Lpacked_fg_{cell}:']
        body(out,operations(cell,True,bank),bank,38)
        out += [f'rjmp .Lpacked_tail_{cell}']
    # Two adjacent NOPs can use one two-clock instruction. Labels and every
    # useful instruction remain boundaries, so pixel writes retain their times.
    compact=[];pending=0
    for instruction in out+['']:
        if instruction=='nop':pending+=1;continue
        wait(compact,pending);pending=0
        if instruction:compact.append(instruction)
    return '\n'.join(compact)+'\n'


if __name__=='__main__':
    write_if_changed(ROOT/'data/sparse/packed-scanline.inc',generate())
    write_if_changed(ROOT/'data/sparse/packed-mixer.inc',generate_mixer())
