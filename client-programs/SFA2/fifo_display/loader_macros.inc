/* Foreground 32-bit ABI loads and frame operations, no interrupt masks. */
.macro LI32 a,b,c,d,value
    ldi \a,lo8(\value)
    ldi \b,hi8(\value)
    ldi \c,hh8(\value)
    ldi \d,hhi8(\value)
.endm
.macro LD32 a,b,c,d,base,off
    ldd \a,\base+\off
    ldd \b,\base+(\off+1)
    ldd \c,\base+(\off+2)
    ldd \d,\base+(\off+3)
.endm
.macro ST32 a,b,c,d,base,off
    std \base+\off,\a
    std \base+(\off+1),\b
    std \base+(\off+2),\c
    std \base+(\off+3),\d
.endm
.macro ADD32 a,b,c,d,e,f,g,h
    add \a,\e
    adc \b,\f
    adc \c,\g
    adc \d,\h
.endm
.macro SUB32 a,b,c,d,e,f,g,h
    sub \a,\e
    sbc \b,\f
    sbc \c,\g
    sbc \d,\h
.endm
.macro ADDI32 a,b,c,d,value
    subi \a,lo8(-(\value))
    sbci \b,hi8(-(\value))
    sbci \c,hh8(-(\value))
    sbci \d,hhi8(-(\value))
.endm
.macro ZERO32 a,b,c,d
    clr \a
    clr \b
    clr \c
    clr \d
.endm
.macro TEST32 a,b,c,d,temp
    mov \temp,\a
    or \temp,\b
    or \temp,\c
    or \temp,\d
.endm
.macro SPEED value
    rjmp .Lspeed_end_\@
    .word 0x4355,0x4558,\value,((\value)^0xffff)
.Lspeed_end_\@:
.endm
