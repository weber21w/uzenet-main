"""Interleave real BG bytes and FG-cache refill bytes at fixed pixel positions.

Alternating lookahead paths consume three SPI bytes and two. A BG lookahead
decodes two original bytes; an FG lookahead reads its existing SRAM pixels.
Every even cell and each explicit odd FG cell stores one refill byte through Z.
Three more bytes are received in the held final cell; a fourth is porch work.
The existing sixteen palette page selectors are retained in this row kernel.
This is a row kernel, not a complete field or a publication/refill scheduler.
"""
from generate_packed_scanline import generate as packed_generate,wait
from generate_repeat_scanline import operations as repeat_operations,OUTS,BANK
from rom import ROOT,write_if_changed


def body(out,cell,fg):
    even = not cell % 2
    future = cell+1
    if even and fg:
        # Keep future pixel5 in r25 until its old value is output. Prefetch
        # the fourth pair into r21 while waiting for old pixels4/5; this lets
        # future pixel6 be ready before the final SPI receive and short jump.
        events = {2:('ld r28,X+',2),4:('ld r8,Y',2),6:('out VIDEO,r9',1),
            7:('ldd r9,Y+1',2),9:('ld r28,X+',2),
            11:((f'bst r{4+(cell+2)//8},{(cell+2) % 8}' if cell < 30 else 'nop'),1),
            12:('out VIDEO,r10',1),13:('ld r10,Y',2),15:('ldd r18,Y+1',2),
            17:('out VIDEO,r11',1),18:('out _SFR_IO_ADDR(SPDR),r1',1),
            19:('mov r11,r18',1),20:('ld r28,X+',2),22:('ld r21,X+',2),24:('out VIDEO,r12',1),
            25:('ld r12,Y',2),27:('ldd r25,Y+1',2),29:('mov r28,r21',1),
            30:('out VIDEO,r13',1),31:('mov r13,r25',1),32:('ld r25,Y',2),
            35:('out VIDEO,r14',1),36:('out _SFR_IO_ADDR(SPDR),r1',1),
            37:('in r24,_SFR_IO_ADDR(SPDR)',1)}
        clock = 2
        while clock < 38:
            text,cost = events.get(clock,('nop',1))
            out.append(text);clock += cost
        return
    if fg:
        events = {2:('ld r28,X+',2),4:(f'lds r29,spy_packed_palrow+{future//2}',2),
            6:('out VIDEO,r9',1),7:('in r24,_SFR_IO_ADDR(SPDR)',1),8:('out _SFR_IO_ADDR(SPDR),r1',1),
            9:('ld r8,Y',2),11:(f'bst r{4+(cell+2)//8},{(cell+2) % 8}',1),
            12:('out VIDEO,r10',1),13:('ldd r9,Y+1',2),15:('ld r28,X+',2),17:('out VIDEO,r11',1),
            18:('ld r10,Y',2),20:('ldd r11,Y+1',2),22:('ld r28,X+',2),24:('out VIDEO,r12',1),
            25:('ld r12,Y',2),27:('out _SFR_IO_ADDR(SPDR),r1',1),28:('st Z+,r24',2),
            30:('out VIDEO,r13',1),31:('ldd r13,Y+1',2),33:('ld r28,X+',2),35:('out VIDEO,r14',1)}
        clock = 2
        while clock < 38:
            text,cost = events.get(clock,('nop',1))
            out.append(text);clock += cost
        return
    ops = []
    if not even:
        ops.append((f'lds r29,spy_packed_palrow+{future//2}',2,None,0))
    if cell < 30:
        ops.append((f'bst r{4+(cell+2)//8},{(cell+2) % 8}',1,None,0))
    ready = 0
    byte = 0
    for text,cost,pixel in repeat_operations(cell,False):
        if text.startswith('lds r29,'):
            continue
        elif text == 'ld r24,X+':
            ready = ((0 if even else 9),(20 if even else 27))[byte]
            byte += 1
        else:
            ops.append((text,cost,pixel,ready))
    events = {t:(f'out VIDEO,r{BANK[i]}',1) for i,t in enumerate(OUTS[1:7],1)}
    if even:
        events.update({18:('out _SFR_IO_ADDR(SPDR),r1',1),
            36:('out _SFR_IO_ADDR(SPDR),r1',1),37:('in r24,_SFR_IO_ADDR(SPDR)',1)})
        events[19] = ('in r24,_SFR_IO_ADDR(SPDR)',1)
        limit = 36
        out.append('in r24,_SFR_IO_ADDR(SPDR)')
        clock = 4
    else:
        events.update({7:('in r24,_SFR_IO_ADDR(SPDR)',1),8:('out _SFR_IO_ADDR(SPDR),r1',1),
            26:('out _SFR_IO_ADDR(SPDR),r1',1)})
        events[25] = ('in r24,_SFR_IO_ADDR(SPDR)',1)
        limit = 40
        clock = 3
    index = 0
    while clock < limit:
        if clock in events:
            text,cost = events[clock]
            out.append(text);clock += cost;continue
        end = min((t for t in events if t > clock),default=limit)
        if index < len(ops):
            text,cost,pixel,ready = ops[index]
            if clock >= ready and clock+cost <= end and (pixel is None or clock > OUTS[pixel]):
                out.append(text);clock += cost;index += 1;continue
        out.append('nop');clock += 1
    assert index == len(ops), ('Unscheduled multiplex row',cell,fg,clock,ops[index:])
    if even:
        out += ['out _SFR_IO_ADDR(SPDR),r1','in r24,_SFR_IO_ADDR(SPDR)']
        out.append('ld r25,Y')


def generate():
    packed = packed_generate()
    pre = packed[:packed.index('.section .text.spy_packed_prefix')].replace('spy_packed_hsync','spy_mux_hsync')
    out = [pre,'.section .text.spy_mux_prefix,"ax",@progbits','.global spy_mux_prefix','spy_mux_prefix:']
    wait(out,24)
    out += [*[f'lds r{4+i},mux_workspace+128+{i}' for i in range(4)],
        'lds r29,spy_packed_palrow',
        'bst r4,1','sbrs r4,0','rjmp .Lmux_first_bg','out _SFR_IO_ADDR(SPDR),r1']
    for i in (0,2):
        out += ['ld r28,X+',f'ld r{8+i},Y',f'ldd r{9+i},Y+1']
    wait(out,3)
    out += ['out _SFR_IO_ADDR(SPDR),r1']
    for i in (4,6):
        out += ['ld r28,X+',f'ld r{8+i},Y',f'ldd r{9+i},Y+1']
    wait(out,4)
    out += ['out _SFR_IO_ADDR(SPDR),r1','ret','.Lmux_first_bg:']
    for i in (0,4):
        if i:
            out.append('nop')
        out += ['out _SFR_IO_ADDR(SPDR),r1','in r25,_SFR_IO_ADDR(SPDR)',
            'mov r28,r25','andi r28,15',f'ld r{8+i},Y',f'ldd r{9+i},Y+1',
            'mov r28,r25','swap r28','andi r28,15',f'ld r{10+i},Y',f'ldd r{11+i},Y+1']
    out += ['nop','out _SFR_IO_ADDR(SPDR),r1','ret',
        '.section .text.spy_mux_draw_line,"ax",@progbits','.global spy_mux_draw_line','spy_mux_draw_line:',
        'rjmp .Lmux_cell_0']
    for cell in range(32):
        out += [f'.Lmux_cell_{cell}:','out VIDEO,r8']
        if cell < 31:
            out.append(f'brtc .Lmux_bg_{cell}')
            body(out,cell,True)
            out += [f'rjmp .Lmux_tail_{cell}',f'.Lmux_bg_{cell}:']
            body(out,cell,False)
            out += [f'.Lmux_tail_{cell}:','out VIDEO,r15']
            if not cell % 2:
                out += ['mov r14,r25','ldd r15,Y+1','st Z+,r24']
            else:
                out += ['ld r14,Y','ldd r15,Y+1','out _SFR_IO_ADDR(SPDR),r1']
        else:
            events = {t:(f'out VIDEO,r{8+i}',1) for i,t in enumerate(OUTS[1:],1)}
            events.update({8:('in r24,_SFR_IO_ADDR(SPDR)',1),9:('out _SFR_IO_ADDR(SPDR),r1',1),
                10:('st Z+,r24',2),26:('in r24,_SFR_IO_ADDR(SPDR)',1),27:('out _SFR_IO_ADDR(SPDR),r1',1),
                28:('st Z+,r24',2),44:('in r24,_SFR_IO_ADDR(SPDR)',1),45:('out _SFR_IO_ADDR(SPDR),r1',1)})
            clock = 1
            while clock < 46:
                text,cost = events.get(clock,('nop',1))
                out.append(text);clock += cost
            out += ['out VIDEO,r2','st Z+,r24','ret']
    return '\n'.join(out)+'\n'


if __name__ == '__main__':
    write_if_changed(ROOT/'data/sparse/mux-scanline.inc',generate())
