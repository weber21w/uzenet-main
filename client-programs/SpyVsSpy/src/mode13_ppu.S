/* Source-buffer reads for the banked $930C PPU producer. Its ZP/page4/page7
 * buffers may be newer than the canonical SPI snapshot during source work.
 * Only those three hot ranges redirect; all cold RAM/ROM/video keeps SPI.
 * Kernel ReadU8 ABI: r24=bank,r23:r22=address -> byte r24,r25=0, others kept.
 */
#include "state_access.h"
#include "storage_config.h"
#if !SPY_BANKED_STATE
#error Banked PPU reads require the 416-byte hot working set
#endif
.section .text.spy_banked_source_read,"ax",@progbits
.global spy_banked_source_read,__wrap_SpiRamReadU8
spy_banked_source_read:
__wrap_SpiRamReadU8:
    lds r25,spy_m13_state_valid
    tst r25
    breq .Lbanked_external
    cpi r24,hh8(SPY_SPI_STATE)
    brne .Lbanked_external
    tst r23
    breq .Lbanked_zp
    cpi r23,4
    breq .Lbanked_page4
    cpi r23,7
    brne .Lbanked_external
    cpi r22,0xa0
    brlo .Lbanked_external
    cpi r22,0xb0
    brsh .Lbanked_external
    push r26
    push r27
    ldi r26,lo8(SPY_STATE_PAGE7-0xa0)
    ldi r27,hi8(SPY_STATE_PAGE7-0xa0)
    rjmp .Lbanked_hot
.Lbanked_page4:
    cpi r22,64
    brsh .Lbanked_external
    push r26
    push r27
    ldi r26,lo8(SPY_STATE_PAGE4)
    ldi r27,hi8(SPY_STATE_PAGE4)
    rjmp .Lbanked_hot
.Lbanked_zp:
    push r26
    push r27
    ldi r26,lo8(SPY_STATE_ZP)
    ldi r27,hi8(SPY_STATE_ZP)
.Lbanked_hot:
    add r26,r22
    adc r27,r1
    ld r24,X
    pop r27
    pop r26
    clr r25
    ret
.Lbanked_external:
    jmp __real_SpiRamReadU8
