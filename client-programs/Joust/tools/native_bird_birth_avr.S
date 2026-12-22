/* Birth animation/setup. Saved registers retain C locals across callbacks;
 * all callback-visible RAM reads stay in their original order. No new SRAM. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro BBLOAD reg,offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
    add r30,r16
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.macro BBSTORE reg,offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
    add r30,r16
    adc r31,r1
    JP_STORE \reg,\offset
.endm
.macro BBTABLE reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.section .text.FinalizeBirdSpawnAndSetState,"ax",@progbits
.global FinalizeBirdSpawnAndSetState
.type FinalizeBirdSpawnAndSetState,@function
FinalizeBirdSpawnAndSetState:
    push r16
    mov r16,r24
    cpi r16,2
    brsh 1f
    ldi r24,0x0a
    call SilenceSFXIfPlaying
1:  ldi r18,4
    BBSTORE r18,JO_GameObjectState
    BBLOAD r18,JO_P0CurrentFire
    com r18
    BBSTORE r18,JO_P0FireDebounce
    BBSTORE r1,JO_GameObjectYVelocityLo
    BBSTORE r1,JO_GameObjectYVelocityHi
    mov r24,r16
    call SetPlayersSpawnPalette
    ldi r18,0x5c
    sts ram+JO_Temp60,r18
    ldi r18,0xba
    sts ram+JO_Temp61,r18
    BBTABLE r18,RiderPaletteAndWidthLUT,r16
    sts ram+JO_Temp62,r18
    BBTABLE r18,BirdPaletteAndWidthLUT,r16
    sts ram+JO_Temp63,r18
    mov r24,r16
    pop r16
    jmp UpdatePlatformDLWithSpawnedBirdGfx
.size FinalizeBirdSpawnAndSetState,.-FinalizeBirdSpawnAndSetState

.section .text.AdvanceSpawnAnimationState,"ax",@progbits
.global AdvanceSpawnAnimationState
.type AdvanceSpawnAnimationState,@function
AdvanceSpawnAnimationState:
    push r16
    mov r16,r24
    clr r18
    cpi r22,60
    brsh 1f
    BBTABLE r18,BirdSpawnInvulnAnimStateSequence_TypeB,r22
1:  BBSTORE r18,JO_BirdInvulnerable
    BBLOAD r18,JO_GameObjectHunterIndex
    inc r18
    st Z,r18
    pop r16
    ret
.size AdvanceSpawnAnimationState,.-AdvanceSpawnAnimationState

.section .text.BirdBorn1Processing,"ax",@progbits
.global BirdBorn1Processing
.type BirdBorn1Processing,@function
BirdBorn1Processing:
    push r14
    push r15
    push r16
    push r17
    mov r16,r24
    BBLOAD r18,JO_BirdInvulnerable
    dec r18
    st Z,r18
    sbrs r18,7
    rjmp .BBfalse
    BBLOAD r17,JO_GameObjectHunterIndex
    ldi r18,7
    cpi r17,60
    brsh 1f
    BBTABLE r18,BirdSpawnInvulnAnimStateSequence_TypeA,r17
1:  mov r14,r18
    tst r18
    brne .BBstate1
    BBLOAD r18,JO_GameObjectYCoordHi
    dec r18
    st Z,r18
    rjmp .BBadvance
.BBstate1:
    cpi r18,1
    brne .BBcontrol
    cpi r16,2
    brlo 1f
    sts ram+JO_EnemyIsSpawning,r1
    rjmp .BBfinalfalse
1:  ldi r24,0x0a
    call ScheduleSFX
    rjmp .BBadvance
.BBcontrol:
    BBLOAD r18,JO_P0CurrentFire
    sbrs r18,7
    rjmp .BBexit
    lds r18,ram+JO_SWCHA
    cpi r16,1
    brne 1f
    swap r18
1:  andi r18,0xf0
    cpi r18,0xf0
    breq 9f
    rjmp .BBexit
9:
    mov r18,r14
    cpi r18,2
    brsh 9f
    rjmp .BBfinalfalse
9:
    cpi r18,7
    brlo 9f
    rjmp .BBfinalfalse
9:
    BBTABLE r15,RiderPaletteAndWidthLUT,r16
    mov r24,r16
    cpi r18,3
    brne 2f
    call SetPlayerPaletteInRam
    rjmp .BBdisplay
2:  cpi r18,5
    brne 3f
    call SetPlayersSpawnPalette
    rjmp .BBdisplay
3:  call SetPlayerSpawnInvulnerablePalette
.BBdisplay:
    ldi r18,0x9c
    ldi r19,0xba
    mov r20,r15
    mov r21,r14
    cpi r21,2
    brne 1f
    ldi r20,0x7e
1:  cpi r21,4
    brne 2f
    ldi r18,0x7c
    BBTABLE r19,SpawnRiderPaletteAndWidthLUT,r16
    rjmp 3f
2:  cpi r21,6
    brne 4f
    ldi r18,0x5c
3:  BBTABLE r20,BirdPaletteAndWidthLUT,r16
4:  sts ram+JO_Temp60,r18
    sts ram+JO_Temp61,r19
    sts ram+JO_Temp62,r20
    BBTABLE r18,BirdPaletteAndWidthLUT,r16
    sts ram+JO_Temp63,r18
    mov r24,r16
    call UpdatePlatformDLWithSpawnedBirdGfx
.BBadvance:
    mov r24,r16
    mov r22,r17
    call AdvanceSpawnAnimationState
    rjmp .BBfalse
.BBexit:
    mov r24,r16
    call FinalizeBirdSpawnAndSetState
    cpi r16,2
    ldi r24,0
    brsh .BBreturn
    ldi r24,1
    rjmp .BBreturn
.BBfinalfalse:
    mov r24,r16
    call FinalizeBirdSpawnAndSetState
.BBfalse:
    clr r24
.BBreturn:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size BirdBorn1Processing,.-BirdBorn1Processing

.section .text.BirdBorn2Processing,"ax",@progbits
.global BirdBorn2Processing
.type BirdBorn2Processing,@function
BirdBorn2Processing:
    push r16
    mov r16,r24
    cpi r16,2
    brlo .BBlives
    lds r18,ram+JO_EnemyIsSpawning
    lds r19,ram+JO_PterryState1
    or r18,r19
    lds r19,ram+JO_PterryState2
    or r18,r19
    lds r19,ram+JO_PterryState3
    or r18,r19
    breq 9f
    rjmp .BBdone2
9:
    rjmp .BBsearch
.BBlives:
    BBLOAD r18,JO_P0Lives
    sbrc r18,7
    rjmp .BBdone2
.BBsearch:
    call SpawnPointSafetyCheck
    lds r18,ram+JO_Temp60
    sbrc r18,7
    rjmp .BBdone2
    cpi r16,2
    brlo 1f
    ldi r19,1
    sts ram+JO_EnemyIsSpawning,r19
1:  ldi r19,1
    BBSTORE r19,JO_GameObjectAlive
    BBSTORE r18,JO_GameObjectSpawnPlatformIndex
    andi r18,3
    BBTABLE r19,PlayerRespawnX,r18
    BBSTORE r19,JO_GameObjectXCoordHi
    BBTABLE r19,PlayerRespawnY,r18
    BBSTORE r19,JO_GameObjectYCoordHi
    ldi r18,6
    BBSTORE r18,JO_GameObjectState
    BBSTORE r1,JO_GameObjectInAir
    BBSTORE r1,JO_GameObjectHunterIndex
    BBSTORE r1,JO_GameObjectXVelocity
    BBSTORE r1,JO_BirdInvulnerable
    BBTABLE r24,BirdBornSFXType,r16
    call ScheduleSFX
    mov r24,r16
    call SetPlayerPaletteInRam
    BBTABLE r18,SpawnPlatformPaletteAndWidthLUT,r16
    sts ram+JO_Temp60,r18
    BBTABLE r18,SpawnRiderPaletteAndWidthLUT,r16
    sts ram+JO_Temp61,r18
    BBTABLE r18,SpawnBirdPaletteAndWidthLUT,r16
    sts ram+JO_Temp62,r18
    sts ram+JO_Temp63,r18
    mov r24,r16
    pop r16
    jmp UpdatePlatformDLWithSpawnedBirdGfx
.BBdone2:
    pop r16
    ret
.size BirdBorn2Processing,.-BirdBorn2Processing

#ifdef JOUST_ASM_SPAWN_SHADOW
/* Birth callers pass bird slots 0..9. Build-time layout checks keep these
 * arrays and both bytes of every selected display-list patch contiguous. */
.section .text.UpdatePlatformDLWithSpawnedBirdGfx,"ax",@progbits
.global UpdatePlatformDLWithSpawnedBirdGfx
.type UpdatePlatformDLWithSpawnedBirdGfx,@function
UpdatePlatformDLWithSpawnedBirdGfx:
    ldi r30,lo8(ram+JO_GameObjectSpawnPlatformIndex)
    ldi r31,hi8(ram+JO_GameObjectSpawnPlatformIndex)
    add r30,r24
    adc r31,r1
    ld r18,Z
    andi r18,3
    lsl r18
    lsl r18
    BBTABLE r26,.Lspawn_shadow,r18
    adiw r30,1
    lpm r27,Z+
    lpm r18,Z+
    sts ram+JO_Temp5E,r18
    lpm r18,Z
    sts ram+JO_Temp5F,r18
    lds r18,ram+JO_Temp60
    adiw r26,1
    st X,r18
    lds r18,ram+JO_Temp61
    st -X,r18
    ldi r30,lo8(ram+JO_RiderObjectPaletteAndWidth)
    ldi r31,hi8(ram+JO_RiderObjectPaletteAndWidth)
    add r30,r24
    adc r31,r1
    lds r18,ram+JO_Temp62
    st Z,r18
    ldi r30,lo8(ram+JO_BirdObjectPaletteAndWidth)
    ldi r31,hi8(ram+JO_BirdObjectPaletteAndWidth)
    add r30,r24
    adc r31,r1
    lds r18,ram+JO_Temp63
    st Z,r18
    ldi r18,1
    sts ram+JO_RenderListDirty,r18
    ret
.size UpdatePlatformDLWithSpawnedBirdGfx,.-UpdatePlatformDLWithSpawnedBirdGfx

.section .progmem.data.JoustSpawnShadow,"a",@progbits
.Lspawn_shadow:
    .word ram+JO_SpawnPatch0,JO_SpawnPatchAddress0
    .word ram+JO_SpawnPatch1,JO_SpawnPatchAddress1
    .word ram+JO_SpawnPatch2,JO_SpawnPatchAddress2
    .word ram+JO_SpawnPatch3,JO_SpawnPatchAddress3
#endif
