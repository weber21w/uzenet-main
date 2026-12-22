/* Minimal Bootloader 5.0.06+ SD/FAT wrappers, adapted from MegaBomber's
 * kernel/bootlib_min.s. No shared firmware or resident bootloader is changed. */
#include <avr/io.h>
#include <defines.h>
.text
.global JAB_OpenPack,JAB_OpenAt
/* Root lookup plus 121-sector dependency seek. FAT handles fragmentation.
 * r17:r16 preserves fs, Y walks the aligned 512-byte tile sector buffer. */
JAB_OpenPack:
    ldi r22,121
    clr r23
JAB_OpenAt:
    push r14
    push r15
    movw r14,r22
    push r16
    push r17
    push r28
    push r29
    movw r16,r24
    call JAB_Root
.Lroot_read:
    movw r24,r16
    call JAB_Read
    tst r24
    brne .Lopen_fail
    ldi r28,lo8(ram_tiles)
    ldi r29,hi8(ram_tiles)
.Lentry:
    ld r18,Y
    tst r18
    breq .Lopen_fail
    ldd r18,Y+11
    andi r18,0x18
    brne .Lentry_next
    movw r26,r28
    ldi r30,lo8(.Lpack_name)
    ldi r31,hi8(.Lpack_name)
    ldi r18,11
.Lname:
    ld r19,X+
    lpm r20,Z+
    cp r19,r20
    brne .Lentry_next
    dec r18
    brne .Lname
    /* Reject a file lacking the complete target sector before selecting it. */
    ldd r18,Y+31
    tst r18
    brne .Lsize_ok
    ldd r20,Y+29
    ldd r21,Y+30
    lsr r21
    ror r20
    movw r18,r14
    subi r18,255
    sbci r19,255
    cp r20,r18
    cpc r21,r19
    brlo .Lopen_fail
.Lsize_ok:
    movw r22,r28
    movw r24,r16
    call JAB_Cluster
    cpi r22,2
    cpc r23,r1
    cpc r24,r1
    cpc r25,r1
    brlo .Lopen_fail
    movw r20,r22
    movw r22,r24
    movw r24,r16
    call JAB_Select
    movw r28,r14
.Lskip:
    movw r24,r16
    call JAB_Next
    tst r24
    brne .Lopen_fail
    sbiw r28,1
    brne .Lskip
.Lskip_done:
    ldi r24,1
    rjmp .Lopen_done
.Lentry_next:
    adiw r28,32
    cpi r29,hi8(ram_tiles+512)
    brne .Lentry
    movw r24,r16
    call JAB_Next
    tst r24
    brne .Lopen_fail
    rjmp .Lroot_read
.Lopen_fail:
    clr r24
.Lopen_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.section .progmem.joust_pack_name,"a",@progbits
.Lpack_name: .ascii "JOUST78 UZE"
.text
.global JAB_LoadOnTileStack
/* Before title rendering, SD uses only the first 512 tile bytes. Borrow the
 * rest for resident FAT/CRC call depth, keeping the gameplay stack reserve.
 * Save/restore SP atomically; Y is preserved by both the AVR C ABI and ISR. */
JAB_LoadOnTileStack:
    ldi r24,255
.global JAB_ScoresOnTileStack
JAB_ScoresOnTileStack:
    push r28
    push r29
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r18,hi8(ram_tiles+RAM_TILES_COUNT*32-1)
    ldi r19,lo8(ram_tiles+RAM_TILES_COUNT*32-1)
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r18
    out _SFR_IO_ADDR(SPL),r19
    out _SFR_IO_ADDR(SREG),r0
    nop
#if JOUST_SAMPLE_AUDIO
    cpi r24,255
    breq .Laudio_load
    call JoustScores_Transfer
    rjmp .Lstack_restore
.Laudio_load:
    call JoustAudio_LoadPack
#else
    call JoustScores_Transfer
#endif
.Lstack_restore:
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SPL),r28
    out _SFR_IO_ADDR(SREG),r0
    nop
    pop r29
    pop r28
    ret
.global JAB_HasLoader,JAB_Init,JAB_Read,JAB_Next,JAB_Root,JAB_Select,JAB_Cluster
.global JAB_Crc16
JAB_Crc16:
    jmp 0xf00a
JAB_HasLoader:
    ldi r30,2
    ldi r31,0xf0
    lpm r24,Z+
    cpi r24,0xb0
    brne 9f
    lpm r24,Z+
    cpi r24,7
    brne 9f
    lpm r24,Z+
    cpi r24,0x10
    brne 9f
    lpm r24,Z+
    cpi r24,0xad
    brne 9f
    lpm r24,Z+
    cpi r24,0x50
    brlo 9f
    brne 8f
    lpm r24,Z
    cpi r24,6
    brlo 9f
8:  ldi r24,1
    ret
9:  clr r24
    ret
JAB_Init:
    call 0xf01c
    rjmp .Lmax
JAB_Read:
    rcall .Lsd
    call 0xf020
    rjmp .Lmax
JAB_Next:
    rcall .Lsd
    call 0xf024
    rjmp .Lmax
JAB_Root:
    jmp 0xf028
JAB_Select:
    jmp 0xf02a
JAB_Cluster:
    jmp 0xf02c
.Lsd:
    ldi r30,(1<<MSTR)|(1<<SPE)|(1<<SPR0)
    out _SFR_IO_ADDR(SPCR),r30
    ldi r30,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r30
    ret
.Lmax:
    ldi r30,(1<<MSTR)|(1<<SPE)
    out _SFR_IO_ADDR(SPCR),r30
    ldi r30,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r30
    ret

.global JAB_GetSector,JAB_Command,JAB_Release
JAB_GetSector:
 jmp 0xf01e
JAB_Command:
 jmp 0xf00e
JAB_Release:
 jmp 0xf010
