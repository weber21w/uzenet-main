#include <avr/io.h>
#include "../src/mode13_config.h"
.global vram,ram_tiles
.set vram,0xa00
.set ram_tiles,0x100
.section .bss
.global spy_m13_bg_count,pool_retire_count,pool_free_count,pool_reused_count,pool_status
spy_m13_bg_count: .skip 1
pool_retire_count: .skip 1
pool_free_count: .skip 1
pool_reused_count: .skip 1
pool_status: .skip 1
.section .text.main,"ax",@progbits
.global main,pool_ready,pool_done
main:
    cli
pool_ready:
    sts pool_status,r1
    call spy_frame_pool_begin
    call spy_frame_retired_begin
    ldi r28,lo8(SPY_M13_ZP)
    ldi r29,hi8(SPY_M13_ZP)
    clr r16
.Lallocate:
    call spy_frame_pool_allocate
    cpi r24,255
    breq .Lretire_begin
    st Y+,r24
    inc r16
    cpi r16,64
    brlo .Lallocate
.Lretire_begin:
    sts pool_free_count,r16
    ldi r28,lo8(SPY_M13_ZP+128)
    ldi r29,hi8(SPY_M13_ZP+128)
    lds r16,pool_retire_count
.Lretire:
    tst r16
    breq .Lreuse_begin
    ld r24,Y+
    ldi r20,221
    call spy_frame_retire_tile
    cpi r20,221
    breq .Lpreserved
    sts pool_status,r20
.Lpreserved:
    dec r16
    rjmp .Lretire
.Lreuse_begin:
    ldi r28,lo8(SPY_M13_ZP+64)
    ldi r29,hi8(SPY_M13_ZP+64)
    clr r16
.Lreuse:
    call spy_frame_retired_allocate
    cpi r24,255
    breq .Lfinish
    st Y+,r24
    inc r16
    cpi r16,64
    brlo .Lreuse
.Lfinish:
    sts pool_reused_count,r16
    call spy_frame_pool_allocate
    cpi r24,255
    breq pool_done
    ldi r18,1
    sts pool_status,r18
pool_done:
    rjmp pool_ready
