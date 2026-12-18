/* Original $8066..$80A5 and $92FE..$930B, native AVR assembly.
 * apply/dma: r25:r24=source RAM base; r24=status. Preserve r2-r17/Y, r1=0.
 * interrupt: no arguments; preserves all GPRs and SREG, even a nonzero r1;
 * writes status to caller-owned SPY_NMI_STATUS. CALL/RET, not an AVR ISR.
 * Device hooks have the direct_audio.S ABI. PPUSTATUS values here are
 * discarded by the original; their write-latch reset remains necessary.
 * Errors stop at the failing device boundary; prior effects are retained.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "resident_state.h"
#include "nmi.h"
.macro CHECK
    tst r24
    breq .Lnmi_ok\@
    ret
.Lnmi_ok\@:
.endm
.macro WRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_action_io_write
    mov r24,r25
    CHECK
.endm
.macro STATUS_READ
    ldi r22,2
    ldi r23,0x20
    call spy_action_io_read
    mov r24,r25
    CHECK
.endm
SPUBLIC spy_nmi_apply_8066,.Lnmi_apply
SPUBLIC spy_nmi_dma_92fe,.Lnmi_dma
.section .text.spy_nmi_body,"ax",@progbits
.Lnmi_apply:
    ZGET r20,0
    andi r20,0x7f
    WRITE 0x2000
    ZSET 0,r20
    ZSET 0x87,r1
    call .Lnmi_dma
    CHECK
    STATUS_READ
    clr r20
    WRITE 0x2005
    WRITE 0x2005
    ZGET r18,0x87
    tst r18
    brne .Lnmi_counter
    ZGET r20,1
    WRITE 0x2001
.Lnmi_counter:
    ZGET r18,0x0c
    inc r18
    ZSET 0x0c,r18
    SCALL spy_audio_tick_cd06
    CHECK
    STATUS_READ
    ZGET r20,0
    ori r20,0x80
    ZSET 0,r20
    WRITE 0x2000
    clr r24
    ret
.Lnmi_dma:
    clr r20
    WRITE 0x2003
    ldi r20,2
    WRITE 0x4014
    SCALL spy_ppu_tick_930c
    /* PPU returns the selected request bit, not an error status. */
    clr r24
    ret

.section .text.spy_nmi_interrupt_8066,"ax",@progbits
.global spy_nmi_interrupt_8066
spy_nmi_interrupt_8066:
    push r0
    in r0,_SFR_IO_ADDR(SREG)
    push r0
    push r1
    clr r1
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    push r\reg
    .endr
    ldi r24,lo8(SPY_RESIDENT_STATE_BASE)
    ldi r25,hi8(SPY_RESIDENT_STATE_BASE)
    call spy_nmi_apply_8066
    sts SPY_NMI_STATUS,r24
    .irp reg,31,30,29,28,27,26,25,24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    pop r1
    pop r0
    out _SFR_IO_ADDR(SREG),r0
    pop r0
    ret
