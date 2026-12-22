/* C ABI: x=r24, row=r22, height minus one=r20. No stack or calls.
 * Base/flash tiles share byte origin 0x200; the linker enforces this.
 * Colour zero alone admits lava; every opaque base pixel is preserved. */
.section .text.JoustLavaEdge,"ax",@progbits
.global JoustLavaEdge
.type JoustLavaEdge,@function
JoustLavaEdge:
 ldi r18,20
 mul r22,r18
 add r0,r24
 ldi r18,0
 adc r1,r18
 ldi r30,lo8(vram)
 ldi r31,hi8(vram)
 add r30,r0
 adc r31,r1
 ld r24,Z
 lds r18,free_tile_index
 st Z,r18
 mov r19,r18
 inc r19
 sts free_tile_index,r19
 andi r24,127
 ldi r19,32
 mul r24,r19
 movw r24,r0
 subi r25,hi8(-512)
 mul r18,r19
 movw r26,r0
 subi r27,hi8(-512)
 clr r1
 ldi r19,7
 sub r19,r20
 lsl r19
 lsl r19
 mov r20,r19
 ldi r21,32
.Llava_byte:
 movw r30,r24
 lpm r19,Z+
 movw r24,r30
 tst r20
 breq .Llava_visible
 dec r20
 rjmp .Llava_store
.Llava_visible:
 cpi r19,196
 brsh .Llava_tail
 tst r19
 brne .Llava_store
 ldi r19,22
 rjmp .Llava_store
.Llava_tail:
 subi r19,-29
 mov r30,r19
 ldi r31,hi8(PaletteExtendedToStandardTable)
 lpm r19,Z
.Llava_store:
 st X+,r19
 dec r21
 brne .Llava_byte
 ret
.size JoustLavaEdge,.-JoustLavaEdge
