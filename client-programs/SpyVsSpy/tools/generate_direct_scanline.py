"""Generate mixed 2bpp SPI background / 4bpp SRAM foreground row pixels.

The current logical beam positions and SMB3/Zelda inline audio are retained.
Foreground cells consume four resident pair indexes; background cells consume
two SPI bytes. Both advance the sequential background stream by two bytes.
No queue, repeat mask, palette reduction or complete-field producer is implied.
"""
from generate_packed_scanline import generate as packed_generate,wait
from generate_repeat_scanline import operations as repeat_operations,OUTS,BANK
from rom import ROOT,write_if_changed


def body(out,cell,fg):
    ops = repeat_operations(cell,fg)
    if not fg:
        source = ops;ops = [('adiw r26,4',2,None,0)];ready = 0
        for text,cost,pixel in source:
            if text == 'ld r24,X+':
                ready = 9 if ready == 0 else 27
            else:
                ops.append((text,cost,pixel,ready))
    else:
        ops = [(*op,0) for op in ops]
    # Body OUTs launch the next byte at8/26. Background reads the previous
    # completed latch at7/25; foreground discards it. Two byte starts per cell.
    events = {t:f'out VIDEO,r{BANK[i]}' for i,t in enumerate(OUTS[1:7],1)}
    events.update({8:'out _SFR_IO_ADDR(SPDR),r1',26:'out _SFR_IO_ADDR(SPDR),r1'})
    if not fg:
        events.update({7:'in r24,_SFR_IO_ADDR(SPDR)',25:'in r24,_SFR_IO_ADDR(SPDR)'})
    clock = 4 if fg else 3
    limit = 38 if fg else 40
    index = 0
    while clock < limit:
        if clock in events:
            out.append(events[clock]);clock += 1;continue
        end = min((t for t in events if t > clock),default=limit)
        if index < len(ops):
            text,cost,pixel,ready = ops[index]
            # The first/second raw byte is only available after7/25, and
            # the first byte's high nibble must be staged before25 replaces it.
            available = clock >= ready
            if clock+cost <= end and available and (pixel is None or clock > OUTS[pixel]):
                out.append(text);clock += cost;index += 1
                continue
        out.append('nop');clock += 1
    assert index == len(ops), ('Direct row work does not fit',cell,fg,ops[index:])


def generate():
    old = packed_generate()
    pre = old[:old.index('.section .text.spy_packed_prefix')]
    pre = pre.replace('spy_packed_hsync','spy_direct_hsync')
    out = [pre,'.section .text.spy_direct_prefix,"ax",@progbits',
           '.global spy_direct_prefix','spy_direct_prefix:']
    wait(out,25)
    out += [*[f'lds r{4+i},spy_direct_mask+{i}' for i in range(4)],
            'lds r29,spy_packed_palrow','sbrs r4,0','rjmp .Ldirect_first_bg',
            'out _SFR_IO_ADDR(SPDR),r1']
    for i in (0,2):
        out += ['ld r28,X+',f'ld r{8+i},Y',f'ldd r{9+i},Y+1']
    wait(out,3)
    out += ['out _SFR_IO_ADDR(SPDR),r1']
    for i in (4,6):
        out += ['ld r28,X+',f'ld r{8+i},Y',f'ldd r{9+i},Y+1']
    wait(out,3)
    out += ['rjmp .Ldirect_first_done','.Ldirect_first_bg:']
    for i in (0,4):
        if i:
            out += ['nop']
        out += ['out _SFR_IO_ADDR(SPDR),r1','in r25,_SFR_IO_ADDR(SPDR)',
            'mov r28,r25','andi r28,15',f'ld r{8+i},Y',f'ldd r{9+i},Y+1',
            'mov r28,r25','swap r28','andi r28,15',f'ld r{10+i},Y',f'ldd r{11+i},Y+1']
    out += ['adiw r26,4','.Ldirect_first_done:','ret',
        '.section .text.spy_direct_draw_line,"ax",@progbits',
        '.global spy_direct_draw_line','spy_direct_draw_line:','rjmp .Ldirect_cell_0']
    for cell in range(32):
        out += [f'.Ldirect_cell_{cell}:','out VIDEO,r8']
        if cell < 31:
            future = cell+1
            out += [f'sbrc r{4+future//8},{future % 8}',f'rjmp .Ldirect_fg_{cell}']
            body(out,cell,False)
            out += [f'.Ldirect_tail_{cell}:','out VIDEO,r15','ld r14,Y','ldd r15,Y+1','nop']
        else:
            clock = 1
            for i in range(1,8):
                wait(out,OUTS[i]-clock);out.append(f'out VIDEO,r{8+i}');clock=OUTS[i]+1
            wait(out,5)
            out += ['out VIDEO,r2','ret']
    for cell in range(31):
        out += [f'.Ldirect_fg_{cell}:']
        body(out,cell,True)
        out += [f'rjmp .Ldirect_tail_{cell}']
    return '\n'.join(out)+'\n'


if __name__ == '__main__':
    write_if_changed(ROOT/'data/sparse/direct-scanline.inc',generate())
