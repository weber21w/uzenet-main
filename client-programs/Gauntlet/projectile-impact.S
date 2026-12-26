#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT
.section .text.ShotFlags,"ax",@progbits
.global ShotFlags
ShotFlags:
    cpi r24,76
    brsh 2f
    mov r18,r24
    lsr r24
    clr r25
    subi r24,lo8(-(117746+2093))
    sbci r25,hi8(-(117746+2093))
    call SpiReadByte1
    sbrc r18,0
    swap r24
    andi r24,7
    ret
2:  clr r24
    ret

.section .text.ProjectileImpact,"ax",@progbits
.global ProjectileImpact
.type ProjectileImpact,@function
/* r12 slot, r13 amount, r14 effects, r15 shooter, r16 kind, r17 flags.
 * The original damage dispatch is shared with melee and enemy shots. */
ProjectileImpact:
    ldi r26,8
    clr r27
    ldi r30,lo8(pm(.Limpact_start))
    ldi r31,hi8(pm(.Limpact_start))
    jmp __prologue_saves__+20
.Limpact_start:
    dec r24
    mov r12,r24
    mov r13,r22
    mov r14,r20
    mov r15,r18
    ldi r25,4
    call NesReadSlow
    mov r16,r24
    call ShotFlags
    mov r17,r24
    sbrs r24,0
    rjmp .Limpact_pass
    mov r24,r12
    rcall .Limpact_record
    call Get
    ldd r18,Y+3
    subi r18,18
    cpi r18,10
    brsh 1f
    ldd r18,Y+5
    sbrc r18,7
    rjmp .Limpact_pass
1:  sbrs r17,1
    rjmp .Limpact_solid
    ldi r24,0x17
    call GameSound
    ldd r18,Y+3
    tst r18
    breq .Limpact_static
    mov r24,r12
    rcall .Limpact_record
    mov r20,r13
    call Damage
    rjmp .Limpact_damaged
.Limpact_static:
    cpi r16,4
    breq .Limpact_wall
    cpi r16,5
    brne .Limpact_potion
.Limpact_wall:
    mov r24,r12
    inc r24
    mov r22,r13
    call Reveal
    rjmp .Limpact_damaged
.Limpact_potion:
    cpi r16,51
    breq 1f
    subi r16,61
    cpi r16,9
    brsh .Limpact_erase
1:  ldi r18,4
    ldi r19,68
    mov r24,r15
    cpi r24,4
    brsh .Limpact_bomb
    lds r18,player_class
    lds r19,player_upgrades
    tst r24
    breq 2f
    dec r24
    swap r24
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r24
    adc r31,r1
    ldd r18,Z+11
    ldd r19,Z+12
2:  andi r19,8
    or r19,r18
    andi r18,3
    sbrc r19,3
    ori r18,4
    ori r19,68
.Limpact_bomb:
    sts bomb_class,r18
    sts bomb_cursor,r1
    sts s240_cache+NES_CACHE_ZERO+46,r1
    sts s240_cache+NES_CACHE_ZERO+4,r19
.Limpact_erase:
    mov r24,r12
    call EraseObject
.Limpact_damaged:
    ldi r24,1
    sbrc r14,4
    inc r24
    rjmp .Limpact_return
.Limpact_solid:
    sbrs r14,4
    rjmp .Limpact_reflect
    sbrc r17,2
    rjmp .Limpact_reflect
    cpi r16,24
    breq .Limpact_reflect
    mov r24,r12
    ldd r18,Y+3
    tst r18
    breq 1f
    rcall .Limpact_record
    call Remove
    rjmp 2f
1:  call EraseObject
2:  ldi r24,2
    rjmp .Limpact_return
.Limpact_reflect:
    ldi r24,1
    sbrc r14,2
    ldi r24,3
    rjmp .Limpact_return
.Limpact_pass:
    clr r24
.Limpact_return:
    adiw r28,8
    ldi r30,8
    jmp __epilogue_restores__+20
.Limpact_record:
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ret
.size ProjectileImpact,.-ProjectileImpact
#endif
