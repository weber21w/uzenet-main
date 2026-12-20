"""Add sequential row headers and palette copies to the qualified mux pixels.

HSync receives FG-pointer bytes and mask0 inside existing padding. The 132-clock
prefix receives mask1..3/write-pointer bytes, copies sixteen palette selectors,
and prepares cell0. The draw entry launches the byte formerly launched by the
standalone prefix; its two-clock entry and all pixel/refill cells are preserved.
"""
from generate_mux_scanline import generate as row_generate
from generate_packed_scanline import wait
from rom import ROOT,write_if_changed


def prefix_path(fg):
    out = []
    events = {100:('out _SFR_IO_ADDR(SPDR),r1',1),101:('in r25,_SFR_IO_ADDR(SPDR)',1)}
    if fg:
        ops = [('ld r28,X+',2),('ld r8,Y',2),('ldd r9,Y+1',2),
            ('ld r28,X+',2),('ld r10,Y',2),('ldd r11,Y+1',2),
            ('ld r28,X+',2),('ld r12,Y',2),('ldd r13,Y+1',2),
            ('ld r28,X+',2),('ld r14,Y',2),('ldd r15,Y+1',2)]
        clock = 91
    else:
        ops = []
        for i in (0,4):
            ready = 86 if not i else 102
            ops += [('mov r28,r25',1,ready),('andi r28,15',1,ready),
                (f'ld r{8+i},Y',2,ready),(f'ldd r{9+i},Y+1',2,ready),
                ('mov r28,r25',1,ready),('swap r28',1,ready),('andi r28,15',1,ready),
                (f'ld r{10+i},Y',2,ready),(f'ldd r{11+i},Y+1',2,ready)]
        clock = 92
    index = 0
    while clock < 128:
        if clock in events:
            text,cost = events[clock]
            out.append(text);clock += cost;continue
        end = min((t for t in events if t > clock),default=128)
        if index < len(ops):
            op = ops[index]
            text,cost = op[:2]
            ready = 0 if fg else op[2]
            if clock >= ready and clock+cost <= end:
                out.append(text);clock += cost;index += 1;continue
        out.append('nop');clock += 1
    assert index == len(ops), ('Prefix conversion does not fit',fg,ops[index:])
    out.append('ret')
    return out


def generate():
    row = row_generate()
    cut = row.index('.section .text.spy_mux_prefix')
    sync = row[:cut]
    first = 'movw r26,r24\n'+'rjmp .\n'*4+'nop\n'
    assert sync.count(first) == 1
    sync = sync.replace(first,'nop\nin r18,_SFR_IO_ADDR(SPDR)\nout _SFR_IO_ADDR(SPDR),r1\n'+'rjmp .\n'*3+'nop\n')
    old = 'rjmp .\n'*5+'sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN)'
    # Match the complete fixed tail, including its pulse-counter maintenance.
    tail = ('rjmp .\n'*5+'sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN\n'+'rjmp .\n'*3+
        'lds r0,sync_pulse\ndec r0\nsts sync_pulse,r0\nret\n')
    assert sync.count(tail) == 1
    sync = sync.replace(tail,'in r19,_SFR_IO_ADDR(SPDR)\nout _SFR_IO_ADDR(SPDR),r1\n'+
        'lds r0,sync_pulse\ndec r0\nsts sync_pulse,r0\nrjmp .\nnop\n'+
        'sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN\n'+'rjmp .\n'*3+
        'in r4,_SFR_IO_ADDR(SPDR)\nout _SFR_IO_ADDR(SPDR),r1\nrjmp .\nnop\nret\n')
    out = [sync,'.section .text.spy_mux_prefix,"ax",@progbits','.global spy_mux_prefix','spy_mux_prefix:',
        'movw r28,r22','ldi r26,lo8(spy_packed_palrow)','ldi r27,hi8(spy_packed_palrow)']
    events = {}
    for clock,reg in ((4,5),(20,6),(36,7),(52,30),(68,31),(84,25)):
        events[clock] = ('out _SFR_IO_ADDR(SPDR),r1',1)
        events[clock+1] = (f'in r{reg},_SFR_IO_ADDR(SPDR)',1)
    ops = [('ld r24,Y+',2),('st X+,r24',2)]*16
    index = 0
    clock = 3
    while clock < 82:
        if clock in events:
            text,cost = events[clock]
            out.append(text);clock += cost;continue
        end = min(t for t in events if t > clock)
        if index < len(ops) and clock+ops[index][1] <= end:
            text,cost = ops[index];out.append(text);clock += cost;index += 1
        else:
            out.append('nop');clock += 1
    assert index == len(ops)
    out += ['movw r26,r18','nop','out _SFR_IO_ADDR(SPDR),r1','in r25,_SFR_IO_ADDR(SPDR)',
        'lds r29,spy_packed_palrow','bst r4,1','sbrs r4,0','rjmp .Lmux_field_prefix_bg',
        *prefix_path(True),'.Lmux_field_prefix_bg:',*prefix_path(False)]
    draw = row[row.index('.section .text.spy_mux_draw_line'):]
    assert draw.count('rjmp .Lmux_cell_0\n') == 1
    draw = draw.replace('rjmp .Lmux_cell_0\n','out _SFR_IO_ADDR(SPDR),r1\nnop\n')
    return '\n'.join(out)+'\n'+draw


if __name__ == '__main__':
    write_if_changed(ROOT/'data/sparse/mux-field-scanline.inc',generate())
