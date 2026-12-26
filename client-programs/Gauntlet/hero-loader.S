#include <avr/io.h>
#include "asset-catalog.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE && GAUNTLET_BL5
#define BLOCK (s240_workspace+41)
#define TABLES (BLOCK+552)
#define MAPS (TABLES+80)
.section .text.HeroesLoad,"ax",@progbits
.global HeroesLoad
.type HeroesLoad,@function
HeroesLoad:
    ldi r26,2
    clr r27
    ldi r30,lo8(pm(.Lhero_start))
    ldi r31,hi8(pm(.Lhero_start))
    jmp __prologue_saves__+20
.Lhero_start:
    mov r12,r24
    ldi r24,64
    sts nes_cache_prefix,r24
    sts nes_cache_low_prefix,r24
    lds r24,player_class
    cpi r24,4
    brsh .Lhero_bad_header
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    ldi r24,1
    rjmp .Lhero_done
1:  ldi r24,ASSET_HEROES
    call BootFsOpen
    tst r24
    breq 2f
    ldi r24,14
    rjmp .Lhero_done
2:  ldi r22,16
    clr r23
    rcall .Lhero_read
    ldi r24,lo8(BLOCK)
    ldi r25,hi8(BLOCK)
    ldi r22,lo8(.Lhero_header)
    ldi r23,hi8(.Lhero_header)
    ldi r20,8
    clr r21
    call memcmp_P
    or r24,r25
    breq 3f
.Lhero_bad_header:
    ldi r24,16
    rjmp .Lhero_done
.Lhero_bad_read:
    ldi r24,15
    rjmp .Lhero_done
3:  lds r14,BLOCK+8
    lds r15,BLOCK+9
    ser r24
    std Y+1,r24
    std Y+2,r24
    movw r16,r28
    subi r16,lo8(-1)
    sbci r17,hi8(-1)
    ldi r18,lo8(12816)
    ldi r19,hi8(12816)
    clr r20
    clr r21
    mov r25,r24
    movw r22,r24
    call StreamAsset
    tst r24
    brne .Lhero_bad_read
    ldd r24,Y+1
    ldd r25,Y+2
    cp r24,r14
    cpc r25,r15
    brne .Lhero_bad_header
    tst r12
    breq 4f
    lds r24,gauntlet_asset_crc
    lds r25,gauntlet_asset_crc+1
    mov r22,r14
    call GameCrc16
    mov r22,r15
    call GameCrc16
    sts gauntlet_asset_crc,r24
    sts gauntlet_asset_crc+1,r25
4:  ldi r24,1
    ldi r22,lo8(126912)
    ldi r23,hi8(126912)
    ldi r20,lo8(TABLES)
    ldi r21,hi8(TABLES)
    ldi r18,96
    clr r19
    call SpiRamReadInto
    ldi r24,lo8(hero_colors)
    ldi r25,hi8(hero_colors)
    ldi r22,lo8(TABLES+64)
    ldi r23,hi8(TABLES+64)
    ldi r20,16
    clr r21
    call memcpy
    /* Pack 4x4 hero_maps (entry 0 is always 0) into 8 SRAM bytes: [m1, (m2<<4)|m3]. */
    ldi r30,lo8(MAPS)
    ldi r31,hi8(MAPS)
    ldi r26,lo8(hero_maps)
    ldi r27,hi8(hero_maps)
    ldi r18,4
.Lpack_hmaps:
    ldd r24,Z+1
    st X+,r24
    ldd r24,Z+2
    swap r24
    ldd r25,Z+3
    or r24,r25
    st X+,r24
    adiw r30,4
    dec r18
    brne .Lpack_hmaps
    ldi r22,16
    clr r23
    clr r24
    clr r25
    call pf_lseek
    tst r24
    brne .Lhero_read_error
    ldi r24,lo8(120256)
    ldi r25,hi8(120256)
    movw r14,r24
    clr r13
    ldi r16,lo8(MAPS)
    ldi r17,hi8(MAPS)
.Lhero_who:
    ldi r22,4
    clr r23
    rcall .Lhero_read
    ldi r24,6
    mov r12,r24
.Lhero_frame:
    clr r22
    ldi r23,2
    rcall .Lhero_read
    ldi r24,lo8(BLOCK)
    ldi r25,hi8(BLOCK)
    call HeroPack2bpp
    movw r22,r14
    rcall .Lhero_write
    inc r15
    dec r12
    brne .Lhero_frame
    ldi r22,128
    clr r23
    rcall .Lhero_read
    ldi r24,lo8(BLOCK)
    ldi r25,hi8(BLOCK)
    movw r22,r16
    call ArrowExpand
    ldi r22,lo8(129536)
    ldi r23,hi8(129536)
    add r23,r13
    rcall .Lhero_write
    subi r16,lo8(-4)
    sbci r17,hi8(-4)
    inc r13
    sbrs r13,2
    rjmp .Lhero_who
    clr r24
    rjmp .Lhero_done
.Lhero_read_error:
    ldi r24,15
.Lhero_done:
    adiw r28,2
    ldi r30,8
    jmp __epilogue_restores__+20
.Lhero_read:
    ldi r24,lo8(BLOCK)
    ldi r25,hi8(BLOCK)
    call ReadExact
    tst r24
    brne 1f
    pop r0
    pop r0
    rjmp .Lhero_read_error
1:  ret
.Lhero_write:
    ldi r24,1
    ldi r20,lo8(BLOCK)
    ldi r21,hi8(BLOCK)
    clr r18
    ldi r19,1
    jmp SpiRamWriteFrom
.Lhero_header: .ascii "GCH1"
    .byte 4,1,lo8(3204),hi8(3204)
.balign 2
.size HeroesLoad,.-HeroesLoad
#endif
