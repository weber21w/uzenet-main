"""Reuse BL6 hardware initialization with application vectors and UART disabled."""
from pathlib import Path
import sys

source = Path('../kernel/uzeboxCore.s').read_text()
table = source.split('io_table:', 1)[1].split('; Interrupt vector table', 1)[0]
table = table.replace('(1 << IVSEL) ; Select Bootloader for IT vectors', '0 ; Application interrupt vectors')
Path(sys.argv[1]).write_text('''/* Derived from BL6 uzeboxCore.s, GPL-3.0-or-later. */
#include <avr/io.h>
#include "defines.h"
.section .vectors
    rjmp App_Init
    nop
.rept 12
    rjmp App_Bad_Interrupt
    nop
.endr
    rjmp TIMER1_COMPA_vect
    nop
.rept 17
    rjmp App_Bad_Interrupt
    nop
.endr
.section .text
App_Bad_Interrupt:
    reti
App_Init:
    clr r1
    out _SFR_IO_ADDR(SREG), r1
    wdr
    ldi ZL, lo8(io_table)
    ldi ZH, hi8(io_table)
    ldi XH, 0
    ldi YH, 0
1:
    lpm XL, Z+
    lpm r2, Z+
    lpm YL, Z+
    lpm r3, Z+
    st X, r2
    st Y, r3
    cpi ZL, lo8(io_table_end)
    brne 1b
2:
    ldi r24, 6
    sts sync_pulse, r24
    ldi XL, 0
    ldi XH, 1
    ldi r24, lo8(__bss_end - 0x100)
    ldi r25, hi8(__bss_end - 0x100)
    rcall ClearRAM
    jmp main
io_table:
''' + table)
