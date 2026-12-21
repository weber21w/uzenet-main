#include <avr/io.h>
#include "asset-catalog.h"
#ifndef GAUNTLET_PACKED_LEVELS
#define GAUNTLET_PACKED_LEVELS GAUNTLET_BL5
#endif
#if GAUNTLET_BL5 && GAUNTLET_PACKED_LEVELS && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
#define INPUT (s240_workspace+41)
/* Cold BL5 world loader. Same checked image, transition timers, palette,
 * speech and music as LoadWorld's retained C path. No private stack buffer. */
.section .text.LoadWorld,"ax",@progbits
.global LoadWorld
.type LoadWorld,@function
LoadWorld:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lworld_start))
    ldi r31,hi8(pm(.Lworld_start))
    jmp __prologue_saves__+20
.Lworld_start:
    movw r16,r24
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    ldi r24,1
    rjmp .Lworld_return
1:  call SpiRamInitGetSize
    sts gauntlet_spi_banks,r24
    cpi r24,2
    brsh 1f
    ldi r24,2
    rjmp .Lworld_return
1:  ldi r24,lo8(97096)
    ldi r25,hi8(97096)
    call SpiReadByte1
    mov r15,r24
    lds r24,player_transition
    tst r24
    breq 1f
    rcall .Lworld_timer_args
    call SpiReadSmall1
1:  movw r24,r16
    mov r22,r15
    call PackedLoad
    tst r24
    breq 1f
    rjmp .Lworld_return
1:  ldi r24,255
    mov r12,r24
    mov r13,r24
    clr r14
.Lworld_crc:
    clr r24
    sbrc r14,7
    inc r24
    clr r22
    mov r23,r14
    lsl r23
    ldi r20,lo8(INPUT)
    ldi r21,hi8(INPUT)
    rcall .Lworld_sector_size
    call SpiRamReadInto
    movw r24,r12
    ldi r22,lo8(INPUT)
    ldi r23,hi8(INPUT)
    rcall .Lworld_sector_size
    movw r20,r18
    call BlockCrc
    movw r12,r24
    mov r24,r14
    subi r24,198
    cpi r24,4
    brsh 1f
    lsl r24
    mov r25,r24
    clr r24
    subi r24,lo8(-127258)
    sbci r25,hi8(-127258)
    movw r22,r24
    ldi r24,1
    ldi r20,lo8(INPUT)
    ldi r21,hi8(INPUT)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
1:  inc r14
    ldi r24,212
    cp r14,r24
    brne .Lworld_crc
    sts gauntlet_asset_crc,r12
    sts gauntlet_asset_crc+1,r13
    lds r24,player_transition
    tst r24
    breq 1f
    rcall .Lworld_timer_args
    call SpiWriteSmall1
    ldi r24,lo8(97096)
    ldi r25,hi8(97096)
    mov r22,r15
    call SpiWriteByte1
1:  lds r24,INPUT+928
    lds r25,INPUT+929
    cp r12,r24
    cpc r13,r25
    breq 1f
    ldi r24,5
    rjmp .Lworld_return
1:  ldi r24,lo8(11808)
    ldi r25,hi8(11808)
    ldi r22,lo8(INPUT)
    ldi r23,hi8(INPUT)
    ldi r20,13
    call SpiReadSmall0
    lds r24,INPUT+5
    sts player_x,r24
    lds r24,INPUT+6
    sts player_y,r24
    lds r24,INPUT+8
    sts level_marker_tile,r24
    lds r24,player_class
    cpi r24,4
    brsh .Lworld_badhero
    call PlayerOtherClass
    cpi r24,4
    brlo 1f
.Lworld_badhero:
    ldi r24,16
    rjmp .Lworld_return
1:  lds r25,player_class
    lsl r25
    lsl r25
    add r24,r25
    ldi r25,94
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-105568)
    sbci r25,hi8(-105568)
    ldi r22,lo8(INPUT)
    ldi r23,hi8(INPUT)
    ldi r20,94
    call SpiReadSmall1
    ldi r24,lo8(126912)
    ldi r25,hi8(126912)
    ldi r22,lo8(INPUT)
    ldi r23,hi8(INPUT)
    ldi r20,88
    call SpiWriteSmall1
    ldi r26,lo8(INPUT+88)
    ldi r27,hi8(INPUT+88)
    ldi r30,lo8(INPUT+100)
    ldi r31,hi8(INPUT+100)
    ldi r18,6
1:  ld r24,X+
    mov r25,r24
    swap r24
    andi r24,15
    andi r25,15
    st Z+,r24
    st Z+,r25
    dec r18
    brne 1b
    ldi r24,lo8(119883)
    ldi r25,hi8(119883)
    ldi r22,lo8(INPUT+100)
    ldi r23,hi8(INPUT+100)
    ldi r20,12
    call SpiWriteSmall1
    ldi r24,lo8(100592)
    ldi r25,hi8(100592)
    ldi r22,lo8(INPUT)
    ldi r23,hi8(INPUT)
    ldi r20,16
    call SpiReadSmall1
    ldi r24,lo8(106836)
    ldi r25,hi8(106836)
    ldi r22,lo8(INPUT)
    ldi r23,hi8(INPUT)
    ldi r20,16
    call SpiWriteSmall1
    ldi r22,lo8(103424)
    ldi r23,hi8(103424)
    ldi r24,1
    clr r25
    ldi r18,lo8(117746)
    ldi r19,hi8(117746)
    ldi r20,1
    clr r21
    ldi r16,lo8(2137)
    ldi r17,hi8(2137)
    call SpiCopy
    ldi r24,ASSET_SPEECH
    call BootFsOpen
    tst r24
    breq 1f
    ldi r24,21
    rjmp .Lworld_return
1:  ldi r22,lo8(99136)
    ldi r23,hi8(99136)
    ldi r24,1
    clr r25
    ldi r18,lo8(7700)
    ldi r19,hi8(7700)
    clr r20
    clr r21
    clr r16
    clr r17
    call StreamAsset
    tst r24
    breq 1f
    ldi r24,22
    rjmp .Lworld_return
1:  ldi r24,lo8(97284)
    ldi r25,hi8(97284)
    call SpiReadByte1
    ldi r16,9
    sbrc r24,7
    rjmp .Lworld_track
    inc r16
    sbrc r24,4
    rjmp .Lworld_track
    lds r16,game_frame
    andi r16,3
    ori r16,4
    lds r24,game_music_track
    cp r16,r24
    brne .Lworld_track
    inc r16
    andi r16,3
    ori r16,4
.Lworld_track:
    sts game_music_track,r16
    ldi r24,ASSET_MUSIC
    call BootFsOpen
    tst r24
    brne .Lworld_badmusic
    mov r22,r16
    subi r22,4
    lsl r22
    lsl r22
    clr r23
    clr r24
    clr r25
    call pf_lseek
    tst r24
    brne .Lworld_badmusic
    ldi r24,lo8(INPUT)
    ldi r25,hi8(INPUT)
    ldi r22,4
    clr r23
    call ReadExact
    tst r24
    breq .Lworld_badmusic
    lds r22,INPUT
    lds r23,INPUT+1
    lds r24,INPUT+2
    lds r25,INPUT+3
    call pf_lseek
    tst r24
    breq 1f
.Lworld_badmusic:
    ldi r24,7
    rjmp .Lworld_return
1:  ldi r24,lo8(108225)
    ldi r25,hi8(108225)
    ldi r22,lo8(9520)
    ldi r23,hi8(9520)
    ldi r20,1
    call CompressedAsset
    tst r24
    breq 1f
    ldi r24,8
    rjmp .Lworld_return
1:  ldi r24,134
    sts s240_stride_lo,r24
    sts s240_stride_hi,r1
    clr r24
.Lworld_return:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,8
    jmp __epilogue_restores__+20
.Lworld_sector_size:
    clr r18
    ldi r19,2
    ldi r30,211
    cp r14,r30
    brne 1f
    ldi r18,193
    clr r19
1:  ret
.Lworld_timer_args:
    ldi r24,lo8(98624)
    ldi r25,hi8(98624)
    ldi r22,lo8(INPUT+800)
    ldi r23,hi8(INPUT+800)
    ldi r20,128
    ret
.size LoadWorld,.-LoadWorld
#endif
