/* Native nibble HUD and the only two Atari palette bytes used by rendering. */
#include "joust_asm_offsets.h"
.section .text.JoustHudChar,"ax",@progbits
.global JoustHudChar
.type JoustHudChar,@function
JoustHudChar:
    lds r18,ram+JO_Temp5E
    mov r19,r18
    inc r19
    sts ram+JO_Temp5E,r19
    cpi r24,12
    brlo 1f
    subi r24,11
1:  ldi r30,lo8(ram+JO_HudDisplayStringBuffer)
    ldi r31,hi8(ram+JO_HudDisplayStringBuffer)
    lsr r18
    add r30,r18
    adc r31,r1
    ld r18,Z
    sbrc r19,0
    rjmp 2f
    swap r24
    andi r18,15
    rjmp 3f
2:  andi r18,240
3:  or r18,r24
    st Z,r18
    ret
.size JoustHudChar,.-JoustHudChar

.section .text.SetPlayersSpawnPalette,"ax",@progbits
.global SetPlayersSpawnPalette
SetPlayersSpawnPalette:
    ldi r22,0xa9
    ldi r20,0x1c
    rjmp .Lsave_ink
.section .text.SetPlayerSpawnInvulnerablePalette,"ax",@progbits
.global SetPlayerSpawnInvulnerablePalette
SetPlayerSpawnInvulnerablePalette:
    ldi r22,0x0d
    ldi r20,0x0d
    rjmp .Lsave_ink
.section .text.SetPlayerPaletteInRam,"ax",@progbits
.global SetPlayerPaletteInRam
SetPlayerPaletteInRam:
    cpi r24,2
    brsh .Lpalette_done
    ldi r22,0x1e
    ldi r20,0xbc
    rcall .Lsave_ink
    jmp UpdatePlayerLivesDisplayed
.section .text.joust_save_player_ink,"ax",@progbits
.Lsave_ink:
    cpi r24,2
    brsh .Lpalette_done
    tst r24
    breq 1f
    mov r22,r20
1:  ldi r30,lo8(ram+JO_P5C2_Ram)
    ldi r31,hi8(ram+JO_P5C2_Ram)
    add r30,r24
    adc r31,r1
    st Z,r22
.Lpalette_done:
    ret
