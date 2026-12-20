/* Original decoded CHR rows cached only in tiles absent from the live map.
 * Eight immutable32-byte rows occupy physical RAM slots52..59; admission uses
 * slots60..63. If the current picture uses any slot52+, use SPI directly.
 * This is an opportunistic cache, not a reduction of the64-tile capacity.
 */
#include "mode13_config.h"
#define WORK SPY_M13_ZP
.section .bss
.Lenabled: .skip 1
.Lcount: .skip 1
.Lnext: .skip 1
.Lkeys: .skip 16
.section .spy_m13_low,"ax",@progbits
.global spy_native_chr_begin,spy_native_chr_row
spy_native_chr_begin:
    sts .Lcount,r1
    sts .Lnext,r1
    sts .Lenabled,r1
    lds r18,spy_m13_count
    cpi r18,53
    brsh .Lbegin_done
    ldi r18,1
    sts .Lenabled,r18
.Lbegin_done:
    ret
/* r23:r22=original decoded CHR row SPI offset. Result WORK+296..299.
 * Preserve all low registers/Y, as the ordinary SPI read does. */
spy_native_chr_row:
    lds r18,.Lenabled
    tst r18
    brne .Lcache_active
    rjmp .Lfallback
.Lcache_active:
    push r16
    push r17
    push r28
    push r29
    mov r17,r22
    andi r17,31
    andi r22,224
    clr r16
    ldi r30,lo8(.Lkeys)
    ldi r31,hi8(.Lkeys)
.Lfind:
    lds r18,.Lcount
    cp r16,r18
    brsh .Lmiss
    ld r18,Z+
    ld r19,Z+
    cp r18,r22
    cpc r19,r23
    breq .Lhit
    inc r16
    rjmp .Lfind
.Lmiss:
    lds r16,.Lnext
    mov r18,r16
    inc r18
    andi r18,7
    sts .Lnext,r18
    lds r18,.Lcount
    cpi r18,8
    brsh .Lfull
    inc r18
    sts .Lcount,r18
.Lfull:
    ldi r30,lo8(.Lkeys)
    ldi r31,hi8(.Lkeys)
    mov r18,r16
    lsl r18
    add r30,r18
    adc r31,r1
    st Z+,r22
    st Z,r23
    rcall .Lpointer
    movw r20,r28
    ldi r18,32
    clr r19
    clr r24
    call SpiRamReadInto
    rjmp .Lcopy
.Lhit:
    rcall .Lpointer
.Lcopy:
    add r28,r17
    adc r29,r1
    ldi r26,lo8(WORK+296)
    ldi r27,hi8(WORK+296)
    .rept 4
    ld r18,Y+
    st X+,r18
    .endr
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lpointer:
    ldi r18,32
    mul r16,r18
    movw r28,r0
    clr r1
    subi r28,lo8(-(ram_tiles+52*32))
    sbci r29,hi8(-(ram_tiles+52*32))
    ret
.Lfallback:
    clr r24
    ldi r20,lo8(WORK+296)
    ldi r21,hi8(WORK+296)
    ldi r18,4
    clr r19
    jmp SpiRamReadInto
