/* Isolated ATmega644 timing probe, not a video mode or C ABI function.
 * X: packed high-nibble-first opaque pixels, Y: RGB332 destination,
 * ZH: aligned 256-byte palette page, r20: nonzero pixel count.
 * All indices in a run are opaque, including RGB332 value zero (black).
 * Clobbers r18,r19,r20,ZL,X,Y. Caller clips and resolves run placement.
 */
.text
.global span_blit
span_blit:
1:
    ld r18,X+
    mov r30,r18
    swap r30
    andi r30,15
    ld r19,Z
    st Y+,r19
    dec r20
    breq 2f
    mov r30,r18
    andi r30,15
    ld r19,Z
    st Y+,r19
    dec r20
    brne 1b
2:
    ret
