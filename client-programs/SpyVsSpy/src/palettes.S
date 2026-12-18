/* Original palette initialization/upload/fades and full clear, native AVR.
 * Public ABI: r25:r24=loaded source zero page; select $C539 also takes r22=A.
 * Return r24=0 or a data/graphics/timing callback error. Preserve r2-r17/Y,
 * keep r1=0. Source palette bytes remain unmasked in CPU RAM, as on the NES.
 * The original CMP/BMI tests use subtraction N, including unusual byte values.
 *
 * Required spy_palette_delay callback:
 * r22:r25:r24=24-bit original busy-loop cycles, r20=1 ($FE56) or 2 ($FEDC).
 * Advance source work/NMI time at this boundary, with coherent source state;
 * return r24=0/error, preserving r2-r17/Y. These delays alone do not account
 * for the work time of the enclosing routines or interruption within them.
 */
#include "ppu_config.h"
.macro GET reg,offset
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    ld \reg,X
.endm
.macro SET offset,reg
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    st X,\reg
.endm
.macro READ address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_data_read
.endm
.macro WRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_data_write
.endm
.macro ENTER
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
.endm
.macro LEAVE
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.endm
.macro PUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    ENTER
    call \target
    LEAVE
.endm
.macro JNE target
    breq .Lskip\@
    rjmp \target
.Lskip\@:
.endm

PUBLIC spy_palette_submit_c58e,.Lsubmit
PUBLIC spy_palette_clamp_fe9e,.Lclamp
PUBLIC spy_palette_darken_fe6e,.Ldarken
PUBLIC spy_palette_save_fef8,.Lsave
PUBLIC spy_palette_brighten_ff19,.Lbrighten
PUBLIC spy_palette_restore_ff3c,.Lrestore

.section .text.spy_palette_select_c539,"ax",@progbits
.global spy_palette_select_c539
spy_palette_select_c539:
    ENTER
    mov r18,r22
    lsl r18
    SET 0x0f,r18
    ldi r17,lo8(0xc345)
    call .Lselect_pointer
    tst r24
    brne .Lselect_return
    ldi r17,0x6a
    call .Lcopy
    tst r24
    brne .Lselect_return
    ldi r17,lo8(0xc34b)
    call .Lselect_pointer
    tst r24
    brne .Lselect_return
    ldi r17,0x5a
    call .Lcopy
    tst r24
    brne .Lselect_return
    call .Lsubmit
.Lselect_return:
    LEAVE
.Lselect_pointer:
    GET r18,0x0f
    mov r22,r17
    ldi r23,0xc3
    add r22,r18
    adc r23,r1
    call spy_data_read
    SET 0x0d,r24
    GET r18,0x0f
    inc r18                    /* source INX is eight-bit before indexing */
    mov r22,r17
    ldi r23,0xc3
    add r22,r18
    adc r23,r1
    call spy_data_read
    SET 0x0e,r24
    clr r24
    ret

.section .text.spy_palette_bg_c56e,"ax",@progbits
.global spy_palette_bg_c56e,spy_palette_sprites_c57e
spy_palette_bg_c56e:
    ENTER
    ldi r17,0x6a
    rjmp .Lcopy_public
spy_palette_sprites_c57e:
    ENTER
    ldi r17,0x5a
.Lcopy_public:
    call .Lcopy
    LEAVE

.section .text.spy_palette_helpers,"ax",@progbits
.Lcopy:
    clr r16
.Lcopy_byte:
    GET r22,0x0d
    GET r23,0x0e
    add r22,r16
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Lbad_pointer
    mov r20,r24
    mov r22,r17
    add r22,r16
    ldi r23,5
    call spy_data_write
    inc r16
    cpi r16,16
    brne .Lcopy_byte
    clr r24
    ret
.Lbad_pointer:
    ldi r24,1
    ret
.Lsubmit:
    READ 0x057a
    tst r24
    breq .Lsubmit_active
    clr r24
    ret
.Lsubmit_active:
    ldi r18,5
    SET 0x6d,r18
    ldi r18,0x6a
    SET 0x6c,r18
    movw r24,r14
    ldi r22,5
    call spy_gfx_service_8f37
    tst r24
    brne .Lsubmit_return
    ldi r18,5
    SET 0x6d,r18
    ldi r18,0x5a
    SET 0x6c,r18
    movw r24,r14
    ldi r22,6
    jmp spy_gfx_service_8f37
.Lsubmit_return:
    ret

/* Helpers walk the source's interleaved background/sprite byte order. */
.Lpalette_address:
    mov r22,r16
    subi r22,lo8(-0x6a)
    ldi r23,5
    ret
.Lnext_palette:
    cpi r22,0x6a
    brlo .Lnext_index
    subi r22,0x10
    ret
.Lnext_index:
    inc r16
    mov r22,r16
    subi r22,lo8(-0x6a)
    ret
.Lclamp:
    clr r16
    call .Lpalette_address
.Lclamp_byte:
    call spy_data_read
    cpi r24,15
    brmi .Lclamp_next
    ldi r20,15
    call spy_data_write
.Lclamp_next:
    call .Lnext_palette
    cpi r16,16
    brne .Lclamp_byte
    clr r24
    ret
.Ldarken:
    call .Lclamp
    clr r16
    call .Lpalette_address
.Ldarken_byte:
    call spy_data_read
    cpi r24,16
    brmi .Ldarken_next
    mov r20,r24
    subi r20,16
    call spy_data_write
.Ldarken_next:
    call .Lnext_palette
    cpi r16,16
    brne .Ldarken_byte
    rjmp .Lclamp

.Lsave:
    clr r16
.Lsave_byte:
    ldi r22,0x6a
    add r22,r16
    ldi r23,5
    call spy_data_read
    mov r20,r24
    ldi r22,0xc2
    add r22,r16
    ldi r23,7
    call spy_data_write
    ldi r20,15
    ldi r22,0x6a
    add r22,r16
    ldi r23,5
    call spy_data_write
    ldi r22,0x5a
    add r22,r16
    call spy_data_read
    mov r20,r24
    ldi r22,0xd2
    add r22,r16
    ldi r23,7
    call spy_data_write
    ldi r20,15
    ldi r22,0x5a
    add r22,r16
    ldi r23,5
    call spy_data_write
    inc r16
    cpi r16,16
    brne .Lsave_byte
    rjmp .Lsubmit
.Lrestore:
    clr r16
.Lrestore_byte:
    ldi r22,0xc2
    add r22,r16
    ldi r23,7
    call spy_data_read
    mov r20,r24
    andi r20,15
    ldi r22,0x6a
    add r22,r16
    ldi r23,5
    call spy_data_write
    ldi r22,0xd2
    add r22,r16
    ldi r23,7
    call spy_data_read
    mov r20,r24
    andi r20,15
    ldi r22,0x5a
    add r22,r16
    ldi r23,5
    call spy_data_write
    inc r16
    cpi r16,16
    brne .Lrestore_byte
    rjmp .Lsubmit
.Lbrighten:
    clr r16
    call .Lpalette_address
.Lbrighten_byte:
    call spy_data_read
    mov r20,r24
    subi r20,lo8(-16)
    call spy_data_write         /* source stores before reading the cap */
    mov r17,r22
    cpi r17,0x6a
    brsh .Lbrighten_bg_cap
    subi r22,lo8(-(0x7d2-0x55a))
    sbci r23,hi8(-(0x7d2-0x55a))
    rjmp .Lbrighten_cap
.Lbrighten_bg_cap:
    subi r22,lo8(-(0x7c2-0x56a))
    sbci r23,hi8(-(0x7c2-0x56a))
.Lbrighten_cap:
    call spy_data_read
    cp r20,r24                 /* original CMP/BMI tests subtraction N */
    brmi .Lbrighten_under_cap
    mov r20,r24
    mov r22,r17
    ldi r23,5
    call spy_data_write
.Lbrighten_under_cap:
    mov r22,r17
    ldi r23,5
    call .Lnext_palette
    cpi r16,16
    brne .Lbrighten_byte
    rjmp .Lsubmit

.section .text.spy_palette_fade_out_fe44,"ax",@progbits
.global spy_palette_fade_out_fe44
spy_palette_fade_out_fe44:
    ENTER
    mov r12,r1
    SET 0x6c,r12
.Lfade_out_step:
    call .Ldarken
    call .Lsubmit
    tst r24
    brne .Lfade_out_return
    ldi r24,lo8(1793)
    ldi r25,hi8(1793)
    ldi r22,hh8(1793)
    ldi r20,1
    call spy_palette_delay
    tst r24
    brne .Lfade_out_return
    inc r12
    SET 0x6c,r12
    mov r18,r12
    cpi r18,16
    brne .Lfade_out_step
.Lfade_out_return:
    LEAVE

.section .text.spy_palette_fade_in_febe,"ax",@progbits
.global spy_palette_fade_in_febe
spy_palette_fade_in_febe:
    ENTER
    ldi r18,2
    SET 0x62,r18
    GET r18,7
    ori r18,0x80
    SET 7,r18
    call .Lsave
    tst r24
    brne .Lfade_in_return
    call .Lrestore
    tst r24
    brne .Lfade_in_return
    ldi r18,4
    mov r12,r18
    SET 0x6c,r12
.Lfade_in_step:
    call .Lbrighten
    tst r24
    brne .Lfade_in_return
    ldi r24,lo8(115329)
    ldi r25,hi8(115329)
    ldi r22,hh8(115329)
    ldi r20,2
    call spy_palette_delay
    tst r24
    brne .Lfade_in_return
    dec r12
    SET 0x6c,r12
    tst r12
    brne .Lfade_in_step
.Lfade_in_return:
    LEAVE

.section .text.spy_palette_clear_8f87,"ax",@progbits
.global spy_palette_clear_8f87
spy_palette_clear_8f87:
    ENTER
    GET r12,0x6c
    movw r24,r14
    call spy_palette_fade_out_fe44
    tst r24
    JNE .Lclear_return
    SET 0x6c,r12
    ldi r18,2
    SET 0x62,r18
    GET r18,7
    ori r18,0x40
    SET 7,r18
    GET r18,0
    andi r18,0x7f
    SET 0,r18
    GET r20,1
    andi r20,0xe7
    call .Lmask
    clr r16
.Lclear_nametable:
    clr r24
    ldi r25,0x20
    add r25,r16
    ldi r22,lo8(960)
    ldi r23,hi8(960)
    mov r20,r12
    GET r18,0
    sbrc r18,2
    rjmp .Lclear_increment32
    ldi r18,1
    rjmp .Lclear_fill
.Lclear_increment32:
    ldi r18,32
.Lclear_fill:
    call spy_ppu_fill_2007
    subi r16,lo8(-4)
    cpi r16,8
    brne .Lclear_nametable
    GET r20,1
    call .Lmask
    GET r18,0
    ori r18,0x80
    SET 0,r18
    clr r24
.Lclear_return:
    LEAVE
.Lmask:
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    ldi r24,hh8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    jmp SpiRamWriteU8

.section .text.spy_scene_clear_8542,"ax",@progbits
.global spy_scene_clear_8542
spy_scene_clear_8542:
    ENTER
    ldi r17,2
.Lscene_publish:
    movw r24,r14
    ldi r22,7
    call spy_gfx_service_8f37
    tst r24
    brne .Lscene_return
    dec r17
    brne .Lscene_publish
    ldi r18,255
    SET 0x6c,r18
    clr r17
.Lscene_service:
    movw r24,r14
    mov r22,r17
    call spy_gfx_service_8f37
    tst r24
    brne .Lscene_return
    inc r17
    cpi r17,3
    brne .Lscene_service
.Lscene_return:
    LEAVE
