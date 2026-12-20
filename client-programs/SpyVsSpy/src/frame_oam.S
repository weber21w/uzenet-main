/* Native $9085 publication by backing-page exchange. No OAM byte is dropped.
 * Source reads still see exact published data and staging data with hidden Y.
 * Whole record writes cover the staging prefix. A changing prefix copies only
 * the exposed tail; constant-size moving frames need no publication SPI copy.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "state_access.h"
.section .bss
.global spy_oam_swap,spy_oam_stage_virtual,spy_oam_stage_prefix
spy_oam_swap: .skip 1
spy_oam_stage_virtual: .skip 1
spy_oam_stage_prefix: .skip 1
.Lfront_extent: .skip 1
.global spy_oam_front_extent
.set spy_oam_front_extent,.Lfront_extent
.Lback_extent: .skip 1

.section .text.spy_oam_read_u8,"ax",@progbits
.global spy_oam_read_u8
/* SDK scalar read ABI, logical page 2 or 3, bank already validated. */
spy_oam_read_u8:
    push r23
    cpi r23,2
    breq .Lread_physical
    lds r25,spy_oam_stage_virtual
    tst r25
    breq .Lread_physical
    mov r24,r22
    lsr r24
    lsr r24
    lds r25,spy_oam_stage_prefix
    cp r24,r25
    brlo .Lread_physical
    mov r24,r22
    andi r24,3
    brne .Lread_front
    ldi r24,0xf0
    clr r25
    pop r23
    ret
.Lread_front:
    ldi r23,2
.Lread_physical:
    lds r25,spy_oam_swap
    eor r23,r25
    ldi r24,1
    call __real_SpiRamReadU8
    pop r23
    ret

.section .text.spy_oam_stage_write,"ax",@progbits
.global spy_oam_stage_write
/* Complete records at logical page 3. Same burst ABI as SpiRamWriteFrom.
 * Known callers supply a positive multiple of four, within this one page. */
spy_oam_stage_write:
    lds r25,spy_oam_stage_virtual
    tst r25
    breq .Lstage_physical
    mov r24,r22
    lsr r24
    lsr r24
    lds r25,spy_oam_stage_prefix
    cp r25,r24
    brsh .Lprefix_contiguous
    call .Lmaterialize
    rjmp .Lstage_physical
.Lprefix_contiguous:
    tst r19
    brne .Lprefix_full
    mov r24,r22
    add r24,r18
    brcc .Lprefix_end
.Lprefix_full:
    ldi r25,64
    rjmp .Lprefix_store
.Lprefix_end:
    lsr r24
    lsr r24
    cp r25,r24
    brsh .Lstage_physical
    mov r25,r24
.Lprefix_store:
    sts spy_oam_stage_prefix,r25
.Lstage_physical:
    push r23
    lds r25,spy_oam_swap
    eor r23,r25
    ldi r24,1
    call __real_SpiRamWriteFrom
    pop r23
    ret

.section .text.spy_oam_write_u8,"ax",@progbits
.global spy_oam_write_u8
/* Unknown byte stores to either page preserve the other logical view first. */
spy_oam_write_u8:
    call .Lmaterialize
    cpi r23,2
    brne .Lstore_byte
    ldi r25,64
    sts .Lfront_extent,r25
.Lstore_byte:
    push r23
    lds r25,spy_oam_swap
    eor r23,r25
    call __real_SpiRamWriteU8
    pop r23
    ret

.section .text.spy_oam_write_from,"ax",@progbits
.global spy_oam_write_from
/* Rare arbitrary overlapping burst (restore/debug), SDK ABI including bank
 * wrap. Known sprite records use spy_oam_stage_write without this fallback. */
spy_oam_write_from:
    .irp n,16,17,20,21,22,23,24,30,31
    push r\n
    .endr
    movw r16,r18
    movw r30,r20
.Lbulk_byte:
    ld r20,Z+
    call __wrap_SpiRamWriteU8
    subi r22,255
    sbci r23,255
    brcs .Lbulk_count
    ldi r25,1
    eor r24,r25
.Lbulk_count:
    subi r16,1
    sbci r17,0
    brne .Lbulk_byte
    clr r18
    clr r19
    .irp n,31,30,24,23,22,21,20,17,16
    pop r\n
    .endr
    ret

.section .text.spy_oam_materialize,"ax",@progbits
/* Keep SDK input registers and callee-saved registers intact. */
.Lmaterialize:
    lds r25,spy_oam_stage_virtual
    tst r25
    breq .Lmaterialized
    .irp n,12,16,17,18,19,20,21,22,23,24,26,27,28,29
    push r\n
    .endr
    lds r16,spy_oam_stage_prefix
    ldi r17,64
    sub r17,r16
    lsl r16
    lsl r16
    rcall .Lcopy_tail
    sts spy_oam_stage_virtual,r1
    .irp n,29,28,27,26,24,23,22,21,20,19,18,17,16,12
    pop r\n
    .endr
.Lmaterialized:
    ret

.section .text.spy_oam_swap_publish,"ax",@progbits
.global spy_oam_swap_publish
spy_oam_swap_publish:
    lds r18,spy_oam_stage_virtual
    tst r18
    breq .Lflat_publish
    lds r13,spy_oam_stage_prefix
    lds r17,.Lfront_extent
    lds r18,.Lback_extent
    cp r17,r18
    brsh .Lextent_ready
    mov r17,r18
.Lextent_ready:
    cp r17,r13
    brlo .Lswap_pages
    sub r17,r13
    mov r16,r13
    lsl r16
    lsl r16
    rcall .Lcopy_tail
    rjmp .Lswap_pages
.Lflat_publish:
    ldi r18,64
    mov r13,r18
.Lswap_pages:
    lds r18,.Lfront_extent
    sts .Lback_extent,r18
    sts .Lfront_extent,r13
    ldi r18,1
    sts spy_oam_stage_virtual,r18
    lds r19,spy_oam_swap
    eor r19,r18
    sts spy_oam_swap,r19
    sts spy_oam_stage_prefix,r1
    ZSET 0x7b,r1
    clr r24
    ret

.section .text.spy_oam_copy_tail,"ax",@progbits
/* r16=byte offset, r17=record count; clobbers r12/high scratch/Y.
 * Copy source front to staging, replacing each Y with the original $F0. */
.Lcopy_tail:
    tst r17
    brne .Ltail_allocate
    ret
.Ltail_allocate:
    ldi r18,32
.Ltail_push:
    push r1
    dec r18
    brne .Ltail_push
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    adiw r28,1
.Ltail_chunk:
    ldi r18,8
    cp r17,r18
    brsh .Ltail_count
    mov r18,r17
.Ltail_count:
    mov r12,r18
    lsl r18
    lsl r18
    clr r19
    ldi r24,1
    mov r22,r16
    lds r23,spy_oam_swap
    ldi r25,2
    eor r23,r25
    movw r20,r28
    call SpiRamReadInto
    movw r26,r28
    mov r18,r12
    ldi r20,0xf0
.Ltail_hide:
    st X,r20
    adiw r26,4
    dec r18
    brne .Ltail_hide
    mov r18,r12
    lsl r18
    lsl r18
    clr r19
    ldi r24,1
    mov r22,r16
    lds r23,spy_oam_swap
    ldi r25,3
    eor r23,r25
    movw r20,r28
    call __real_SpiRamWriteFrom
    sub r17,r12
    mov r18,r12
    lsl r18
    lsl r18
    add r16,r18
    tst r17
    brne .Ltail_chunk
    ldi r18,32
.Ltail_pop:
    pop r0
    dec r18
    brne .Ltail_pop
.Ltail_return:
    ret
