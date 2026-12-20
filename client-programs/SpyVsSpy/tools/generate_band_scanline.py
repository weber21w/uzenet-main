"""Use packed foreground band bytes without changing direct BG pixel timing.

X starts at a metadata row {FG pointer LE, mask LE32}. Only foreground cells
advance the FG pointer. Source masks preserve all original cell color modes.
"""
from generate_direct_scanline import generate as direct_generate
from rom import ROOT,write_if_changed


def generate():
    code = direct_generate()
    old = 'rjmp .\n'*12+'nop\n'+''.join(f'lds r{4+i},spy_direct_mask+{i}\n' for i in range(4))
    new = 'rjmp .\n'*10+'ld r24,X+\nld r25,X+\n'+''.join(f'ld r{4+i},X+\n' for i in range(4))+'movw r26,r24\n'
    # 25 idle clocks +8 mask clocks =20 idle +12 loads +1 pointer move.
    assert code.count(old) == 1
    code = code.replace(old,new)
    assert code.count('adiw r26,4\n') == 32
    code = code.replace('adiw r26,4\n','nop\nnop\n')
    return code.replace('spy_direct_hsync','spy_band_hsync').replace('spy_direct_prefix','spy_band_prefix').replace(
        'spy_direct_draw_line','spy_band_draw_line').replace('.Ldirect_', '.Lband_')


if __name__ == '__main__':
    write_if_changed(ROOT/'data/sparse/band-scanline.inc',generate())
