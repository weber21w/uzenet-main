/* Emulate the real raw kernel's narrower clobber set around C oracles. */
.macro preserve_spi target,write=0
    push r0
    push r20
    push r21
    push r22
    push r23
    push r30
    push r31
    .if \write
    push r24
    .endif
    call \target
    .if \write
    pop r24
    .endif
    pop r31
    pop r30
    pop r23
    pop r22
    pop r21
    pop r20
    pop r0
    ret
.endm
.global SpiRamReadInto
SpiRamReadInto:
    preserve_spi MockRead
.global SpiRamWriteFrom
SpiRamWriteFrom:
    preserve_spi MockWrite,1
