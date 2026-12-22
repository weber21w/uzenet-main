/* Boot the native renderer after the private kernel's CRT startup. */
#include "defines.h"

.macro sprite_bank number,table
    ldi r24,\number
    ldi r22,lo8(\table)
    ldi r23,hi8(\table)
    call SetSpritesTileBank
.endm
.macro boot_palette
    ldi r24,lo8(JoustUzeboxMode13Palette)
    ldi r25,hi8(JoustUzeboxMode13Palette)
    ldi r22,MAX_PALETTE_COLORS
    call SetPalette
.endm

.section .text.startup.main,"ax",@progbits
.global main
.type main,@function
main:
    ldi r24,lo8(JoustUzeboxTileBankBg)
    ldi r25,hi8(JoustUzeboxTileBankBg)
    call SetTileTable
    sprite_bank 0,JoustUzeboxTileBankActors
    sprite_bank 1,JoustUzeboxTileBankRidersEggs
    sprite_bank 2,JoustUzeboxTileBankLargeEffects
    sprite_bank 3,JoustUzeboxTileBankHud
    boot_palette
#if JOUST_SAMPLE_AUDIO
    call JoustAudio_Init
    /* Startup progress borrows the first four palette entries. */
    boot_palette
    lds r24,joust_audio_status
    tst r24
    breq .Lboot_game
    ldi r24,lo8(pm(JoustPutBackgroundTile))
    ldi r25,hi8(pm(JoustPutBackgroundTile))
    call JoustFrontend_BootError
    ldi r24,120
    clr r25
    call WaitVsync
    ldi r24,lo8(vram)
    ldi r25,hi8(vram)
    ldi r22,128
    clr r23
    ldi r20,lo8(VRAM_SIZE)
    ldi r21,hi8(VRAM_SIZE)
    call memset
#endif
.Lboot_game:
    sts joust_native_rotation,r1
    call ColdInit
#if WITH_UZENET
    call JoustNet_Init
#endif
    call JoustWaitFreshVsync
    jmp JoustNativeRun
.size main,.-main
