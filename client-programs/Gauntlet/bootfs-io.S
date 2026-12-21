#include <avr/io.h>
#if GAUNTLET_BL5 && !GAUNTLET_C_REFERENCE
.section .text.BootFsReadSector,"ax",@progbits
.global BootFsReadSector
.type BootFsReadSector,@function
BootFsReadSector:
    ldi r24,0x10
    ldi r30,lo8(s240_workspace)
    ldi r31,hi8(s240_workspace)
    std Z+39,r1
    rjmp BootFsInvoke
.size BootFsReadSector,.-BootFsReadSector
.section .text.BootFsInvoke,"ax",@progbits
.global BootFsInvoke
.type BootFsInvoke,@function
/* BL5 jump-table entry low word address. BootFsSpiSpeed touches r18 and
 * r24 only: retain the indirect target in Z and the result in r19. */
BootFsInvoke:
    mov r30,r24
    ldi r31,0x78
    ldi r24,1
    call BootFsSpiSpeed
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    icall
    mov r19,r24
    clr r24
    call BootFsSpiSpeed
    mov r24,r19
    ret
.size BootFsInvoke,.-BootFsInvoke
.section .text.Advance,"ax",@progbits
.global Advance
.type Advance,@function
Advance:
    sts s240_workspace+39,r1
    ldi r24,0x12
    call BootFsInvoke
    tst r24
    breq 1f
    clr r24
    ret
1:  ldi r30,lo8(s240_workspace)
    ldi r31,hi8(s240_workspace)
    ldd r24,Z+35
    ldd r25,Z+36
    adiw r24,1
    std Z+35,r24
    std Z+36,r25
    ldi r24,1
    ret
.size Advance,.-Advance
#endif

/* BL5's three write vectors are reserved RETs, not implementations.
 * Keep FAT addressing/command/CRC in BL5, and supply CMD24's data phase.
 * This also works on SDHC and byte-addressed SDSC cards. */
#if GAUNTLET_BL5
.section .text.BootFsWriteSector,"ax",@progbits
.global BootFsWriteSector
.type BootFsWriteSector,@function
BootFsWriteSector:
    ldi r24,1
    call BootFsSpiSpeed
#if GAUNTLET_C_REFERENCE
    lds r24,FatFs
    lds r25,FatFs+1
#else
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
#endif
    call 0xF01E
    movw r20,r22
    movw r22,r24
#if GAUNTLET_C_REFERENCE
    lds r30,FatFs
    lds r31,FatFs+1
#else
    ldi r30,lo8(s240_workspace)
    ldi r31,hi8(s240_workspace)
#endif
    std Z+39,r1
    ld r24,Z
    sbrc r24,1
    rjmp .Lwrite_command
    ldi r24,9
1:  lsl r20
    rol r21
    rol r22
    rol r23
    dec r24
    brne 1b
.Lwrite_command:
    ldi r24,24
    call 0xF00E
    tst r24
    brne .Lwrite_error
    ldi r22,255
    rcall .Lwrite_byte
    ldi r22,254
    rcall .Lwrite_byte
    ldi r26,lo8(s240_lut)
    ldi r27,hi8(s240_lut)
    clr r24
    clr r25
.Lwrite_data:
    ld r22,X+
    rcall .Lwrite_byte
    call 0xF00A
    cpi r27,hi8(s240_lut+512)
    brne .Lwrite_data
    mov r22,r25
    rcall .Lwrite_byte
    mov r22,r24
    rcall .Lwrite_byte
    call 0xF00C
    andi r24,31
    cpi r24,5
    brne .Lwrite_error
    /* One million byte polls, bounded even if a card remains busy. */
    clr r24
    clr r25
    ldi r19,16
1:  ldi r22,255
    rcall .Lwrite_byte
    in r22,_SFR_IO_ADDR(SPDR)
    cpi r22,255
    breq .Lwrite_ok
    subi r24,1
    sbci r25,0
    sbci r19,0
    brne 1b
.Lwrite_error:
    ldi r19,1
    rjmp .Lwrite_exit
.Lwrite_ok:
    clr r19
.Lwrite_exit:
    call 0xF010
    clr r24
    call BootFsSpiSpeed
    mov r24,r19
    ret
.Lwrite_byte:
    out _SFR_IO_ADDR(SPDR),r22
1:  in r0,_SFR_IO_ADDR(SPSR)
    sbrs r0,SPIF
    rjmp 1b
    in r0,_SFR_IO_ADDR(SPDR)
    ret
.size BootFsWriteSector,.-BootFsWriteSector
#endif
