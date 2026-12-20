/* Shared native controller conversion, no source clock or I/O. */
/* Raw SNES low byte: B,Y,Select,Start,Up,Down,Left,Right; high bit0=A.
 * Return NES A,B,Select,Start,Up,Down,Left,Right in r24, no implicit aliases. */
.section .text.spy_frontend_pad,"ax",@progbits
.global spy_frontend_pad
spy_frontend_pad:
    clr r18
    bst r25,0
    bld r18,7
    bst r24,0
    bld r18,6
    bst r24,2
    bld r18,5
    bst r24,3
    bld r18,4
    bst r24,4
    bld r18,3
    bst r24,5
    bld r18,2
    bst r24,6
    bld r18,1
    bst r24,7
    bld r18,0
    mov r24,r18
    ret

