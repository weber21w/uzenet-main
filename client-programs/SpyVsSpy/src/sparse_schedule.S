/* Load validated scanout metadata from an immutable published SPRS field.
 * r25:r24=246-byte destination; r22=field0/1. Return r24=status0/1/2,
 * r23:r22=payload bytes on success, zero on error. Preserves r2-r17/Y/r1=0.
 * status1=bad metadata, status2=invalid field argument. Errors leave the
 * destination unchanged. Caller owns SPI and keeps the field stable across
 * validation and copy passes. Pixel payload masks/data are not checked here.
 * No source, external-memory or program-flash writes. Uses64 stack bytes.
 */
#include <avr/io.h>
#include "sparse_config.h"
#include "sparse_frame.h"
#include "sparse_schedule.h"
.macro SCHEDULE_FIELD offset
    movw r22,r6
    subi r22,lo8(-(\offset))
    sbci r23,hi8(-(\offset))
    ldi r24,1
.endm
.macro SCHEDULE_CHECK offset,value
    ldd r18,Y+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lschedule_bad
.endm
.macro SCHEDULE_COUNT
    rcall .Lschedule_word
    movw r22,r24
    sub r24,r8
    sbc r25,r9
    movw r8,r22
    subi r24,68
    lsr r24
.endm
.macro SCHEDULE_BITS factor,flush
    SCHEDULE_COUNT
    ldi r18,\factor
    mul r24,r18
    or r2,r0
    .if \flush
    st Z+,r2
    mov r2,r1
    .endif
    clr r1
.endm
.section .text.spy_sparse_schedule_load,"ax",@progbits
.global spy_sparse_schedule_load
spy_sparse_schedule_load:
    cpi r22,2
    brlo .Lschedule_argument_ok
    ldi r24,2
    clr r22
    clr r23
    ret
.Lschedule_argument_ok:
    SPARSE_ENTER
    ldi r18,lo8(SPY_SPARSE_FRAME0)
    mov r6,r18
    ldi r18,hi8(SPY_SPARSE_FRAME0)
    mov r7,r18
    tst r22
    breq .Lschedule_base_ready
    ldi r18,lo8(SPY_SPARSE_FRAME1)
    mov r6,r18
    ldi r18,hi8(SPY_SPARSE_FRAME1)
    mov r7,r18
.Lschedule_base_ready:
    .rept 64
    push r1
    .endr
    in r12,_SFR_IO_ADDR(SPL)
    in r13,_SFR_IO_ADDR(SPH)
    ldi r18,1
    add r12,r18
    adc r13,r1
    SCHEDULE_FIELD 0
    movw r20,r12
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r28,r12
    SCHEDULE_CHECK 0,'S'
    SCHEDULE_CHECK 1,'P'
    SCHEDULE_CHECK 2,'R'
    SCHEDULE_CHECK 3,'S'
    SCHEDULE_CHECK 4,1
    SCHEDULE_CHECK 7,0
    SCHEDULE_CHECK 8,240
    SCHEDULE_CHECK 9,0
    SCHEDULE_CHECK 12,64
    SCHEDULE_CHECK 13,0
    SCHEDULE_CHECK 14,lo8(SPY_SPARSE_FRAME_PIXELS)
    SCHEDULE_CHECK 15,hi8(SPY_SPARSE_FRAME_PIXELS)
    movw r26,r12
    adiw r26,48
    ldi r19,16
.Lschedule_reserved:
    ld r18,X+
    tst r18
    SPARSE_FAR_NE .Lschedule_bad
    dec r19
    brne .Lschedule_reserved
    ldd r10,Y+10
    ldd r11,Y+11
    ldi r18,lo8(240*68)
    ldi r19,hi8(240*68)
    cp r10,r18
    cpc r11,r19
    SPARSE_FAR_HS .Lschedule_check_upper
    rjmp .Lschedule_bad
.Lschedule_check_upper:
    ldi r18,lo8(SPY_SPARSE_MAX_PIXEL_BYTES+1)
    ldi r19,hi8(SPY_SPARSE_MAX_PIXEL_BYTES+1)
    cp r10,r18
    cpc r11,r19
    SPARSE_FAR_HS .Lschedule_bad
    SCHEDULE_FIELD SPY_SPARSE_FRAME_OFFSETS
    call spy_sparse_prefetch_begin
    .rept 12
    nop
    .endr
    rcall .Lschedule_word
    or r24,r25
    SPARSE_FAR_NE .Lschedule_bad
    .rept 3
    nop
    .endr
    clr r8
    clr r9
    ldi r17,240
.Lschedule_validate_row:
    rcall .Lschedule_word
    movw r4,r24
    sub r24,r8
    sbc r25,r9
    SPARSE_FAR_HS .Lschedule_delta_nonnegative
    rjmp .Lschedule_bad
.Lschedule_delta_nonnegative:
    tst r25
    SPARSE_FAR_NE .Lschedule_bad
    cpi r24,68
    brsh .Lschedule_delta_lower
    rjmp .Lschedule_bad
.Lschedule_delta_lower:
    cpi r24,101
    SPARSE_FAR_HS .Lschedule_bad
    sbrc r24,0
    rjmp .Lschedule_bad
    movw r8,r4
    dec r17
    brne .Lschedule_validate_row
    cp r8,r10
    cpc r9,r11
    SPARSE_FAR_NE .Lschedule_bad
    /* The destination is still untouched. All later reads use the same
     * immutable field. Pack eight five-bit values into five bytes at a time. */
    SCHEDULE_FIELD SPY_SPARSE_FRAME_OFFSETS
    call spy_sparse_prefetch_begin
    .rept 12
    nop
    .endr
    rcall .Lschedule_word
    clr r8
    clr r9
    movw r30,r14
    ldi r17,30
    .rept 5
    nop
    .endr
.Lschedule_pack_group:
    SCHEDULE_COUNT
    mov r2,r24
    nop
    nop
    SCHEDULE_BITS 32,1
    SCHEDULE_BITS 4,0
    SCHEDULE_BITS 128,1
    SCHEDULE_BITS 16,1
    SCHEDULE_BITS 2,0
    SCHEDULE_BITS 64,1
    SCHEDULE_BITS 8,1
    dec r17
    breq .Lschedule_packed
    rjmp .Lschedule_pack_group
.Lschedule_packed:
    movw r24,r30
    ldi r22,60
    call spy_sparse_prefetch_read
    sbi _SFR_IO_ADDR(PORTA),PA4
    subi r30,lo8(-60)
    sbci r31,hi8(-60)
    movw r28,r12
    adiw r28,16
    ldi r18,32
.Lschedule_copy_colors:
    ld r19,Y+
    st Z+,r19
    dec r18
    brne .Lschedule_copy_colors
    movw r28,r12
    ldd r18,Y+5
    st Z+,r18
    ldd r18,Y+6
    st Z+,r18
    st Z+,r10
    st Z,r11
    movw r22,r10
    clr r24
    rjmp .Lschedule_leave
.Lschedule_bad:
    sbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    clr r22
    clr r23
.Lschedule_leave:
    .rept 64
    pop r0
    .endr
    SPARSE_LEAVE

/* The call sites do metadata work between words. Only the two bytes inside
 * a word need explicit spacing; initial reads have their own startup wait. */
.Lschedule_word:
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    .rept 16
    nop
    .endr
    in r25,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    ret

/* r25:r24=validated cache; r22=Y0..239. Return r24=0, r22=raw length;
 * invalid Y returns2/0 before reading the cache; bad cached count returns1/0.
 * Preserves r2-r17/X/Y/r1=0; clobbers r0/r18-r25/Z/flags. */
.section .text.spy_sparse_schedule_length,"ax",@progbits
.global spy_sparse_schedule_length
spy_sparse_schedule_length:
    cpi r22,240
    brlo .Lschedule_y_ok
    ldi r24,2
    clr r22
    ret
.Lschedule_y_ok:
    ldi r18,5
    mul r22,r18
    movw r30,r0
    mov r20,r0
    andi r20,7
    clr r1
    .rept 3
    lsr r31
    ror r30
    .endr
    add r30,r24
    adc r31,r25
    ld r18,Z+
    ld r19,Z
    tst r20
    breq .Lschedule_extract
.Lschedule_shift:
    lsr r19
    ror r18
    dec r20
    brne .Lschedule_shift
.Lschedule_extract:
    andi r18,31
    cpi r18,17
    brlo .Lschedule_count_ok
    ldi r24,1
    clr r22
    ret
.Lschedule_count_ok:
    lsl r18
    subi r18,lo8(-68)
    mov r22,r18
    clr r24
    ret
