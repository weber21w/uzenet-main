#include "nes-cache.h"
#include "ending_data.h"
#if GAUNTLET_COLOR_WORDS
#include <avr/io.h>
.section .text.ClearColorPictureFlag,"ax",@progbits
.global ClearColorPictureFlag
.type ClearColorPictureFlag,@function
ClearColorPictureFlag:
    in r18,_SFR_IO_ADDR(SREG)
    cli
    lds r24,sync_flags
    andi r24,251
    sts sync_flags,r24
    out _SFR_IO_ADDR(SREG),r18
    ret
.size ClearColorPictureFlag,.-ClearColorPictureFlag
#endif
/* Two 27-byte bursts per line share the HUD scratch row. Frame r24,
 * encoded strip stride r22, destination address r20. No persistent SRAM. */
.section .text.SceneScroll,"ax",@progbits
.global SceneScroll
.type SceneScroll,@function
SceneScroll:
    push r16
    push r17
    push r28
    push r29
    movw r28,r22
    movw r16,r20
    ldi r18,1
    sts s240_busy,r18
    mov r18,r24
    andi r18,3
    mov r0,r18
    lsr r25
    ror r24
    lsr r25
    ror r24
    movw r30,r24
    subi r30,lo8(-17077)
    sbci r31,hi8(-17077)
    movw r18,r28
    .rept 3
    lsl r18
    rol r19
    .endr
1:  tst r0
    breq 2f
    add r30,r18
    adc r31,r19
    dec r0
    rjmp 1b
2:  ldi r18,16
    mov r0,r18
    ldi r20,lo8(s240_hud_map)
    ldi r21,hi8(s240_hud_map)
3:  movw r22,r30
    clr r24
    ldi r18,27
    clr r19
    call SpiRamReadInto
    movw r22,r16
    clr r24
    ldi r18,27
    clr r19
    call SpiRamWriteFrom
    adiw r30,27
    subi r16,lo8(-27)
    sbci r17,hi8(-27)
    dec r0
    breq 4f
    sbrc r0,0
    rjmp 3b
    sbiw r30,54
    add r30,r28
    adc r31,r29
    subi r16,lo8(-8)
    sbci r17,hi8(-8)
    rjmp 3b
4:  sts s240_busy,r1
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size SceneScroll,.-SceneScroll
#if !GAUNTLET_TAS_COMPAT
#if !GAUNTLET_C_REFERENCE
.section .text.PlayerClass,"ax",@progbits
.global PlayerClass
.type PlayerClass,@function
PlayerClass:
    tst r24
    brne 1f
    lds r24,player_class
    ret
1:  dec r24
    swap r24
    ldi r30,lo8(other+11)
    ldi r31,hi8(other+11)
    add r30,r24
    adc r31,r1
    ld r24,Z
    ret
.size PlayerClass,.-PlayerClass

.section .text.PlayerSetClass,"ax",@progbits
.global PlayerSetClass
.type PlayerSetClass,@function
PlayerSetClass:
    andi r22,3
    tst r24
    brne 1f
    sts player_class,r22
    ret
1:  dec r24
    swap r24
    ldi r30,lo8(other+11)
    ldi r31,hi8(other+11)
    add r30,r24
    adc r31,r1
    st Z,r22
    ret
.size PlayerSetClass,.-PlayerSetClass

.section .text.PlayerJoinClass,"ax",@progbits
.global PlayerJoinClass
.type PlayerJoinClass,@function
/* slot r24 (1..3), hero r22 (0..3). */
PlayerJoinClass:
    push r16
    andi r22,3
    dec r24
    swap r24
    mov r16,r24
    ldi r30,lo8(other+11)
    ldi r31,hi8(other+11)
    add r30,r16
    adc r31,r1
    st Z,r22
#if GAUNTLET_TEST_PRESET
    ldi r24,lo8(9999)
    ldi r25,hi8(9999)
#else
    mov r24,r22
    clr r22
    call HeroHealth
#endif
    ldi r30,lo8(other+4)
    ldi r31,hi8(other+4)
    add r30,r16
    adc r31,r1
    st Z+,r24
    st Z,r25
    pop r16
    ret
.size PlayerJoinClass,.-PlayerJoinClass

.section .text.PlayerJoin,"ax",@progbits
.global PlayerJoin
.type PlayerJoin,@function
/* slot r24 (1..3): zero hot SRAM + cold SPI context, copy P0 spawn, set hero/HP,
 * set player_mask bit and recompute player_count. */
PlayerJoin:
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    dec r24
    swap r24
    mov r17,r24
    ldi r28,lo8(other)
    ldi r29,hi8(other)
    add r28,r17
    adc r29,r1
    ldd r18,Y+11
    push r18
    movw r30,r28
    ldi r25,16
1:  st Z+,r1
    dec r25
    brne 1b
    mov r24,r17
    ori r24,lo8(129408-65536)
    ldi r25,hi8(129408-65536)
    ldi r22,16
    call SpiClear1
    lds r24,player_px
    lds r25,player_px+1
    st Y,r24
    std Y+1,r25
    lds r24,player_py
    lds r25,player_py+1
    std Y+2,r24
    std Y+3,r25
    lds r24,player_x
    std Y+6,r24
    lds r24,player_y
    std Y+7,r24
    pop r22
    mov r24,r16
    call PlayerJoinClass
    mov r24,r16
    call GameBit
    lds r25,player_mask
    or r25,r24
    sts player_mask,r25
    /* Recompute player_count = popcount(player_mask). */
    clr r24
2:  lsr r25
    adc r24,r1
    tst r25
    brne 2b
    sts player_count,r24
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size PlayerJoin,.-PlayerJoin

.section .text.ReadPlayerPads,"ax",@progbits
.global ReadPlayerPads
.type ReadPlayerPads,@function
/* Populate player_buttons[0..3] from hardware joypads 0..1; slots 2..3 are
 * zeroed stubs ready for future SNES/Uzebox multitap support. */
ReadPlayerPads:
    lds r24,joypad1_status_lo
    lds r25,joypad1_status_lo+1
    sts player_buttons,r24
    sts player_buttons+1,r25
    lds r24,joypad2_status_lo
    lds r25,joypad2_status_lo+1
    sts player_buttons+2,r24
    sts player_buttons+3,r25
    sts player_buttons+4,r1
    sts player_buttons+5,r1
    sts player_buttons+6,r1
    sts player_buttons+7,r1
    ret
.size ReadPlayerPads,.-ReadPlayerPads
#endif
.section .text.DrawPlayerView,"ax",@progbits
.global DrawPlayerView
.type DrawPlayerView,@function
DrawPlayerView:
    call PlayerViewSwap
#if GAUNTLET_COLOR_WORDS
    call FullColorWordSceneRefresh
#elif GAUNTLET_FULL_COLOR
    call FullColorSceneRefresh
#else
    call Prepare
    call PlayerSpritesDraw
#endif
    jmp PlayerViewSwap
.size DrawPlayerView,.-DrawPlayerView
.section .text.PlayerViewSwap,"ax",@progbits
.global PlayerViewSwap
.type PlayerViewSwap,@function
PlayerViewSwap:
    lds r24,view_player
    jmp PlayerSwap
.size PlayerViewSwap,.-PlayerViewSwap
.section .text.ResetSpriteCache,"ax",@progbits
.global ResetSpriteCache
.type ResetSpriteCache,@function
ResetSpriteCache:
    sts sprite_count,r1
    sts hud_valid,r1
    ldi r24,1
    sts pair_lut_dirty,r24
    ldi r24,64
    sts nes_cache_prefix,r24
    sts nes_cache_low_prefix,r24
    ldi r24,0x3f
    sts fireball_active_mask,r24
    ldi r24,255
    sts cached_x,r24
    sts cached_y,r24
    ret
.size ResetSpriteCache,.-ResetSpriteCache
.section .text.PresentScreen,"ax",@progbits
.global PresentScreen
.type PresentScreen,@function
PresentScreen:
#if GAUNTLET_COLOR_WORDS
    lds r18,s240_error
    tst r18
    breq 8f
    ret
8:
#endif
    lds r18,sync_phase
    tst r18
    brne PresentScreen
    call SetRenderingParameters
    call ClearVsyncFlag
    call WaitFrame
    ldi r24,1
    sts s240_enabled,r24
    ret
.size PresentScreen,.-PresentScreen
.section .text.ActorViewport,"ax",@progbits
.global ActorViewport
.type ActorViewport,@function
/* side r24: 0 = primary, 1..3 = other[(side - 1) * 16]. Read the same
 * position fields as a full PlayerSwap pair, without modifying any context. */
ActorViewport:
    tst r24
    brne .Lviewport_other
    lds r19,player_enabled
    ldi r30,lo8(player_px)
    ldi r31,hi8(player_px)
    tst r19
    brne .Lviewport_read
    ldi r30,lo8(s240_x)
    ldi r31,hi8(s240_x)
    rjmp .Lviewport_read
.Lviewport_other:
    lds r19,player_enabled
    dec r24
    swap r24
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r24
    adc r31,r1
.Lviewport_read:
    ld r24,Z+
    ld r25,Z+
    ld r22,Z+
    ld r23,Z
    lsr r25
    ror r24
    lsr r23
    ror r22
    tst r19
    breq .Lviewport_store
    subi r24,61
    sbci r25,0
    subi r22,61
    sbci r23,0
    lds r19,s240_cache+NES_CACHE_ZERO+52
    sbrc r19,5
    rjmp .Lviewport_y
    sbrs r25,7
    rjmp .Lviewport_x_positive
    clr r24
    clr r25
.Lviewport_x_positive:
    cpi r24,137
    cpc r25,r1
    brlo .Lviewport_y
    ldi r24,136
.Lviewport_y:
    sbrs r23,7
    rjmp .Lviewport_y_positive
    clr r22
    clr r23
.Lviewport_y_positive:
    cpi r22,114
    cpc r23,r1
    brlo .Lviewport_store
    ldi r22,113
.Lviewport_store:
    sts s240_cache+NES_CACHE_ZERO+56,r24
    sts s240_cache+NES_CACHE_ZERO+9,r22
    ret
.size ActorViewport,.-ActorViewport

.section .text.ShotReserve,"ax",@progbits
.global ShotReserve
.type ShotReserve,@function
/* Publication/empty pass: two lines; three per live player shot (with fast
 * ComposeProjRow + fused ReadExpandSpriteTile); six per enemy drawing slot.
 * Enemy budget is one in co-op, two in single player. */
ShotReserve:
    ldi r24,2
    lds r18,shots+5
    cpse r18,r1
    subi r24,-3
    lds r18,shots+11
    cpse r18,r1
    subi r24,-3
    lds r18,shots+17
    cpse r18,r1
    subi r24,-3
    lds r18,shots+23
    cpse r18,r1
    subi r24,-3
    lds r18,render_enemy_shots
    tst r18
    breq .Lshot_reserve_done
    subi r24,-6
    lds r18,player_count
    cpi r18,1
    brne .Lshot_reserve_done
    subi r24,-6
.Lshot_reserve_done:
    ret
.size ShotReserve,.-ShotReserve

.section .text.PlayerHurt,"ax",@progbits
.global PlayerHurt
.type PlayerHurt,@function
PlayerHurt:
    ldi r24,1
    lds r18,player_invulnerable
    cpse r18,r1
    ret
    lds r18,player_health
    lds r19,player_health+1
    or r18,r19
    breq .Lhurt_done
    clr r24
.Lhurt_done:
    ret
.size PlayerHurt,.-PlayerHurt

#endif
#if !GAUNTLET_TAS_COMPAT
.section .text.WaitFrame,"ax",@progbits
.global WaitFrame
.type WaitFrame,@function
WaitFrame:
1:  lds r18,sync_flags
    sbrs r18,0
    rjmp 1b
    jmp ClearVsyncFlag
.size WaitFrame,.-WaitFrame
#endif
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
#include <avr/io.h>
/* Modal frame admission is identical to RouteTick's C reference. Read the
 * kernel's latched 16-bit game masks directly, including logical A at bit 8. */
.section .text.RouteTick,"ax",@progbits
.global RouteTick
.type RouteTick,@function
RouteTick:
    push r17
    mov r17,r24
.Lroute_tick_wait:
    call WaitFrame
    call ReadPlayerPads
    lds r24,link_state
    cpi r24,3
    brne .Lroute_tick_clock
    ldi r24,lo8(player_buttons)
    ldi r25,hi8(player_buttons)
    call LinkTick
    tst r24
    breq .Lroute_tick_wait
.Lroute_tick_clock:
    cpi r17,2
    breq .Lroute_tick_buttons
    cpi r17,4
    brsh .Lroute_tick_buttons
    ldi r30,lo8(game_frame)
    ldi r31,hi8(game_frame)
    cpi r17,1
    brne 1f
    ldi r30,lo8(room_frames)
    ldi r31,hi8(room_frames)
1:  ld r24,Z+
    ld r25,Z
    tst r17
    breq 2f
    sbiw r24,0
    breq 3f
    sbiw r24,1
    rjmp 3f
2:  adiw r24,1
3:  st Z,r25
    st -Z,r24
    sts game_frame,r24
    sts game_frame+1,r25
.Lroute_tick_buttons:
    ldi r30,lo8(player_buttons)
    ldi r31,hi8(player_buttons)
    clr r24
    clr r25
    ldi r18,4
1:  ld r20,Z+
    ld r21,Z+
    or r24,r20
    or r25,r21
    dec r18
    brne 1b
    pop r17
    ret
.size RouteTick,.-RouteTick
#endif

