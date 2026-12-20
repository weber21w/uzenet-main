"""Add palette-band handoff to the direct row without moving pixel writes.

Copy the next band's first eight page selectors after all last-cell RGB is
ready. The porch completes the other eight after next row's first conversion.
"""
from generate_direct_scanline import generate as row_generate
from generate_packed_scanline import wait
from generate_repeat_scanline import OUTS
from rom import ROOT,write_if_changed


def generate():
    code = row_generate()
    old = '.Ldirect_tail_30:\nout VIDEO,r15\nld r14,Y\nldd r15,Y+1\nnop\n'
    assert code.count(old) == 1
    code = code.replace(old,old[:-4]+'ldi r26,lo8(spy_packed_palrow)\n')
    start = code.index('.Ldirect_cell_31:')
    end = code.index('.Ldirect_fg_0:',start)
    out = ['.Ldirect_cell_31:','out VIDEO,r8','dec r20','brne .Ldirect_palette_keep',
           'ldi r27,hi8(spy_packed_palrow)']
    ops = [('ld r24,Z+',2),('st X+,r24',2)]*8
    events = {t:f'out VIDEO,r{8+i}' for i,t in enumerate(OUTS[1:],1)}
    clock = 4
    index = 0
    while clock < 46:
        if clock in events:
            out.append(events[clock]);clock += 1;continue
        boundary = min((t for t in events if t > clock),default=46)
        if index < len(ops) and clock+ops[index][1] <= boundary:
            text,cost = ops[index];out.append(text);clock += cost;index += 1
        else:
            out.append('nop');clock += 1
    assert index == len(ops)
    out += ['out VIDEO,r2','ret','.Ldirect_palette_keep:']
    clock = 4
    for i in range(1,8):
        wait(out,OUTS[i]-clock);out += [f'out VIDEO,r{8+i}'];clock = OUTS[i]+1
    wait(out,5)
    out += ['out VIDEO,r2','ret']
    return code[:start]+'\n'.join(out)+'\n'+code[end:]


if __name__ == '__main__':
    write_if_changed(ROOT/'data/sparse/direct-field-scanline.inc',generate())
