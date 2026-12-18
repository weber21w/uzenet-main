"""Add bounded SPI reception to the verified repeat-cell pixel schedule.

The pending READ feeds Z, with remaining capacity in r21 and byte temp r20.
Each repeated cell receives at clocks14/32 when capacity remains; its second
store follows pixel7. Carry transports that store decision across RET/OUT.
No row publication/packet parsing is supplied by this bounded block receiver.
"""
from generate_repeat_scanline import generate as original
from generate_packed_scanline import wait
from rom import ROOT,write_if_changed


def generate():
    code=original();start=code.index('.Lrepeat_keep_middle:');end=code.index('.Lrepeat_keep_0:',start)
    out=['.Lrepeat_keep_middle:','tst r21','nop','out VIDEO,r10','breq .Lrx_no_first',
         'in r20,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r1','nop','out VIDEO,r11',
         'st Z+,r20','dec r21','nop','rjmp .Lrx_pixel4','.Lrx_no_first:']
    wait(out,2);out+=['out VIDEO,r11'];wait(out,6)
    out+=['.Lrx_pixel4:','out VIDEO,r12','tst r21','breq .Lrx_no_second','dec r21','sec','nop',
          'out VIDEO,r13','nop','in r20,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r1','nop',
          'out VIDEO,r14','ret','.Lrx_no_second:','clc','nop','out VIDEO,r13']
    wait(out,4);out+=['out VIDEO,r14','ret']
    code=code[:start]+'\n'.join(out)+'\n'+code[end:]
    for cell in range(31):
        old=f'out VIDEO,r15\nrjmp .\nnop\nrjmp .Lrepeat_cell_{cell+1}\n'
        new=f'''out VIDEO,r15
brcc .Lrx_no_store_{cell}
st Z+,r20
rjmp .Lrepeat_cell_{cell+1}
.Lrx_no_store_{cell}:
nop
rjmp .Lrepeat_cell_{cell+1}
'''
        assert code.count(old)==1,(cell,'Repeat tail changed')
        code=code.replace(old,new)
    return code


if __name__=='__main__':write_if_changed(ROOT/'data/sparse/repeat-rx-scanline.inc',generate())
