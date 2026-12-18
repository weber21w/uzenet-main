/* Read one encoded retained row for the existing native MUX producers.
 * Same composition ABI: workspace r25:r24, ctrl r22,mask r20,Y r18.
 * Return status r24=0/1, packet length r22. Preserve r2-r17/Y/r1=0.
 * Each call validates retained header/version/controls and row metadata.
 * Encoded mask/length geometry is validated by the following direct_split.
 * No SPI/source writes. Require a stable completed retained image, palette,
 * canonical source OAM and controls, owned SPI and blanked scratch.
 */
#include "sparse_config.h"
#include "sparse_retained.h"
.section .text.spy_sparse_retained_packet,"ax",@progbits
.global spy_sparse_retained_packet
spy_sparse_retained_packet:
    cpi r18,240
    brlo .Lpacket_argument
    ldi r24,1
    clr r22
    ret
.Lpacket_argument:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    ldi r22,lo8(SPY_RETAIN_BASE)
    ldi r23,hi8(SPY_RETAIN_BASE)
    ldi r24,hh8(SPY_RETAIN_BASE)
    movw r20,r14
    ldi r18,11
    clr r19
    call SpiRamReadInto
    movw r30,r14
    ld r18,Z+
    cpi r18,'S'
    SPARSE_FAR_NE .Lpacket_bad
    ld r18,Z+
    cpi r18,'R'
    SPARSE_FAR_NE .Lpacket_bad
    ld r18,Z+
    cpi r18,'T'
    SPARSE_FAR_NE .Lpacket_bad
    ld r18,Z+
    cpi r18,'P'
    SPARSE_FAR_NE .Lpacket_bad
    ld r18,Z+
    cpi r18,1
    SPARSE_FAR_NE .Lpacket_bad
    ld r18,Z+
    cp r18,r3
    SPARSE_FAR_NE .Lpacket_bad
    ld r18,Z
    cp r18,r4
    SPARSE_FAR_NE .Lpacket_bad
    adiw r30,2
    ld r18,Z
    cpi r18,240
    SPARSE_FAR_NE .Lpacket_bad
    adiw r30,2
    ld r18,Z
    cpi r18,128
    SPARSE_FAR_NE .Lpacket_bad
    rcall .Lpacket_address
    subi r22,lo8(-SPY_RETAIN_SELECTOR)
    sbci r23,hi8(-SPY_RETAIN_SELECTOR)
    sbci r24,hh8(-SPY_RETAIN_SELECTOR)
    SPARSE_PTR r20,r21,256
    ldi r18,18
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,256
    ldi r19,16
.Lpacket_selector:
    ld r18,Z+
    cpi r18,4
    brsh .Lpacket_bad
    dec r19
    brne .Lpacket_selector
    ld r18,Z+
    cpi r18,9
    brsh .Lpacket_bad
    SPARSE_PTR r26,r27,277
    st X,r18
    ld r16,Z
    cpi r16,68
    brlo .Lpacket_bad
    cpi r16,101
    brsh .Lpacket_bad
    sbrc r16,0
    rjmp .Lpacket_bad
    rcall .Lpacket_address
    movw r20,r14
    mov r18,r16
    clr r19
    call SpiRamReadInto
    mov r22,r16
    clr r24
    SPARSE_LEAVE
.Lpacket_bad:
    ldi r24,1
    clr r22
    SPARSE_LEAVE
.Lpacket_address:
    mov r23,r2
    clr r22
    lsr r23
    ror r22
    clr r24
    subi r22,lo8(-(SPY_RETAIN_SLOTS))
    sbci r23,hi8(-(SPY_RETAIN_SLOTS))
    sbci r24,hh8(-(SPY_RETAIN_SLOTS))
    ret
.section .text.spy_mux_retained_background_row,"ax",@progbits
.global spy_mux_retained_background_row
spy_mux_retained_background_row:
    push r24
    push r25
    call spy_sparse_retained_packet
    pop r25
    pop r18
    tst r24
    breq .Lpacket_background_ok
    ret
.Lpacket_background_ok:
    mov r24,r18
    jmp spy_direct_split
