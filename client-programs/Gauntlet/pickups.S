#include <avr/io.h>
#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.Touch,"ax",@progbits
.global Touch
.type Touch,@function
/* Same pickup dispatch as retained C. r16 slot, r17 kind/sound, r14 scratch;
 * six local bytes contain a sack or the door-direction iterator. */
Touch:
    tst r24
    breq .Ltouch_reject
    lds r18,interaction_work
    tst r18
    breq 1f
.Ltouch_reject:
    ret
1:  ldi r26,6
    clr r27
    ldi r30,lo8(pm(.Ltouch_start))
    ldi r31,hi8(pm(.Ltouch_start))
    jmp __prologue_saves__+24
.Ltouch_start:
    mov r16,r24
    dec r16
    cpi r16,128
    brlo 1f
    subi r16,126
    rjmp .Ltouch_sack
1:  mov r24,r16
    clr r25
    subi r24,lo8(-15808)
    sbci r25,hi8(-15808)
    call SpiReadByte0
    mov r17,r24
    cpi r24,74
    brne 1f
    cpi r16,2
    brsh 1f
    rjmp .Ltouch_sack
1:  call EffectPickup
    tst r24
    breq 1f
    mov r17,r24
    rjmp .Ltouch_consume
1:  cpi r17,75
    brne 1f
    ldi r24,1
    rjmp .Ltouch_equipment
1:  mov r24,r17
    subi r24,64
    cpi r24,6
    brsh 1f
    call GameBit
.Ltouch_equipment:
    lds r18,player_upgrades
    or r24,r18
    sts player_upgrades,r24
    ldi r17,17
    rjmp .Ltouch_consume
1:  cpi r17,1
    brne 1f
    ldi r24,249
    sts player_attack,r24
    ldi r17,36
    rjmp .Ltouch_consume
1:  cpi r17,53
    brne 1f
    ldi r30,lo8(player_keys)
    ldi r31,hi8(player_keys)
    ldi r17,26
    rjmp .Ltouch_increment
1:  cpi r17,46
    breq .Ltouch_treasure
    cpi r17,48
    brne 1f
.Ltouch_treasure:
    ldi r18,1
    cpi r17,48
    brne 2f
    ldi r18,5
2:  clr r19
    rcall .Ltouch_add_treasure
    ldi r17,22
    rjmp .Ltouch_consume
1:  mov r24,r17
    subi r24,51
    cpi r24,2
    brsh 1f
    ldi r30,lo8(player_bombs)
    ldi r31,hi8(player_bombs)
    ldi r17,15
.Ltouch_increment:
    ld r24,Z
    cpi r24,10
    brsh 2f
    inc r24
    st Z,r24
2:  rjmp .Ltouch_consume
1:  mov r24,r17
    subi r24,49
    cpi r24,2
    brsh 1f
    rcall .Ltouch_state
    mov r14,r24
    call HealthLimit
    lds r18,player_health
    lds r19,player_health+1
    add r18,r14
    adc r19,r1
    cp r24,r18
    cpc r25,r19
    brlo 2f
    movw r24,r18
2:  sts player_health,r24
    sts player_health+1,r25
    ldi r17,52
    rjmp .Ltouch_consume
1:  mov r24,r17
    subi r24,16
    cpi r24,2
    brlo 1f
    rjmp .Ltouch_doors
1:
    lds r14,gauntlet_level
    ldi r24,99
    cp r14,r24
    brlo 2f
    ldi r24,253
    mov r14,r24
2:  inc r14
    cpi r17,17
    brne 2f
    rcall .Ltouch_state
    andi r24,127
    mov r14,r24
2:  mov r24,r14
    cpi r24,100
    brlo .Ltouch_exit
    cpi r24,254
    breq .Ltouch_exit
    rjmp .Ltouch_return
.Ltouch_exit:
    mov r24,r16
    call ObjectX
    lds r18,collect_fraction
    andi r18,1
    rcall .Ltouch_position
    sts player_x,r18
    sts player_px,r24
    sts player_px+1,r25
    mov r24,r16
    ldi r25,5
    call NesReadSlow
    lds r18,collect_fraction
    lsr r18
    rcall .Ltouch_position
    sts player_y,r18
    sts player_py,r24
    sts player_py+1,r25
    ldi r24,1
    sts player_exit,r24
    sts interaction_work,r24
    ldi r24,60
    sts player_transition,r24
    sts exit_next,r14
    ldi r30,lo8(shots)
    ldi r31,hi8(shots)
    ldi r24,24
1:  st Z+,r1
    dec r24
    brne 1b
    ldi r17,34
    rjmp .Ltouch_sound
.Ltouch_doors:
    mov r24,r17
    subi r24,13
    cpi r24,2
    brsh .Ltouch_plate
    lds r24,player_keys
    tst r24
    brne 1f
    rjmp .Ltouch_return
1:
    ldi r24,4
    std Y+1,r24
    ldi r17,0
1:  movw r22,r28
    subi r22,-1
    sbci r23,-1
    mov r24,r16
    call DoorNeighbor
    ldi r30,lo8(s240_cache+NES_CACHE_ZERO+19)
    ldi r31,hi8(s240_cache+NES_CACHE_ZERO+19)
    add r30,r17
    adc r31,r1
    st Z,r24
    inc r17
    cpi r17,2
    brne 1b
    lds r24,player_keys
    dec r24
    sts player_keys,r24
    mov r24,r16
    call EraseDoor
    rjmp .Ltouch_door_sound
.Ltouch_plate:
    mov r24,r17
    subi r24,10
    cpi r24,3
    brsh .Ltouch_return
    lds r24,door_group
    tst r24
    brne .Ltouch_return
    mov r24,r16
    clr r25
    subi r24,lo8(-15680)
    sbci r25,hi8(-15680)
    call SpiReadByte0
    sts door_group,r24
    tst r24
    breq .Ltouch_return
    mov r24,r17
    subi r24,-0x5c
    clr r25
    call NesReadSlow
    sts door_cursor,r24
    mov r24,r16
    call ObjectX
    lsr r24
    lsr r24
    mov r22,r24
    mov r24,r16
    call ObjectUnlink
.Ltouch_door_sound:
    ldi r17,28
    rjmp .Ltouch_sound
.Ltouch_consume:
    mov r24,r16
    call EraseObject
    cpi r17,255
    breq .Ltouch_return
.Ltouch_sound:
    mov r24,r17
    call GameSound
.Ltouch_return:
    adiw r28,6
    ldi r30,6
    jmp __epilogue_restores__+24
.Ltouch_sack:
    rcall .Ltouch_sack_address
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,6
    call SpiReadSmall1
    mov r24,r16
    clr r25
    subi r24,lo8(-120220)
    sbci r25,hi8(-120220)
    call SpiReadByte1
    lds r18,player_upgrades
    or r24,r18
    sts player_upgrades,r24
    ldd r18,Y+3
    lds r24,player_keys
    rcall .Ltouch_cap
    sts player_keys,r24
    ldd r18,Y+4
    lds r24,player_bombs
    rcall .Ltouch_cap
    sts player_bombs,r24
    ldd r18,Y+5
    ldd r19,Y+6
    rcall .Ltouch_add_treasure
    mov r24,r16
    cpi r24,2
    brlo 1f
    subi r24,lo8(-126)
1:  call EraseObject
    std Y+1,r1
    std Y+2,r1
    std Y+3,r1
    std Y+4,r1
    std Y+5,r1
    std Y+6,r1
    rcall .Ltouch_sack_address
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,6
    call SpiWriteSmall1
    ldi r17,22
    rjmp .Ltouch_sound
.Ltouch_cap:
    add r24,r18
    cpi r24,11
    brlo 1f
    ldi r24,10
1:  ret
.Ltouch_sack_address:
    ldi r24,6
    mul r16,r24
    movw r24,r0
    clr r1
    subi r24,lo8(-120196)
    sbci r25,hi8(-120196)
    ret
.Ltouch_add_treasure:
    lds r24,player_treasure
    lds r25,player_treasure+1
    add r24,r18
    adc r25,r19
    sts player_treasure,r24
    sts player_treasure+1,r25
    ret
.Ltouch_position:
    clr r25
    lsl r24
    rol r25
    add r24,r18
    adc r25,r1
    movw r18,r24
    lsr r19
    ror r18
    lsr r19
    ror r18
    lsr r19
    ror r18
    ret
.Ltouch_state:
    mov r24,r16
    clr r25
    subi r24,lo8(-15936)
    sbci r25,hi8(-15936)
    jmp SpiReadByte0
.size Touch,.-Touch
#endif
