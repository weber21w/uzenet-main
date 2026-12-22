/* Scanline budget shared by sprite admission and compositor-window waiting.
 * AVR ABI: r25:r24 = work, r22 = tiles, r20 = blits; r24 = line count.
 * Retain the C expression's 16-bit wrap before /8 and 8-bit return wrap. */
.section .text.JoustCompositorLines,"ax",@progbits
.global JoustCompositorLines
.type JoustCompositorLines,@function
JoustCompositorLines:
    add r24,r20
    adc r25,r1
    add r24,r22
    adc r25,r1
    adiw r24,7
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
#if JOUST_SAMPLE_AUDIO
    subi r24,-7
#else
    subi r24,-3
#endif
    ret
.size JoustCompositorLines,.-JoustCompositorLines
