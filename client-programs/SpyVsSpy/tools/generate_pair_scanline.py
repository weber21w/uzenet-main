#!/usr/bin/env python3
"""Generate a common SRAM pair-index pixel path, retaining the measured pitch.

All geometry remains provisional. SPI expansion/scanout overlap is not added
by this generator. The same four composite palette pages remain necessary.
"""
from generate_sparse_scanline import WIDTHS
from rom import ROOT, write_if_changed


def generate():
    out=['/* Generated AVR code, not artwork. */',
         '.section .text.spy_pair_draw_line,"ax",@progbits', '.global spy_pair_draw_line',
         'spy_pair_draw_line:', 'push r28', 'push r29', 'movw r26,r24',
         'lds r29,spy_pair_palrow', 'ld r28,X+', 'ld r20,Y', *(['nop']*18)]
    for x in range(0,256,2):
        out += ['out VIDEO,r20', 'ldd r21,Y+1']
        # Fetch the new page after the old page's last color is retained in
        # r21. X/Y/Z increments and these loads do not disturb receiver carry.
        page=(x+2<256 and (x+2)%16==0)
        if page:out += [f'lds r29,spy_pair_palrow+{(x+2)//16}']
        out += ['nop']*(WIDTHS[x%8]-3-2*page)
        out += ['out VIDEO,r21']
        if x+2<256:
            out += ['ld r28,X+', 'ld r20,Y']
            out += ['nop']*(WIDTHS[(x+1)%8]-5)
        else:out += ['nop']*(WIDTHS[(x+1)%8]-1)
    out += ['out VIDEO,r2', 'pop r29', 'pop r28', 'ret']
    return '\n'.join(out)+'\n'


if __name__=='__main__':
    write_if_changed(ROOT/'data/sparse/pair-scanline.inc',generate())
