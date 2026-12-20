/* Run all 225 valid old encoded pairs for each supplied new source pixel.
 * The native helper's internal ABI is r16=tagged replacement side/colour,
 * r23=source 2bpp pair, X=destination. Only renderer pixel inputs are supplied. */
#include <avr/io.h>
.global ram_tiles,vram,spy_m13_bg_count,spy_r13_colors
.set ram_tiles,0x100
.set vram,0xa00
.section .bss
.global alpha_color,alpha_source
alpha_color: .skip 1
alpha_source: .skip 1
spy_m13_bg_count: .skip 1
spy_r13_colors: .skip 16
.section .text.main,"ax",@progbits
.global main,alpha_ready,alpha_done
main:
    cli
alpha_ready:
    ldi r26,lo8(0x400)
    ldi r27,hi8(0x400)
    clr r4
.Lold_pair:
    st X,r4
    lds r16,alpha_color
    lds r23,alpha_source
    call spy_r13_front_partial
    adiw r26,1
    inc r4
    mov r18,r4
    cpi r18,225
    brlo .Lold_pair
alpha_done:
    rjmp alpha_ready
