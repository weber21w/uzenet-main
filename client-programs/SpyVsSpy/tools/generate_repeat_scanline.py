"""Generate direct legacy/repeat packet pixels at the existing beam positions.

One RGB bank is retained for a repeated cell. Explicit cell lookups run after
pixel0's three-way dispatch; colors6/7 finish after pixel7. A shared repeat
sequence uses two extra stack bytes. No SPI overlap yet.
"""
from generate_packed_scanline import generate as packed_generate,convert,conditional,wait
from generate_sparse_scanline import WIDTHS
from rom import ROOT,write_if_changed

OUTS=[sum(WIDTHS[:i]) for i in range(8)]
BANK=list(range(8,16))


def operations(cell,fg):
    future=cell+1;ops=[]
    def add(text,cost=1,pixel=None):ops.append((text,cost,pixel))
    if fg:
        if future%2==0:add(f'lds r29,spy_packed_palrow+{future//2}',2)
        for i in range(0,8,2):
            add('ld r28,X+',2)
            if i<6:
                add(f'ld r{BANK[i]},Y',2,i)
                add(f'ldd r{BANK[i+1]},Y+1',2,i+1)
    else:
        for i in range(0,8,4):
            add('ld r24,X+',2);add('mov r28,r24');add('andi r28,15')
            # Stage the high nibble early to fill a one-clock pixel gap.
            add('swap r24')
            if i==0 and future%2==0:add(f'lds r29,spy_packed_palrow+{future//2}',2)
            add(f'ld r{BANK[i]},Y',2,i);add(f'ldd r{BANK[i+1]},Y+1',2,i+1)
            add('mov r28,r24');add('andi r28,15')
            if i<4:
                add(f'ld r{BANK[i+2]},Y',2,i+2);add(f'ldd r{BANK[i+3]},Y+1',2,i+3)
    return ops


def body(out,ops,limit):
    clock=6;index=0;events={t:i for i,t in enumerate(OUTS[1:7],1)}
    while clock<limit:
        if clock in events:
            out.append(f'out VIDEO,r{BANK[events[clock]]}');clock+=1;continue
        end=min((t for t in events if t>clock),default=limit)
        if index<len(ops):
            text,cost,pixel=ops[index]
            if clock+cost<=end and (pixel is None or clock>OUTS[pixel]):
                out.append(text);clock+=cost;index+=1;continue
        out.append('nop');clock+=1
    assert index==len(ops),('Repeat raster work does not fit',ops[index:])


def generate():
    old=packed_generate()
    out=[old[:old.index('.section .text.spy_packed_prefix')],
         '.section .text.spy_packed_prefix,"ax",@progbits','.global spy_packed_prefix','spy_packed_prefix:']
    wait(out,4)
    out += [*[f'ld r{r},X+' for r in range(4,8)],'mov r24,r4','and r24,r5','and r24,r6','and r24,r7',
            'cpi r24,255','brne .Lrepeat_legacy',*[f'ld r{r},X+' for r in range(4,8)],
            *[f'ld r{r},X+' for r in range(16,20)],'rjmp .Lrepeat_header_done','.Lrepeat_legacy:',
            *[f'clr r{r}' for r in range(16,20)]]
    wait(out,13)
    out += ['.Lrepeat_header_done:','lds r29,spy_packed_palrow']
    conditional(out,4,0,*convert(BANK),'repeat_prefix')
    out += ['ret','.section .text.spy_packed_draw_line,"ax",@progbits','.global spy_packed_draw_line','spy_packed_draw_line:',
            'rjmp .Lrepeat_first_cell','.Lrepeat_keep_middle:']
    # Called at cell clock7 (entry10). Five identical held-color outputs are
    # shared across all repeat dispatches; RET ends exactly at pixel7 clock40.
    wait(out,2)
    for i in range(2,7):
        out += [f'out VIDEO,r{BANK[i]}']
        if i<6:wait(out,OUTS[i+1]-OUTS[i]-1)
    out += ['ret']
    # Place repeat paths before the main fall-through path so every dispatch
    # and return stays within RJMP's range without a longer pixel interval.
    for cell in range(31):
        out += [f'.Lrepeat_keep_{cell}:'];wait(out,2)
        out += ['out VIDEO,r9','rcall .Lrepeat_keep_middle','out VIDEO,r15']
        wait(out,3);out += [f'rjmp .Lrepeat_cell_{cell+1}']
    out += ['.Lrepeat_first_cell:'];wait(out,27)
    for cell in range(32):
        out += [f'.Lrepeat_cell_{cell}:','out VIDEO,r8']
        if cell<31:
            future=cell+1
            out += [f'sbrc r{16+future//8},{future%8}',f'rjmp .Lrepeat_keep_{cell}',
                    f'sbrc r{4+future//8},{future%8}',f'rjmp .Lrepeat_fg_{cell}','nop']
            body(out,operations(cell,False),40)
            out += [f'.Lrepeat_explicit_tail_{cell}:','out VIDEO,r15','ld r14,Y','ldd r15,Y+1','nop']
        else:
            wait(out,5);body(out,[],40)
            out += ['out VIDEO,r15'];wait(out,5);out += ['out VIDEO,r2','ret']
    for cell in range(31):
        out += [f'.Lrepeat_fg_{cell}:'];body(out,operations(cell,True),38)
        out += [f'rjmp .Lrepeat_explicit_tail_{cell}']
    compact=[];pending=0
    for instruction in out+['']:
        if instruction=='nop':pending+=1;continue
        wait(compact,pending);pending=0
        if instruction:compact.append(instruction)
    return '\n'.join(compact)+'\n'


if __name__=='__main__':write_if_changed(ROOT/'data/sparse/repeat-scanline.inc',generate())
