/* Original $9085/$909A publication with the entire source RAM resident.
 * Drop-in service-7 wrapper instead of oam_publish.S. Copy all $0300 bytes
 * to $0200 before clearing $7B and hiding staged sprite Y bytes, retaining
 * original ordering. Input/polling remains the existing source callback.
 * No SPI/OAM mirror is secretly authoritative in this variant.
 * r25:r24=source RAM base; r24=status; preserve r2-r17/Y and zero r1.
 */
#include "source_abi.h"
#include "resident_state.h"
#if SPY_BANKED_STATE
#error "Resident OAM publication requires flat source RAM"
#endif
.section .progmem.spy_resident_oam,"a",@progbits
.Ltarget:
    .incbin "../data/graphics-service-pointers.bin",14,2
SPUBLIC spy_oam_publish_9085,.Lpublish
.section .text.spy_gfx_fast_8f37,"ax",@progbits
.global spy_gfx_fast_8f37,__wrap_spy_gfx_service_8f37
spy_gfx_fast_8f37:
__wrap_spy_gfx_service_8f37:
    cpi r22,7
    breq .Lservice7
#if SPY_WRAP_GFX
    jmp __real_spy_gfx_service_8f37
#else
    jmp spy_gfx_service_8f37
#endif
.Lservice7:
    SENTER
    ldi r18,7
    ZSET 0x7a,r18
    ldi r18,14
    ZSET 0x60,r18
    ldi r30,lo8(.Ltarget)
    ldi r31,hi8(.Ltarget)
    lpm r18,Z+
    ZSET 0x5e,r18
    lpm r18,Z
    ZSET 0x5f,r18
    call .Lpublish
    call spy_gfx_sample
    ZSET 9,r24
    ZSET 10,r22
    ZSET 11,r20
    clr r24
    SLEAVE
.section .text.spy_resident_oam,"ax",@progbits
.Lpublish:
    movw r26,r14
    subi r27,hi8(-0x300)
    movw r30,r14
    subi r31,hi8(-0x200)
    ldi r18,64
.Lcopy:
    .rept 4
    ld r19,X+
    st Z+,r19
    .endr
    dec r18
    brne .Lcopy
    ZSET 0x7b,r1
    movw r26,r14
    subi r27,hi8(-0x300)
    ldi r18,16
    ldi r19,0xf0
.Lhide:
    .rept 4
    st X,r19
    adiw r26,4
    .endr
    dec r18
    brne .Lhide
    clr r24
    ret
