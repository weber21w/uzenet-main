"""Publish a completed receive and peek in the last repeat/SPI pixel cell.

Both READY and underrun paths preserve every pixel clock, receive pointer and
mask. r25 caches READY at draw entry; r21/Z own the live receive state. Publish
requires BUSY=1 and r21=0, after prior deferred stores. Active framing is absent.
"""
from generate_repeat_rx_scanline import generate as original
from generate_packed_scanline import wait
from rom import ROOT, write_if_changed


def generate():
    code = original()
    # Prefix arming owns the former27 lookahead clocks. The first-cell branch
    # remains two clocks; together with the new porch the beam does not move.
    lead = code.index('.Lrepeat_first_cell:')
    first = code.index('.Lrepeat_cell_0:',lead)
    code = code[:lead]+'.Lrepeat_first_cell:\n'+code[first:]
    start = code.index('.Lrepeat_cell_31:')
    end = code.index('.Lrepeat_fg_0:',start)
    out = ['.Lrepeat_cell_31:','out VIDEO,r8','tst r21','brne .Lqueue_pixel_pending',
           'lds r24,spy_row_queue_state+SPY_ROW_QUEUE_BUSY','cpi r24,1','out VIDEO,r9',
           'brne .Lqueue_pixel_idle','lds r24,spy_row_queue_state+SPY_ROW_QUEUE_TAIL',
           'inc r24','cpi r24,SPY_ROW_QUEUE_SLOTS','out VIDEO,r10',
           'brlo .Lqueue_pixel_tail','clr r24','.Lqueue_pixel_tail:',
           'sts spy_row_queue_state+SPY_ROW_QUEUE_TAIL,r24','out VIDEO,r11',
           'sts spy_row_queue_state+SPY_ROW_QUEUE_BUSY,r1','inc r25',
           'sts spy_row_queue_state+SPY_ROW_QUEUE_READY,r25','nop','out VIDEO,r12',
           'rjmp .Lqueue_pixel_peek','.Lqueue_pixel_pending:']
    # Pending enters at clock4, idle/fault at9; both join after pixel4 at27.
    wait(out,2);out += ['out VIDEO,r9'];wait(out,5);out += ['out VIDEO,r10']
    wait(out,4);out += ['out VIDEO,r11'];wait(out,6);out += ['out VIDEO,r12','rjmp .Lqueue_pixel_peek',
        '.Lqueue_pixel_idle:']
    wait(out,3);out += ['out VIDEO,r10'];wait(out,4);out += ['out VIDEO,r11']
    wait(out,6);out += ['out VIDEO,r12','rjmp .Lqueue_pixel_peek','.Lqueue_pixel_peek:',
        'lds r24,spy_row_queue_state+SPY_ROW_QUEUE_READY','tst r24','out VIDEO,r13',
        'breq .Lqueue_pixel_underrun','lds r24,spy_row_queue_state+SPY_ROW_QUEUE_HEAD',
        'mov r0,r24','out VIDEO,r14','lsr r24','ldi r22,0','ror r22','mov r23,r24',
        'out VIDEO,r15','subi r22,lo8(-(spy_packed_rows))','sbci r23,hi8(-(spy_packed_rows))',
        'rjmp .Lqueue_pixel_peek_done','.Lqueue_pixel_underrun:',
        'lds r24,spy_row_queue_state+SPY_ROW_QUEUE_DISPLAY','out VIDEO,r14',
        'ldi r20,SPY_ROW_QUEUE_NONE','mov r0,r20','lsr r24','ldi r22,0','out VIDEO,r15',
        'ror r22','mov r23,r24','subi r22,lo8(-(spy_packed_rows))','sbci r23,hi8(-(spy_packed_rows))',
        '.Lqueue_pixel_peek_done:','nop','out VIDEO,r2','ret']
    return code[:start]+'\n'.join(out)+'\n'+code[end:]


if __name__ == '__main__':
    write_if_changed(ROOT/'data/sparse/queue-scanline.inc',generate())
