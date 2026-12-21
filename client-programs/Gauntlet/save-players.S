#include <avr/io.h>
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.SaveSelect,"ax",@progbits
.global SaveSelect
.type SaveSelect,@function
SaveSelect:
    call SaveStageRead
    ldi r30,lo8(s240_workspace+512)
    ldi r31,hi8(s240_workspace+512)
    ld r24,Z+
    sts gauntlet_level,r24
    ld r24,Z+
    sts player_count,r24
    ld r24,Z
    sts player_class,r24
    ldd r24,Z+9
    sts other+28,r24
    ldi r24,1
    sts save_pending,r24
    ret
.size SaveSelect,.-SaveSelect
.section .text.SaveApply,"ax",@progbits
.global SaveApply
.type SaveApply,@function
SaveApply:
    lds r24,save_pending
    cpi r24,1
    breq 1f
    ret
1:  call SaveStageRead
#if GAUNTLET_UZENET
    lds r24,gauntlet_online
    tst r24
    breq 2f
    lds r24,player_count
    dec r24
    lsl r24
2:  sts save_pending,r24
#else
    sts save_pending,r1
#endif
    lds r24,s240_workspace+532
    sts password_key,r24
    lds r24,s240_workspace+533
    sts password_key+1,r24
    ldi r24,1
    ldi r22,lo8(s240_workspace+514)
    ldi r23,hi8(s240_workspace+514)
    call SavePlayers
    lds r24,save_pending
    lsr r24
    cpse r24,r1
    sts player_count,r24
1:  ret
.size SaveApply,.-SaveApply
.section .text.SaveStageRead,"ax",@progbits
.global SaveStageRead
.type SaveStageRead,@function
SaveStageRead:
    ldi r24,lo8(130560)
    ldi r25,hi8(130560)
    ldi r22,lo8(s240_workspace+512)
    ldi r23,hi8(s240_workspace+512)
    ldi r20,22
    jmp SpiReadSmall1
.size SaveStageRead,.-SaveStageRead
.section .text.SaveAccess,"ax",@progbits
.global SaveAccess
.type SaveAccess,@function
/* r12 mode, r13 selected copy (255=none), r14 generation, r15 first
 * sector, r16 empty-byte AND, r17 slot, r28 scan copy. */
SaveAccess:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Laccess_start))
    ldi r31,hi8(pm(.Laccess_start))
    jmp __prologue_saves__+20
.Laccess_start:
    cpi r24,3
    brlo 1f
    rjmp .Laccess_error
1:  mov r17,r24
    mov r15,r24
    lsl r15
    mov r12,r22
    ser r16
    mov r13,r16
    clr r14
    clr r28
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    rjmp .Laccess_error
1:  ldi r24,11
    call BootFsOpen
    tst r24
    breq .Laccess_scan
    rjmp .Laccess_error
.Laccess_scan:
    mov r24,r28
    rcall .Laccess_seek
    tst r24
    breq 1f
    rjmp .Laccess_error
1:  call BootFsReadSector
    tst r24
    breq 1f
    rjmp .Laccess_error
1:  mov r24,r17
    call SaveValid
    tst r24
    breq .Laccess_empty
    mov r24,r13
    cpi r24,255
    breq .Laccess_newest
    lds r24,s240_lut+5
    sub r24,r14
    cp r1,r24
    brge .Laccess_empty
.Laccess_newest:
    mov r13,r28
    lds r14,s240_lut+5
    ldi r24,lo8(130560)
    ldi r25,hi8(130560)
    ldi r22,lo8(s240_lut+6)
    ldi r23,hi8(s240_lut+6)
    ldi r20,22
    call SpiWriteSmall1
.Laccess_empty:
    ldi r30,lo8(s240_lut)
    ldi r31,hi8(s240_lut)
1:  ld r24,Z+
    and r16,r24
    cpi r31,hi8(s240_lut+512)
    brne 1b
    inc r28
    cpi r28,2
    brne .Laccess_scan
    tst r12
    brne .Laccess_write
    mov r24,r13
    cpi r24,255
    breq 1f
    rjmp .Laccess_good
1:
    clr r24
    cpi r16,255
    brne 1f
    inc r24
1:  rjmp .Laccess_return
.Laccess_write:
    /* 255 (no record) -> 0; valid copies 0/1 -> 1/0. */
    mov r24,r13
    inc r24
    andi r24,1
    rcall .Laccess_seek
    tst r24
    breq 1f
    rjmp .Laccess_error
1:  ldi r26,lo8(s240_lut)
    ldi r27,hi8(s240_lut)
1:  st X+,r1
    cpi r27,hi8(s240_lut+512)
    brne 1b
    ldi r26,lo8(s240_lut)
    ldi r27,hi8(s240_lut)
    ldi r24,'G'
    st X+,r24
    ldi r24,'S'
    st X+,r24
    ldi r24,'V'
    st X+,r24
    ldi r24,'1'
    st X+,r24
    st X+,r17
    inc r14
    st X+,r14
    lds r24,gauntlet_level
    st X+,r24
    lds r24,player_count
    st X,r24
    clr r24
    ldi r22,lo8(s240_lut+8)
    ldi r23,hi8(s240_lut+8)
    call SavePlayers
    lds r24,password_key
    sts s240_lut+26,r24
    lds r24,password_key+1
    sts s240_lut+27,r24
    rcall .Lsave_crc
    sts s240_lut+510,r24
    sts s240_lut+511,r25
    call BootFsWriteSector
    tst r24
    brne .Laccess_error
    call BootFsReadSector
    tst r24
    brne .Laccess_error
    mov r24,r17
    call SaveValid
    tst r24
    breq .Laccess_error
    lds r24,s240_lut+5
    cp r24,r14
    brne .Laccess_error
.Laccess_good:
    ldi r24,2
    rjmp .Laccess_return
.Laccess_error:
    clr r24
.Laccess_return:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,8
    jmp __epilogue_restores__+20
.Laccess_seek:
    add r24,r15
    lsl r24
    mov r23,r24
    clr r22
    clr r24
    clr r25
    jmp pf_lseek
.size SaveAccess,.-SaveAccess
.section .text.SaveValid,"ax",@progbits
.global SaveValid
.type SaveValid,@function
SaveValid:
    ldi r26,lo8(s240_lut)
    ldi r27,hi8(s240_lut)
    ldi r30,lo8(save_magic)
    ldi r31,hi8(save_magic)
    ldi r18,4
1:  ld r19,X+
    lpm r20,Z+
    cp r19,r20
    brne .Linvalid
    dec r18
    brne 1b
    ld r19,X
    cp r19,r24
    brne .Linvalid
    ldi r30,lo8(s240_lut)
    ldi r31,hi8(s240_lut)
    ldd r19,Z+6
    cpi r19,100
    brsh .Linvalid
    ldd r19,Z+7
    dec r19
    cpi r19,2
    brsh .Linvalid
    ldd r19,Z+8
    ldd r20,Z+17
    or r19,r20
    andi r19,252
    brne .Linvalid
    rcall .Lsave_crc
    lds r18,s240_lut+510
    lds r19,s240_lut+511
    cp r24,r18
    cpc r25,r19
    brne .Linvalid
    ldi r24,1
    ret
.Linvalid:
    clr r24
    ret
.size SaveValid,.-SaveValid
.Lsave_crc:
    ldi r22,lo8(s240_lut)
    ldi r23,hi8(s240_lut)
    ldi r24,255
    ldi r25,255
    ldi r20,254
    ldi r21,1
    jmp BlockCrc
.section .text.SavePlayers,"ax",@progbits
.global SavePlayers
.type SavePlayers,@function
SavePlayers:
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    movw r28,r22
    ldi r17,2
.Lsave_hero:
    ldi r30,lo8(.Lsave_fields)
    ldi r31,hi8(.Lsave_fields)
    ldi r18,9
1:  lpm r26,Z+
    lpm r27,Z+
    tst r16
    breq 2f
    ld r24,Y+
    st X,r24
    rjmp 3f
2:  ld r24,X
    st Y+,r24
3:  dec r18
    brne 1b
    /* SaveApply follows MonstersInit, which clears temporary effects. */
    call PlayerSwap
    dec r17
    brne .Lsave_hero
    tst r16
    breq .Lsave_done
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    ldi r24,0
    brne 1f
    inc r24
1:  lds r25,player_count
    cpi r25,2
    brne 2f
    lds r18,other+4
    lds r19,other+5
    or r18,r19
    brne 2f
    ori r24,2
2:  sts dead_players,r24
.Lsave_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size SavePlayers,.-SavePlayers
.section .progmem.data.save_fields,"a",@progbits
.Lsave_fields:
.word player_class,player_rank,player_health,player_health+1
.word player_treasure,player_treasure+1,player_keys,player_bombs,player_upgrades
#endif

#if GAUNTLET_BL5 && GAUNTLET_UZENET && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.SaveWait,"ax",@progbits
.global SaveWait
.type SaveWait,@function
SaveWait:
    ldi r30,lo8(.Lcheckpoint_wait)
    ldi r31,hi8(.Lcheckpoint_wait)
    ldi r26,lo8(serial)
    ldi r27,hi8(serial)
    ldi r18,11
1:  lpm r24,Z+
    st X+,r24
    dec r18
    brne 1b
    ldi r24,lo8(serial)
    ldi r25,hi8(serial)
    ldi r22,11
    jmp LinkJoined
.size SaveWait,.-SaveWait
.section .progmem.data.checkpoint_wait,"a",@progbits
.Lcheckpoint_wait: .ascii "WAIT PLAYER"
#endif
