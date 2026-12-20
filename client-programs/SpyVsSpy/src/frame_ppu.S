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
    brne .Lbanked_valid
    rjmp .Lbanked_external
.Lbanked_valid:
#ifdef SPY_RAM13
    sbrs r24,0
    rjmp .Lbanked_external
#ifdef SPY_OAM_PINGPONG
    cpi r23,2
    breq .Loam_read
    cpi r23,3
    brne .Lnot_oam_read
.Loam_read:
    jmp spy_oam_read_u8
.Lnot_oam_read:
#endif
    cpi r23,5
    brne .Lnot_room_index
    cpi r22,0x7e
    brne .Lbanked_external
    lds r25,spy_room_index_valid
    tst r25
    brne .Lroom_index_hit
    call __real_SpiRamReadU8
    sts spy_room_index_value,r24
    ldi r25,1
    sts spy_room_index_valid,r25
    clr r25
    ret
.Lroom_index_hit:
    lds r24,spy_room_index_value
    clr r25
    ret
.Lnot_room_index:
#endif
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
    cpi r22,0xc0
    brsh .Lbanked_external
    push r26
    push r27
    ldi r26,lo8(SPY_STATE_PAGE7-0xa0)
    ldi r27,hi8(SPY_STATE_PAGE7-0xa0)
    rjmp .Lbanked_hot
.Lbanked_page4:
    cpi r22,128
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
