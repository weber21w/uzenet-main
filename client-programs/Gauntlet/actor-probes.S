#include "nes-cache.h"
#include <avr/io.h>
/* Foreground actor probes. Linked next to monsters.c to retain short calls. */
.section .text.ProjectileTerrainCell,"ax",@progbits
.global ProjectileTerrainCell
.type ProjectileTerrainCell,@function
/* tile X r24, Y r22. TerrainAt and its SPI reader preserve r20:r21,
 * so retain both coordinates without saving any C registers or a frame. */
ProjectileTerrainCell:
    mov r21,r24
    mov r20,r22
#if GAUNTLET_TAS_COMPAT
    call TerrainAt
#else
    call TerrainAt
#endif
    tst r24
    breq .Lprojectile_cell_done
    cpi r20,60
    brsh .Lprojectile_solid
    ldi r18,64
    mul r20,r18
    movw r22,r0
    clr r1
    add r22,r21
    adc r23,r1
    subi r22,lo8(-11840)
    sbci r23,hi8(-11840)
    clr r24
    call SpiRamReadU8
    tst r24
    breq .Lprojectile_solid
    cpi r24,129
    brsh .Lprojectile_solid
    dec r24
    ldi r25,4
    call NesReadSlow
    subi r24,4
    cpi r24,2
    brsh .Lprojectile_solid
    clr r24
    ret
.Lprojectile_solid:
    ldi r24,1
.Lprojectile_cell_done:
    ret
.size ProjectileTerrainCell,.-ProjectileTerrainCell

.section .text.ProjectileTerrain,"ax",@progbits
.global ProjectileTerrain
.type ProjectileTerrain,@function
/* Half-pixel X r24, Y r22. Current, top, left, top-left in the exact C
 * short-circuit order. Top subtraction wraps as a byte; left masks to 63. */
ProjectileTerrain:
    push r14
    push r15
    push r16
    push r17
    mov r14,r24
    mov r15,r22
    lsr r24
    lsr r24
    andi r24,62
    mov r16,r24
    lsr r22
    lsr r22
    andi r22,62
    mov r17,r22
#if GAUNTLET_TAS_COMPAT
    call ProjectileTerrainCell
#else
    call ProjectileTerrainCell
#endif
    tst r24
    brne .Lprojectile_done
    mov r24,r15
    andi r24,7
    brne .Lprojectile_left
    mov r24,r16
    mov r22,r17
    subi r22,2
#if GAUNTLET_TAS_COMPAT
    call ProjectileTerrainCell
#else
    call ProjectileTerrainCell
#endif
    tst r24
    brne .Lprojectile_done
.Lprojectile_left:
    mov r24,r14
    andi r24,7
    brne .Lprojectile_clear
    subi r16,2
    andi r16,63
    mov r24,r16
    mov r22,r17
#if GAUNTLET_TAS_COMPAT
    call ProjectileTerrainCell
#else
    call ProjectileTerrainCell
#endif
    tst r24
    brne .Lprojectile_done
    mov r24,r15
    andi r24,7
    brne .Lprojectile_clear
    mov r24,r16
    mov r22,r17
    subi r22,2
#if GAUNTLET_TAS_COMPAT
    call ProjectileTerrainCell
#else
    call ProjectileTerrainCell
#endif
    rjmp .Lprojectile_done
.Lprojectile_clear:
    clr r24
.Lprojectile_done:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size ProjectileTerrain,.-ProjectileTerrain

.section .text.NativeActor,"ax",@progbits
.global NativeActor
.type NativeActor,@function
/* entry r24, slot r22. Six saved registers, eight local Monster bytes.
 * r16 dispatch/second-player flag, r17 owner, r15:r14 other distance.
 * Select P2 only when alive and strictly nearer, retaining P1 on ties.
 * Normal gameplay must not fall back to a dead primary hero/death sack. */
NativeActor:
    ldi r26,8
    ldi r27,0
    ldi r30,lo8(pm(.Lnative_start))
    ldi r31,hi8(pm(.Lnative_start))
    jmp __prologue_saves__+24
.Lnative_start:
    mov r16,r24
    mov r17,r22
    rcall .Lnative_args
#if GAUNTLET_TAS_COMPAT
    call Get
#else
    call Get
#endif
    ldd r24,Y+3
    tst r24
    brne .Lnative_active
    rjmp .Lnative_done
.Lnative_active:
    lds r24,monster_work
    inc r24
    sts monster_work,r24
    cpi r16,2
    brne .Lnative_generator
    rcall .Lnative_args
#if GAUNTLET_TAS_COMPAT
    call BombActor
#else
    call BombActor
#endif
    rjmp .Lnative_done
.Lnative_generator:
    cpi r16,1
    brne .Lnative_target
    rcall .Lnative_args
#if GAUNTLET_TAS_COMPAT
    call Generate
#else
    call Generate
#endif
    rjmp .Lnative_done
.Lnative_target:
    clr r16
#if !GAUNTLET_TAS_COMPAT
    lds r24,player_enabled
    tst r24
    brne 1f
    rjmp .Lnative_move
1:
#endif
    lds r21,player_mask
    cpi r21,1
    brne .Lnative_multi
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    brne 1f
    rjmp .Lnative_done
1:  rjmp .Lnative_move
.Lnative_multi:
    ldi r16,255
    mov r20,r16
    mov r14,r16
    mov r15,r16
    clr r26
    ldi r30,lo8(other)
    ldi r31,hi8(other)
.Lnative_scan:
    lsr r21
    brcc .Lnative_next
    tst r26
    brne .Lnative_other
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    breq .Lnative_next
    lds r24,player_effects
    sbrc r24,0
    rjmp .Lnative_fallback
    lds r24,player_px
    lds r25,player_px+1
    lds r22,player_py
    lds r23,player_py+1
    rjmp .Lnative_eval
.Lnative_other:
    ldd r24,Z+4
    ldd r25,Z+5
    or r24,r25
    breq .Lnative_next
    ldd r24,Z+15
    sbrc r24,0
    rjmp .Lnative_fallback
    ld r24,Z
    ldd r25,Z+1
    ldd r22,Z+2
    ldd r23,Z+3
.Lnative_eval:
    rcall .Lnative_distance
    cpi r16,255
    breq .Lnative_pick
    cp r24,r14
    cpc r25,r15
    brsh .Lnative_next
.Lnative_pick:
    movw r14,r24
    mov r16,r26
    rjmp .Lnative_next
.Lnative_fallback:
    cpi r20,255
    brne .Lnative_next
    mov r20,r26
.Lnative_next:
    tst r26
    breq 1f
    adiw r30,16
1:  inc r26
    tst r21
    brne .Lnative_scan
    cpi r16,255
    brne 2f
    mov r16,r20
    cpi r16,255
    brne 2f
    rjmp .Lnative_done
2:  tst r16
    breq .Lnative_move
    mov r24,r16
#if GAUNTLET_TAS_COMPAT
    call PlayerSwap
#else
    call PlayerActorSwap
#endif
.Lnative_move:
    rcall .Lnative_args
    call Move
    tst r16
    breq .Lnative_done
    mov r24,r16
#if GAUNTLET_TAS_COMPAT
    call PlayerSwap
#else
    call PlayerActorSwap
#endif
.Lnative_done:
    adiw r28,8
    ldi r30,6
    jmp __epilogue_restores__+24
.Lnative_args:
    mov r24,r17
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ret
/* Word-distance calculation borrows the local actor coordinates directly.
 * Wrap and absolute-value behavior match the former signed-word C helper,
 * including -32768, followed by unsigned 16-bit sum wrapping. */
.Lnative_distance:
    ldd r18,Y+1
    ldi r19,8
    mul r18,r19
    sub r24,r0
    sbc r25,r1
    clr r1
    sbrs r25,7
    rjmp .Lnative_abs_x
    com r25
    neg r24
    sbci r25,255
.Lnative_abs_x:
    ldd r18,Y+2
    mul r18,r19
    sub r22,r0
    sbc r23,r1
    clr r1
    sbrs r23,7
    rjmp .Lnative_abs_y
    com r23
    neg r22
    sbci r23,255
.Lnative_abs_y:
    add r24,r22
    adc r25,r23
    ret
.size NativeActor,.-NativeActor

.section .text.BombActor,"ax",@progbits
.global BombActor
.type BombActor,@function
/* slot r24, Monster* r23:r22. Preserve the C table, branch and redraw rules. */
BombActor:
    push r16
    push r28
    push r29
    mov r16,r24
    movw r28,r22
    ldd r24,Y+2
    lds r19,bomb_class
    cpi r24,27
    brne .Lbomb_not_dragon
    mov r24,r16
    call DragonReset
    rjmp .Lbomb_done
.Lbomb_not_dragon:
    cpi r24,26
    brne .Lbomb_family
    cpi r19,5
    brlo .Lbomb_weak
    rjmp .Lbomb_kill
.Lbomb_weak:
    ldi r24,26
    ldi r18,1
    tst r19
    breq .Lbomb_transform
    ldi r24,22
    ldi r18,3
.Lbomb_transform:
    std Y+2,r24
    std Y+4,r18
    std Y+5,r1
    mov r24,r16
    movw r22,r28
#if GAUNTLET_TAS_COMPAT
    call Put
#else
    call Put
#endif
    ld r24,Y
    ldd r22,Y+1
    call LevelRestore
    rjmp .Lbomb_queue
.Lbomb_family:
    mov r18,r24
    subi r18,24
    cpi r18,2
    brsh .Lbomb_group
    rjmp .Lbomb_kill
.Lbomb_group:
    clr r18
    cpi r24,18
    breq .Lbomb_power
    inc r18
    subi r24,19
    cpi r24,5
    brlo .Lbomb_power
    inc r18
    subi r24,9
    cpi r24,3
    brlo .Lbomb_power
    inc r18
    subi r24,3
    cpi r24,15
    brsh .Lbomb_done
.Lbomb_power:
    ldi r24,4
    mul r19,r24
    movw r30,r0
    clr r1
    add r30,r18
    adc r31,r1
    subi r30,lo8(-(hero_potion_power))
    sbci r31,hi8(-(hero_potion_power))
    lpm r20,Z
    ldd r24,Y+4
    mov r19,r24
    andi r19,127
    cp r20,r19
    brsh .Lbomb_kill
    sub r24,r20
    std Y+4,r24
    cpi r18,2
    brlo .Lbomb_put
    ldd r24,Y+2
    sub r24,r20
    std Y+2,r24
.Lbomb_put:
    mov r24,r16
    movw r22,r28
#if GAUNTLET_TAS_COMPAT
    call Put
#else
    call Put
#endif
    ld r24,Y
    ldd r22,Y+1
    ldd r20,Y+2
    call LevelObject
.Lbomb_queue:
#if GAUNTLET_TAS_COMPAT
    call QueueDraw
#else
    call QueueDraw
#endif
    rjmp .Lbomb_done
.Lbomb_kill:
    mov r24,r16
    movw r22,r28
#if GAUNTLET_TAS_COMPAT
    call Remove
#else
    call Remove
#endif
#if GAUNTLET_DIAGNOSTICS
    lds r24,player_kills
    lds r25,player_kills+1
    adiw r24,1
    sts player_kills+1,r25
    sts player_kills,r24
#endif
.Lbomb_done:
    pop r29
    pop r28
    pop r16
    ret
.size BombActor,.-BombActor

.section .text.Generate,"ax",@progbits
.global Generate
.type Generate,@function
/* slot r24, Monster* r23:r22. Ten saved registers, eight local bytes.
 * r10 family, r11 remaining allowed bits, r12 direction/new actor,
 * r13 generator slot, r15:r14 generator, r16/r17 spawn X/Y.
 * Shifting the original mask visits exactly the prior bit7..bit0 order. */
Generate:
    ldi r26,8
    ldi r27,0
    ldi r30,lo8(pm(.Lgen_start))
    ldi r31,hi8(pm(.Lgen_start))
    jmp __prologue_saves__+16
.Lgen_start:
    mov r13,r24
    movw r14,r22
    lds r11,game_frame
    movw r30,r14
    ldd r24,Z+2
    call GeneratorFamily
    mov r10,r24
    ldi r24,7
    mov r12,r24
.Lgen_direction:
    lsl r11
    brcs .Lgen_probe
    rjmp .Lgen_next
.Lgen_probe:
    ldi r30,lo8(dx)
    ldi r31,hi8(dx)
    add r30,r12
    adc r31,r1
    lpm r24,Z
    lsl r24
    movw r30,r14
    ld r16,Z
    add r16,r24
    andi r16,63
    ldi r30,lo8(dy)
    ldi r31,hi8(dy)
    add r30,r12
    adc r31,r1
    lpm r24,Z
    lsl r24
    movw r30,r14
    ldd r17,Z+1
    add r17,r24
    sbrs r17,7
    rjmp .Lgen_y_positive
    subi r17,-60
    rjmp .Lgen_y_ready
.Lgen_y_positive:
    cpi r17,60
    brlo .Lgen_y_ready
    subi r17,60
.Lgen_y_ready:
    mov r24,r16
    mov r22,r17
#if GAUNTLET_TAS_COMPAT
    call TerrainAt
#else
    call TerrainAt
#endif
    tst r24
    breq .Lgen_column
    rjmp .Lgen_next
.Lgen_column:
    mov r24,r16
    lsr r24
    ldi r25,1
    call NesReadSlow
    mov r18,r17
    lsl r18
    lsl r18
    ldi r21,4
    sub r21,r18
.Lgen_object:
    cpi r24,128
    brsh .Lgen_free
    mov r19,r24
    ldi r25,5
    call NesReadSlow
    add r24,r21
    cpi r24,12
    brsh .Lgen_link
    rjmp .Lgen_next
.Lgen_link:
    mov r24,r19
    clr r25
    subi r24,lo8(-0x380)
    sbci r25,hi8(-0x380)
    call NesReadSlow
    rjmp .Lgen_object
.Lgen_free:
    /* Reject spawns on top of active P2/P3 heroes (not linked into actor slots 2/3). */
    lds r18,player_mask
    andi r18,12
    breq .Lgen_alloc
    ldi r30,lo8(other+16)
    ldi r31,hi8(other+16)
    mov r19,r16
    lsr r19
.Lgen_extra_p:
    sbrs r18,2
    rjmp .Lgen_extra_next
    ldd r24,Z+4
    ldd r25,Z+5
    or r24,r25
    breq .Lgen_extra_next
    ld r24,Z
    ldd r25,Z+1
    swap r24
    swap r25
    andi r24,15
    andi r25,240
    or r24,r25
    cp r24,r19
    brne .Lgen_extra_next
    ldd r24,Z+2
    ldd r25,Z+3
    lsr r25
    ror r24
    add r24,r21
    cpi r24,12
    brsh .Lgen_extra_next
    rjmp .Lgen_next
.Lgen_extra_next:
    adiw r30,16
    lsr r18
    cpi r18,4
    brsh .Lgen_extra_p
.Lgen_alloc:
    lds r19,s240_cache+NES_CACHE_ZERO+13
    sbrc r19,7
    rjmp .Lgen_next
    mov r24,r19
    clr r25
    subi r24,lo8(-0x380)
    sbci r25,hi8(-0x380)
    call NesReadSlow
    sbrc r24,7
    rjmp .Lgen_next
    /* Keep the final free record, exactly as NES generation does. */
    sts s240_cache+NES_CACHE_ZERO+13,r24
    mov r12,r19
    std Y+1,r16
    std Y+2,r17
    ldi r24,18
    add r24,r10
    std Y+3,r24
    std Y+4,r1
    movw r30,r14
    ldd r24,Z+4
    std Y+5,r24
    lds r24,monster_animation_phase
    ori r24,1
    std Y+6,r24
    ldi r24,16
    std Y+7,r24
    std Y+8,r1
    mov r24,r12
    movw r22,r28
    subi r22,-1
    sbci r23,-1
#if GAUNTLET_TAS_COMPAT
    call Put
#else
    call Put
#endif
    mov r24,r12
    mov r22,r16
#if GAUNTLET_TAS_COMPAT
    call ObjectInsert
#else
    call ObjectInsert
#endif
#if GAUNTLET_TAS_COMPAT
    call QueueDraw
#else
    call QueueDraw
#endif
    mov r24,r16
    mov r22,r17
    mov r20,r12
    inc r20
#if GAUNTLET_TAS_COMPAT
    call Occupy
#else
    call Occupy
#endif
    mov r24,r16
    mov r22,r17
    ldd r20,Y+3
    clr r18
    call LevelMonster
    lds r24,monster_active
    inc r24
    sts monster_active,r24
#if GAUNTLET_DIAGNOSTICS
    lds r24,monster_spawns
    lds r25,monster_spawns+1
    adiw r24,1
    sts monster_spawns+1,r25
    sts monster_spawns,r24
#endif

#if GAUNTLET_DIAGNOSTICS
    lds r24,monster_active
    lds r25,monster_peak
    cp r25,r24
    brsh .Lgen_cooldown
    sts monster_peak,r24
#endif
.Lgen_cooldown:
    movw r30,r14
    ldd r24,Z+2
    subi r24,34
    cpi r24,6
    brlo .Lgen_fast
    lds r17,s240_cache+NES_CACHE_ZERO+55
    mov r24,r10
    call GameBit
    and r24,r17
    breq .Lgen_fast
    ldi r22,128
    rjmp .Lgen_due
.Lgen_fast:
    ldi r22,64
    rjmp .Lgen_due
.Lgen_next:
    dec r12
    brmi .Lgen_failed
    rjmp .Lgen_direction
.Lgen_failed:
    clr r22
.Lgen_due:
    movw r30,r14
    std Z+6,r22
    std Z+7,r1
    mov r24,r13
    movw r22,r14
#if GAUNTLET_TAS_COMPAT
    call Put
#else
    call Put
#endif
    adiw r28,8
    ldi r30,10
    jmp __epilogue_restores__+16
.size Generate,.-Generate

.section .text.LobberAdvance,"ax",@progbits
.global LobberAdvance
.type LobberAdvance,@function
/* slot r24, normally 0..3. Raw SPI U8 calls only clobber r24:r25.
 * Keep the velocity pointer, byte offsets and carry-minus-sign delta in
 * caller-saved registers. Preserve each fraction write before position read. */
LobberAdvance:
#if !GAUNTLET_TAS_COMPAT
    /* All lobber fields ($25..$5e) are cached in NES_CACHE_LOB ($1f..$5e).
     * Mutate SRAM directly and mark nes_lob_dirty for bulk writeback. */
    mov r19,r24
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x25-0x1f))
    ldi r27,hi8(s240_cache+NES_CACHE_LOB+(0x25-0x1f))
    add r26,r19
    adc r27,r1
    ld r24,X
    ldi r30,lo8(lobber_velocity)
    ldi r31,hi8(lobber_velocity)
    add r30,r24
    adc r31,r1
    ldi r21,0x57-0x1f
    add r21,r19
    ldi r18,0x43-0x1f
    add r18,r19
    ldi r24,2
    mov r0,r24
.Llobber_axis:
    lpm r22,Z+
    adiw r30,31
    ldi r26,lo8(s240_cache+NES_CACHE_LOB)
    ldi r27,hi8(s240_cache+NES_CACHE_LOB)
    add r26,r21
    adc r27,r1
    ld r24,X
    mov r20,r22
    andi r20,254
    add r20,r24
    clr r25
    adc r25,r1
    sbrc r22,0
    dec r25
    st X,r20
    ldi r26,lo8(s240_cache+NES_CACHE_LOB)
    ldi r27,hi8(s240_cache+NES_CACHE_LOB)
    add r26,r18
    adc r27,r1
    ld r24,X
    add r24,r25
    st X,r24
    subi r21,-4
    subi r18,-10
    dec r0
    brne .Llobber_axis
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x39-0x1f))
    ldi r27,hi8(s240_cache+NES_CACHE_LOB+(0x39-0x1f))
    add r26,r19
    adc r27,r1
    ld r24,X
    dec r24
    st X,r24
    ldi r24,1
    sts nes_lob_dirty,r24
    ret
#else
    mov r19,r24
    ldi r22,0x25
    add r22,r19
    rcall .Llobber_read
    ldi r30,lo8(lobber_velocity)
    ldi r31,hi8(lobber_velocity)
    add r30,r24
    adc r31,r1
    ldi r21,0x57
    add r21,r19
    ldi r18,0x43
    add r18,r19
    ldi r24,2
    mov r0,r24
.Llobber_axis:
    lpm r26,Z+
    adiw r30,31
    mov r22,r21
    rcall .Llobber_read
    mov r20,r26
    andi r20,254
    add r20,r24
    clr r27
    adc r27,r1
    sbrc r26,0
    dec r27
    ldi r24,1
    call SpiRamWriteU8
    mov r22,r18
    rcall .Llobber_read
    mov r20,r24
    add r20,r27
    ldi r24,1
    call SpiRamWriteU8
    subi r21,-4
    subi r18,-10
    dec r0
    brne .Llobber_axis
    ldi r22,0x39
    add r22,r19
    rcall .Llobber_read
    mov r20,r24
    dec r20
    ldi r24,1
    jmp SpiRamWriteU8
.Llobber_read:
    clr r23
    subi r22,lo8(-97088)
    sbci r23,hi8(-97088)
    ldi r24,1
    jmp SpiRamReadU8
#endif
.size LobberAdvance,.-LobberAdvance

.section .text.DragonTail,"ax",@progbits
.global DragonTail
.type DragonTail,@function
DragonTail:
    lds r18,s240_cache+NES_CACHE_ZERO+22
    lds r19,s240_cache+NES_CACHE_ZERO+23
    sub r18,r19
    andi r18,15
    cpi r18,10
    brsh .Ltail_done
    push r14
    push r15
    push r16
    mov r19,r24
#if GAUNTLET_TAS_COMPAT
    call ObjectX
#else
    call ObjectX
#endif
    lsr r24
    lsr r24
    mov r14,r24
    mov r24,r19
    ldi r25,5
    call NesReadSlow
    lsr r24
    lsr r24
    mov r15,r24
    mov r22,r19
    ldi r23,0
    subi r22,lo8(-(97088+0x580))
    sbci r23,hi8(-(97088+0x580))
    ldi r24,1
    call SpiRamReadU8
    inc r24
    andi r24,3
    mov r16,r24
    mov r20,r24
    ori r20,16
    ldi r24,1
    call SpiRamWriteU8
    mov r24,r19
    ldi r25,6
    ldi r22,22
    call NesWriteSlow
    mov r24,r14
    subi r24,2
    andi r24,63
    mov r22,r15
    ldi r20,72
    mov r18,r16
    call LevelMonster
#if GAUNTLET_TAS_COMPAT
    call QueueDraw
#else
    call QueueDraw
#endif
    mov r24,r14
    mov r22,r15
    ldi r20,72
    mov r18,r16
    ori r18,4
    call LevelMonster
#if GAUNTLET_TAS_COMPAT
    call QueueDraw
#else
    call QueueDraw
#endif
    lds r24,monster_work
    inc r24
    sts monster_work,r24
    pop r16
    pop r15
    pop r14
.Ltail_done:
    ret
.size DragonTail,.-DragonTail

.section .text.Get,"ax",@progbits
.global Get
.type Get,@function
/* Actor slot r24, destination r23:r22. The SPI reader preserves Z and
 * r20:r21. Live actors take their authoritative timer from the cache;
 * empty records retain the two due bytes read from SPI, exactly as in C. */
Get:
    mov r30,r24
    movw r20,r22
    ldi r18,8
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-96064)
    sbci r23,hi8(-96064)
    ldi r24,1
    ldi r19,0
    call SpiRamReadInto
    mov r18,r30
    movw r30,r20
    ldd r24,Z+2
    tst r24
    breq .Lget_done
    rcall .Lunlink_address
    subi r31,-6
    ld r24,Z
    movw r30,r20
    std Z+6,r24
    std Z+7,r1
.Lget_done:
    ret
.size Get,.-Get

.section .text.ReadWorldRow,"ax",@progbits
.global ReadWorldRow
.type ReadWorldRow,@function
/* base r25:r24, cell r23:r22, dst r21:r20, nonzero count r18.
 * SpiRamReadInto preserves Z and r20..r23 (kernel documented contract).
 * Keep the split lengths in Z: no stack frame, even at the world seam. */
ReadWorldRow:
    mov r19,r22
    andi r19,63
    neg r19
    subi r19,-64
    add r22,r24
    adc r23,r25
    cp r19,r18
    brsh .Lworld_row_tail
    mov r30,r18
    sub r30,r19
    mov r31,r19
    mov r18,r19
    ldi r19,0
    ldi r24,1
    call SpiRamReadInto
    add r22,r31
    adc r23,r1
    subi r22,64
    sbci r23,0
    add r20,r31
    adc r21,r1
    mov r18,r30
.Lworld_row_tail:
    ldi r19,0
    ldi r24,1
    jmp SpiRamReadInto
.size ReadWorldRow,.-ReadWorldRow

.section .text.TerrainAt,"ax",@progbits
.global TerrainAt
.type TerrainAt,@function
/* x r24, y r22. Keep byte truncation and the original unmasked Y range. */
TerrainAt:
    push r16
    mov r16,r24
    lsr r16
    andi r16,7
    lsr r22
    ldi r23,0
    lsl r22
    rol r23
    lsl r22
    rol r23
    swap r24
    andi r24,15
    add r22,r24
    adc r23,r1
    subi r22,lo8(-(97088+0x300))
    sbci r23,hi8(-(97088+0x300))
    ldi r24,1
    call SpiRamReadU8
    ldi r18,1
    rjmp .Lterrain_mask_test
.Lterrain_mask_shift:
    lsl r18
    dec r16
.Lterrain_mask_test:
    tst r16
    brne .Lterrain_mask_shift
    and r24,r18
    pop r16
    ret
.size TerrainAt,.-TerrainAt

.section .text.ContactAt,"ax",@progbits
.global ContactAt
.type ContactAt,@function
/* x r24, y r22, excluded owner r20. Same two columns and inclusive bounds
 * as NES $a4db; keys have half width. Cached links/Y avoid generic mapping. */
/* SPI read/MovingX leaves preserve r19:r21 and X; use that private
 * contract to retain five values without additional callee saves. */
#if GAUNTLET_TAS_COMPAT
#define CONTACT_WIDTH r13
#define CONTACT_X r14
#define CONTACT_Y r15
#define CONTACT_COLUMN r17
#define CONTACT_COUNT r29
#else
#define CONTACT_WIDTH r19
#define CONTACT_X r20
#define CONTACT_Y r21
#define CONTACT_COLUMN r26
#define CONTACT_COUNT r27
#endif
ContactAt:
#if GAUNTLET_TAS_COMPAT
    push r13
#endif
#if GAUNTLET_TAS_COMPAT
    push r14
#endif
#if GAUNTLET_TAS_COMPAT
    push r15
#endif
    push r16
#if GAUNTLET_TAS_COMPAT
    push r17
#endif
    push r28
#if GAUNTLET_TAS_COMPAT
    push r29
#endif
#if GAUNTLET_TAS_COMPAT
    mov CONTACT_X,r24
    mov CONTACT_Y,r22
    mov r16,r20
    mov CONTACT_COLUMN,r24
#else
    mov r16,r20
    dec r16
    mov CONTACT_X,r24
    mov CONTACT_Y,r22
    mov CONTACT_COLUMN,r24
#endif
    lsr CONTACT_COLUMN
    lsr CONTACT_COLUMN
    lsr CONTACT_COLUMN
    ldi CONTACT_COUNT,2
.Lcontact_column:
    ldi r30,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r31,hi8(s240_cache+NES_CACHE_HEADS)
    add r30,CONTACT_COLUMN
#if GAUNTLET_TAS_COMPAT
    adc r31,r1
#endif
    ld r28,Z
.Lcontact_slot:
#if GAUNTLET_TAS_COMPAT
    cpi r28,128
    brsh .Lcontact_next_column
    cpi r28,2
    brlo .Lcontact_next_slot
    mov r24,r28
    inc r24
    cp r24,r16
    breq .Lcontact_next_slot
    rcall .Lcontact_cache_slot
    subi r31,-4
#else
    sbrc r28,7
    rjmp .Lcontact_next_column
    cpi r28,2
    brlo .Lcontact_next_slot
    cp r28,r16
    breq .Lcontact_next_slot
    /* Inline NES_CACHE_Y lookup using ori 0xc0 (lo8(s240_cache+NES_CACHE_Y)). */
    mov r30,r28
    ori r30,0xc0
    ldi r31,hi8(s240_cache+NES_CACHE_Y)
    sbrc r28,6
    inc r31
#endif
    ld r18,Z
    mov r24,CONTACT_Y
    sub r24,r18
    cpi r24,9
#if GAUNTLET_TAS_COMPAT
    brsh .Lcontact_next_slot
#else
    brlo .Lcontact_kind
    /* The Y load retained Z. Follow this slot's link without remapping. */
    subi r31,4
    ld r28,Z
    rjmp .Lcontact_slot
.Lcontact_kind:
#endif
#if GAUNTLET_TAS_COMPAT
    mov r22,r28
    ldi r23,0
    subi r22,lo8(-(97088+0x400))
    sbci r23,hi8(-(97088+0x400))
    ldi r24,1
    call SpiRamReadU8
#else
    /* Z still points at NES_CACHE_Y[slot]; NES_CACHE_KINDS is 64 bytes below. */
    subi r30,64
    ld r24,Z
#endif
#if GAUNTLET_TAS_COMPAT
    ldi r18,9
    cpi r24,0x35
    brne .Lcontact_width
    ldi r18,5
.Lcontact_width:
    mov CONTACT_WIDTH,r18
#else
    ldi CONTACT_WIDTH,9
    cpi r24,0x35
    brne .Lcontact_width
    ldi CONTACT_WIDTH,5
.Lcontact_width:
#endif
    mov r22,r24
    mov r24,r28
    call MovingX
    cp CONTACT_X,r24
    brlo .Lcontact_next_slot
    mov r18,CONTACT_X
    sub r18,r24
    cp r18,CONTACT_WIDTH
    brlo .Lcontact_found
.Lcontact_next_slot:
#if GAUNTLET_TAS_COMPAT
    rcall .Lcontact_cache_slot
#else
    mov r30,r28
    ori r30,0xc0
    ldi r31,hi8(s240_cache+NES_CACHE_LINKS)
    sbrc r28,6
    inc r31
#endif
    ld r28,Z
    rjmp .Lcontact_slot
.Lcontact_next_column:
    dec CONTACT_COLUMN
    andi CONTACT_COLUMN,31
    dec CONTACT_COUNT
    brne .Lcontact_column
    ldi r24,0
    rjmp .Lcontact_done
.Lcontact_found:
    mov r24,r28
    inc r24
.Lcontact_done:
#if GAUNTLET_TAS_COMPAT
    pop r29
#endif
    pop r28
#if GAUNTLET_TAS_COMPAT
    pop r17
#endif
    pop r16
#if GAUNTLET_TAS_COMPAT
    pop r15
#endif
#if GAUNTLET_TAS_COMPAT
    pop r14
#endif
#if GAUNTLET_TAS_COMPAT
    pop r13
#endif
    ret
#if GAUNTLET_TAS_COMPAT
/* Slot 0..127 maps to two cache rows; X/Y/links have the same low byte. */
.Lcontact_cache_slot:
    mov r30,r28
    andi r30,63
    ldi r31,0
    sbrc r28,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LINKS))
    ret
#endif
#undef CONTACT_WIDTH
#undef CONTACT_X
#undef CONTACT_Y
#undef CONTACT_COLUMN
#undef CONTACT_COUNT
.size ContactAt,.-ContactAt

.section .text.ObjectUnlink,"ax",@progbits
.global ObjectUnlink
.type ObjectUnlink,@function
/* slot r24, tile X r22. Traverse cached links with no C frame. Preserve
 * the predecessor's NES address for the unchanged write-through helper. */
ObjectUnlink:
    mov r20,r24
    lsr r22
    mov r24,r22
    ldi r25,1
    ldi r30,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r31,hi8(s240_cache+NES_CACHE_HEADS)
    add r30,r22
    adc r31,r1
.Lunlink_next:
    ld r18,Z
    cpi r18,128
    brsh .Lunlink_done
    cp r18,r20
    breq .Lunlink_found
    mov r24,r18
    ori r24,128
    ldi r25,3
    rcall .Lunlink_address
    rjmp .Lunlink_next
.Lunlink_found:
    rcall .Lunlink_address
    ld r22,Z
    jmp NesWriteSlow
.Lunlink_done:
    ret
.Lunlink_address:
    mov r30,r18
#if GAUNTLET_TAS_COMPAT
    andi r30,63
    ldi r31,0
    sbrc r18,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LINKS))
#else
    ori r30,0xc0
    ldi r31,hi8(s240_cache+NES_CACHE_LINKS)
    sbrc r18,6
    inc r31
#endif
    ret
.size ObjectUnlink,.-ObjectUnlink

.section .text.ObjectX,"ax",@progbits
.global ObjectX
.type ObjectX,@function
ObjectX:
    ldi r25,0
    subi r24,lo8(-(97088+0x480))
    sbci r25,hi8(-(97088+0x480))
    jmp SpiReadByte1
.size ObjectX,.-ObjectX

.section .text.PlayerRelink,"ax",@progbits
.global PlayerRelink
.type PlayerRelink,@function
/* Original read/unlink, X write, Y write, insert order. Save only the owner;
 * coordinate shifts retain the high word bit before byte truncation. */
PlayerRelink:
    cpi r24,2
    brlo 1f
    ret
1:  push r16
    mov r16,r24
#if GAUNTLET_TAS_COMPAT
    call ObjectX
#else
    call ObjectX
#endif
    lsr r24
    lsr r24
    mov r22,r24
    mov r24,r16
#if GAUNTLET_TAS_COMPAT
    call ObjectUnlink
#else
    call ObjectUnlink
#endif
    mov r22,r16
    ldi r23,0
    subi r22,lo8(-(97088+0x480))
    sbci r23,hi8(-(97088+0x480))
    lds r20,player_px
    lds r25,player_px+1
    lsr r25
    ror r20
    ldi r24,1
    call SpiRamWriteU8
    lds r22,player_py
    lds r23,player_py+1
    lsr r23
    ror r22
    mov r24,r16
    ldi r25,5
    call NesWriteSlow
    mov r24,r16
    lds r22,player_x
    pop r16
#if GAUNTLET_TAS_COMPAT
    jmp ObjectInsert
#else
    jmp ObjectInsert
#endif
.size PlayerRelink,.-PlayerRelink

.section .text.ObjectFree,"ax",@progbits
.global ObjectFree
.type ObjectFree,@function
/* ObjectUnlink/NesWriteSlow and their SPI tail calls preserve r19. Keep
 * the owner there; the free-head byte is the cached NES $65, offset 525. */
ObjectFree:
    mov r19,r24
#if GAUNTLET_TAS_COMPAT
    call ObjectUnlink
#else
    call ObjectUnlink
#endif
    lds r22,s240_cache+NES_CACHE_ZERO+13
    mov r24,r19
    ldi r25,0
    subi r24,lo8(-0x380)
    sbci r25,hi8(-0x380)
    call NesWriteSlow
    sts s240_cache+NES_CACHE_ZERO+13,r19
    mov r24,r19
    ldi r25,4
    ldi r22,0
    call NesWriteSlow
#if GAUNTLET_TAS_COMPAT
    jmp QueueDraw
#else
    jmp QueueDraw
#endif
.size ObjectFree,.-ObjectFree

.section .text.ObjectInsert,"ax",@progbits
.global ObjectInsert
.type ObjectInsert,@function
/* slot r24, tile X r22. The NES cache accessors preserve r19/r21;
 * retain slot/column there instead of saving three C registers. Keep both
 * generic writes, including unchanged-value suppression and write-through. */
ObjectInsert:
    mov r19,r24
    lsr r22
    mov r21,r22
    mov r24,r22
    ldi r25,1
    call NesReadSlow
    mov r22,r24
    mov r24,r19
    ldi r25,0
    subi r24,lo8(-0x380)
    sbci r25,hi8(-0x380)
    call NesWriteSlow
    mov r24,r21
    ldi r25,1
    mov r22,r19
    jmp NesWriteSlow
.size ObjectInsert,.-ObjectInsert

.section .text.MoveMask,"ax",@progbits
.global MoveMask
.type MoveMask,@function
/* NES $a9ba's sixteen perimeter points in their original order.
 * x r24, y r22, excluded slot r20. Terrain wins; otherwise walk the
 * column list and compare anchors, not the drawn occupancy footprint. */
#if !GAUNTLET_TAS_COMPAT
/* ClearDirection observes only the desired direction and its cardinal components.
 * Seed unused decisions as blocked so their probes can be skipped. Lobber
 * and C reference callers still enter through the full mask. */
.global MoveMaskForDirection
MoveMaskForDirection:
    ldi r30,lo8(ClearDirectionMasks)
    ldi r31,hi8(ClearDirectionMasks)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    com r18
    rjmp .Lmask_enter
#endif
MoveMask:
#if !GAUNTLET_TAS_COMPAT
    clr r18
.Lmask_enter:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lmask_saved))
    ldi r31,hi8(pm(.Lmask_saved))
    jmp __prologue_saves__+12
.Lmask_saved:
    /* Phase 1: check terrain only on even (px, py) perimeter points
     * (8 when both even, 4 when one odd, 0 when both odd).
     * Phase 2: walk each of the 3 distinct actor columns ONCE instead of 16x! */
    mov r15,r18
    ldi r18,255
    mov r8,r18
    subi r24,2
    andi r24,63
    mov r12,r24
    subi r22,2
    andi r22,63
    mov r13,r22
    mov r14,r20
    sbrc r12,0
    rjmp .Lmask_t_xodd
    ldi r28,lo8(.Lmask_t_ee)
    ldi r29,hi8(.Lmask_t_ee)
    ldi r18,8
    sbrs r13,0
    rjmp .Lmask_t_start
    ldi r28,lo8(.Lmask_t_eo)
    ldi r29,hi8(.Lmask_t_eo)
    ldi r18,4
    rjmp .Lmask_t_start
.Lmask_t_xodd:
    sbrc r13,0
    rjmp .Lmask_phase2
    ldi r28,lo8(.Lmask_t_oe)
    ldi r29,hi8(.Lmask_t_oe)
    ldi r18,4
.Lmask_t_start:
    mov r10,r18
.Lmask_t_point:
    movw r30,r28
    lpm r24,Z+
    lpm r11,Z+
    movw r28,r30
    mov r19,r15
    and r19,r11
    cp r19,r11
    breq .Lmask_t_next
    mov r16,r24
    swap r16
    andi r16,15
    add r16,r12
    andi r16,63
    andi r24,15
    add r24,r13
    andi r24,63
    mov r17,r24
    rcall .Lmask_terrain
    tst r24
    breq .Lmask_t_next
    or r15,r11
    mov r24,r15
    cpi r24,255
    brne .Lmask_t_next
    rjmp .Lmask_done
.Lmask_t_next:
    dec r10
    brne .Lmask_t_point
.Lmask_phase2:
    /* Phase 2: single-pass 3-column actor walk. Pre-shift y0<<2 into r13 so
     * Y-range test is a single sub+cpi 20, and keep current actor in r16. */
    lsl r13
    lsl r13
    mov r9,r12
    lsr r9
    clr r8
    clr r17
    ldi r28,lo8(.Lmask_col_dy)
    ldi r29,hi8(.Lmask_col_dy)
    sbrs r12,0
    rjmp .Lmask_col_loop
    ldi r17,3
    adiw r28,15
.Lmask_col_loop:
    ldi r30,lo8(.Lmask_col_union)
    ldi r31,hi8(.Lmask_col_union)
    add r30,r17
    adc r31,r1
    add r30,r8
    adc r31,r1
    lpm r18,Z
    mov r19,r15
    and r19,r18
    cp r19,r18
    brne 1f
    rjmp .Lmask_next_col
1:  mov r30,r9
    ori r30,0xc0
    ldi r31,hi8(s240_cache+NES_CACHE_HEADS)
    ld r16,Z
.Lmask_col_actor:
    sbrc r16,7
    rjmp .Lmask_next_col
    cpi r16,2
    brlo .Lmask_col_next_s
    cp r16,r14
    breq .Lmask_col_next_s
    mov r30,r16
    ori r30,0xc0
    ldi r31,hi8(s240_cache+NES_CACHE_Y)
    sbrc r16,6
    inc r31
    ld r24,Z
    sub r24,r13
    cpi r24,20
    brlo .Lmask_col_in_y
    subi r31,4
    ld r16,Z
    rjmp .Lmask_col_actor
.Lmask_col_in_y:
    lsr r24
    lsr r24
    mov r11,r24
    subi r30,64
    ld r22,Z
    tst r22
    breq .Lmask_col_next_s
    movw r30,r28
    add r30,r11
    adc r31,r1
    lpm r18,Z
    mov r19,r15
    and r19,r18
    cp r19,r18
    breq .Lmask_col_next_s
    mov r24,r16
    call MovingX
    lsr r24
    lsr r24
    mov r19,r24
    lsr r19
    cp r19,r9
    brne .Lmask_col_next_s
    sub r24,r12
    andi r24,63
    cpi r24,5
    brsh .Lmask_col_next_s
    mov r18,r11
    lsl r18
    lsl r18
    add r18,r11
    add r18,r24
    ldi r30,lo8(.Lmask_grid)
    ldi r31,hi8(.Lmask_grid)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    or r15,r18
    mov r24,r15
    cpi r24,255
    brne .Lmask_col_next_s
    rjmp .Lmask_done
.Lmask_col_next_s:
    mov r30,r16
    ori r30,0xc0
    ldi r31,hi8(s240_cache+NES_CACHE_LINKS)
    sbrc r16,6
    inc r31
    ld r16,Z
    rjmp .Lmask_col_actor
.Lmask_next_col:
    mov r24,r9
    inc r24
    andi r24,31
    mov r9,r24
    adiw r28,5
    inc r8
    mov r24,r8
    cpi r24,3
    brsh .Lmask_done
    rjmp .Lmask_col_loop
#else
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r12,r24
    mov r13,r22
    mov r14,r20
    clr r15
    ldi r28,lo8(.Lmask_points)
    ldi r29,hi8(.Lmask_points)
.Lmask_point:
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    mov r16,r24
    swap r16
    andi r16,15
    add r16,r12
    subi r16,2
    andi r16,63
    andi r24,15
    add r24,r13
    subi r24,2
    andi r24,63
    mov r17,r24
    or r24,r16
    sbrc r24,0
    rjmp .Lmask_actors
    mov r24,r16
    mov r22,r17
    call TerrainAt
    tst r24
    brne .Lmask_hit
.Lmask_actors:
    lsl r17
    lsl r17
    mov r24,r16
    lsr r24
    ldi r30,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r31,hi8(s240_cache+NES_CACHE_HEADS)
    add r30,r24
    adc r31,r1
    ld r10,Z
.Lmask_actor:
    mov r24,r10
    cpi r24,128
    brsh .Lmask_next_point
    cpi r24,2
    brlo .Lmask_next_actor
    cp r24,r14
    breq .Lmask_next_actor
    mov r18,r10
    rcall .Lunlink_address
    subi r31,-4
    ld r24,Z
    andi r24,252
    cp r24,r17
    brne .Lmask_next_actor
    mov r22,r10
    ldi r23,0
    subi r22,lo8(-(97088+0x400))
    sbci r23,hi8(-(97088+0x400))
    ldi r24,1
    call SpiRamReadU8
    mov r11,r24
    mov r22,r24
    mov r24,r10
    call MovingX
    lsr r24
    lsr r24
    cp r24,r16
    brne .Lmask_next_actor
    tst r11
    breq .Lmask_next_point
.Lmask_hit:
    movw r30,r28
    lpm r24,Z
    or r15,r24
    rjmp .Lmask_next_point
.Lmask_next_actor:
    mov r18,r10
    rcall .Lunlink_address
    ld r10,Z
    rjmp .Lmask_actor
.Lmask_next_point:
    adiw r28,1
    cpi r28,lo8(.Lmask_points_end)
    breq .Lmask_done
    rjmp .Lmask_point
#endif
.Lmask_done:
    mov r24,r15
    com r24
#if !GAUNTLET_TAS_COMPAT
    in r28,0x3d
    in r29,0x3e
    ldi r30,12
    jmp __epilogue_restores__+12
#else
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    ret
#endif
#if !GAUNTLET_TAS_COMPAT
/* All sixteen probes are read-only, so the last bitmap byte remains valid
 * across actor probes. r16/r17 are masked tile X/Y. Cache in r8/r9 only;
 * no SRAM state survives the call. Result is zero/nonzero as TerrainAt. */
.Lmask_terrain:
    mov r24,r17
    andi r24,62
    lsl r24
    mov r18,r16
    swap r18
    andi r18,3
    or r24,r18
    cp r24,r8
    breq .Lmask_terrain_bits
    mov r8,r24
    mov r22,r24
    ldi r23,0
    subi r22,lo8(-(97088+0x300))
    sbci r23,hi8(-(97088+0x300))
    ldi r24,1
    call SpiRamReadU8
    mov r9,r24
.Lmask_terrain_bits:
    mov r24,r9
    sbrc r16,3
    swap r24
    sbrc r16,2
    lsr r24
    sbrc r16,2
    lsr r24
    sbrc r16,1
    lsr r24
    andi r24,1
    ret
#endif
.size MoveMask,.-MoveMask
#if GAUNTLET_TAS_COMPAT
/* Interleave the existing offset/mask tables so one pointer serves both. */
.Lmask_points:
    .byte 0x00,32,0x10,48,0x20,56,0x30,24,0x40,8,0x01,96,0x41,12,0x02,224
    .byte 0x42,14,0x03,192,0x43,6,0x04,128,0x14,129,0x24,131,0x34,3,0x44,2
.Lmask_points_end:
#else
/* Perimeter points partitioned by (dx&1, dy&1) for Phase 1 terrain checks.
 * Grouped by dy so adjacent probes share the same cached terrain bitmap byte. */
.Lmask_t_ee:
    .byte 0x00,32,0x20,56,0x40,8,0x02,224,0x42,14,0x04,128,0x24,131,0x44,2
.Lmask_t_oe:
    .byte 0x10,48,0x30,24,0x14,129,0x34,3
.Lmask_t_eo:
    .byte 0x01,96,0x41,12,0x03,192,0x43,6
.Lmask_grid:
    .byte 32,48,56,24,8
    .byte 96,0,0,0,12
    .byte 224,0,0,0,14
    .byte 192,0,0,0,6
    .byte 128,129,131,3,2
.Lmask_col_dy:
    /* Even x0: col0={dx 0,1}, col1={dx 2,3}, col2={dx 4} */
    .byte 48,96,224,192,129
    .byte 56,0,0,0,131
    .byte 8,12,14,6,2
    /* Odd x0: col0={dx 0}, col1={dx 1,2}, col2={dx 3,4} */
    .byte 32,96,224,192,128
    .byte 56,0,0,0,131
    .byte 24,12,14,6,3
.Lmask_col_union:
    .byte 241,187,14
    .byte 224,187,31
    .balign 2
#endif


.section .text.Occupy,"ax",@progbits
.global Occupy
.type Occupy,@function
/* x r24, y r22, value r20. Preserve all four writes in row-major order.
 * Only X wraps at 64; y+1 is computed with the original 16-bit arithmetic.
 * SpiRamWriteU8 clobbers only r25, preserving the row cursor and value. */
Occupy:
    andi r24,63
    mov r18,r24
    inc r18
    andi r18,63
    ldi r19,64
    mul r22,r19
    movw r30,r0
    clr r1
    add r30,r24
    adc r31,r1
    subi r30,lo8(-92224)
    sbci r31,hi8(-92224)
    ldi r24,1
    ldi r19,2
#if !GAUNTLET_TAS_COMPAT
    mov r21,r20
#endif
.Loccupy_row:
    movw r22,r30
#if !GAUNTLET_TAS_COMPAT
    /* Adjacent columns share a command/address header. At column 63 the
     * right byte wraps to column zero, requiring the original split. */
    tst r18
    breq .Loccupy_split
    call SpiRamWriteU16
    rjmp .Loccupy_next
.Loccupy_split:
#endif
    call SpiRamWriteU8
    andi r22,192
    or r22,r18
    call SpiRamWriteU8
.Loccupy_next:
    subi r30,-64
    sbci r31,-1
    dec r19
    brne .Loccupy_row
    ret
.size Occupy,.-Occupy

.section .text.Put,"ax",@progbits
.global Put
.type Put,@function
.global PutMotion
.type PutMotion,@function
/* slot r24, source r23:r22. Keep the native record, kind lookup, NES kind,
 * changed Y write-through, and cached timer in the same order as C.
 * SPI bulk writes preserve Z/r20:r23; byte writes clobber only r25.
 * After the bulk write X holds the record, r18 the slot, Z the cache cursor. */
Put:
#if !GAUNTLET_TAS_COMPAT
    clr r31
    rjmp .Lput_record
/* Only callers that preserve kind may enter here. Existing lookup bytes
 * already equal the record kind. The raw bulk writer preserves mode in ZH. */
PutMotion:
    ldi r31,1
.Lput_record:
#else
    .set PutMotion,Put
#endif
    mov r30,r24
    movw r20,r22
    ldi r18,8
    mul r24,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-96064)
    sbci r23,hi8(-96064)
    ldi r24,1
    ldi r19,0
    call SpiRamWriteFrom
    mov r18,r30
    movw r26,r20
#if !GAUNTLET_TAS_COMPAT
    sbrc r31,0
    rjmp .Lput_motion_y
#endif
    adiw r26,2
    ld r20,X
    mov r22,r18
    ldi r23,0
    subi r22,lo8(-15808)
    sbci r23,hi8(-15808)
    clr r24
    call SpiRamWriteU8
    subi r22,lo8(-((97088+0x400)-15808))
    sbci r23,hi8(-((97088+0x400)-15808))
    ldi r24,1
    call SpiRamWriteU8
#if !GAUNTLET_TAS_COMPAT
    rcall .Lunlink_address
    subi r31,-4
    subi r30,64
    st Z,r20
#endif
    sbiw r26,1
#if !GAUNTLET_TAS_COMPAT
    rjmp .Lput_y
.Lput_motion_y:
    /* Preserve the full path's bank/address arguments for the changed-Y
     * write-through below, without touching either kind lookup. */
    mov r22,r18
    ldi r23,0
    subi r22,lo8(-(97088+0x400))
    sbci r23,hi8(-(97088+0x400))
    ldi r24,1
    adiw r26,1
.Lput_y:
#endif
    ld r20,X
    lsl r20
    lsl r20
    rcall .Lunlink_address
    subi r31,-4
    ld r19,Z
    cp r19,r20
    breq .Lput_timer
    st Z,r20
    inc r23
    call SpiRamWriteU8
.Lput_timer:
    subi r31,-2
    adiw r26,1
    ld r20,X
    tst r20
    breq .Lput_timer_store
    adiw r26,4
    ld r20,X
.Lput_timer_store:
#if !GAUNTLET_TAS_COMPAT
    ld r19,Z
    cp r19,r20
    breq 1f
    st Z,r20
    jmp TimerMarkDirty
1:  ret
#else
    st Z,r20
    ret
#endif
.size Put,.-Put
.size PutMotion,.-PutMotion

.section .text.PlayerBumpAt,"ax",@progbits
.global PlayerBumpAt
.type PlayerBumpAt,@function
/* Touching collision probe; the caller ignores clearance. Preserve the
 * monster-before-object tag priority, including a result with both bits. */
PlayerBumpAt:
#if GAUNTLET_TAS_COMPAT
    call PlayerObstruction
#else
    call PlayerObstruction
#endif
    sbrc r25,0
#if GAUNTLET_TAS_COMPAT
    jmp BumpMonster
#else
    jmp BumpMonster
#endif
    sbrc r25,1
    jmp BumpObject
    ret
.size PlayerBumpAt,.-PlayerBumpAt

/* Both entry points share the terrain locals and the same epilogue. */
#if GAUNTLET_TAS_COMPAT
#define OBSTRUCTION_LOCAL_BYTES 3
#else
#define OBSTRUCTION_LOCAL_BYTES 4
#endif
.section .text.PlayerObstruction,"ax",@progbits
.global PlayerObstruction
.type PlayerObstruction,@function
/* x r25:r24, y r23:r22. Ordered native-column actors, then terrain.
 * r6:r7 masked X, r8:r9 Y; actor phase r14 slot,r15 kind,r16 column,
 * r17 columns left. Terrain reuses r10 left,r11 bottom,r12 row,r13 kind,
 * r7 index,r9 object,r14:r15 cell,r16:r17 result. Three row bytes; normal
 * builds retain the invariant width in a fourth local byte.
 * Keep all signed-byte corner arithmetic and wrapped diagonal selection. */
PlayerObstruction:
    ldi r18,1
    cpi r22,209
    cpc r23,r18
    brlo .Lob_enter
    ldi r24,1
    ldi r25,0
    ret
.Lob_enter:
    ldi r26,OBSTRUCTION_LOCAL_BYTES
    ldi r27,0
    ldi r30,lo8(pm(.Lob_start))
    ldi r31,hi8(pm(.Lob_start))
    jmp __prologue_saves__+8
.Lob_start:
    andi r25,1
    movw r6,r24
    movw r8,r22
#if !GAUNTLET_TAS_COMPAT
    /* Valid query Y is 0..464 (checked above). Quantized actor anchors
     * within fifteen pixels lie in rows floor(y/8)-1 through
     * floor(y/8)+1, with one extra row when fine Y is nonzero.
     * Keep these byte bounds once rather than multiply each candidate. */
    mov r10,r8
    .rept 3
    lsr r10
    .endr
    bst r9,0
    bld r10,5
    dec r10
    ldi r18,3
    mov r11,r18
    mov r18,r8
    andi r18,7
    breq .Lob_y_bounds_ready
    inc r11
.Lob_y_bounds_ready:
#endif
    /* First column = ((x>>4)-1)&31; three columns, ascending. */
    mov r16,r6
    swap r16
    andi r16,15
    sbrc r7,0
    ori r16,16
    dec r16
    andi r16,31
    ldi r17,3
.Lob_column:
    ldi r30,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r31,hi8(s240_cache+NES_CACHE_HEADS)
    add r30,r16
#if GAUNTLET_TAS_COMPAT
    adc r31,r1
#endif
    ld r14,Z
.Lob_actor:
    mov r24,r14
    cpi r24,128
    brlo .Lob_actor_kind
    rjmp .Lob_column_next
.Lob_actor_kind:
#if !GAUNTLET_TAS_COMPAT
    /* ActorOverlap cannot accept |(cached Y>>2)*8-y| >=16, for any
     * kind or X. Reject from SRAM before either SPI kind/X transaction.
     * Adding 15 maps the inclusive -15..15 interval to unsigned 0..30. */
    cpi r24,2
    brsh .Lob_candidate_y
    rjmp .Lob_actor_next
.Lob_candidate_y:
#if GAUNTLET_TAS_COMPAT
    rcall .Lob_slot_address
#else
    /* Inline the shared cache mapping on this candidate-list hot path. */
    mov r30,r14
    andi r30,63
    ldi r31,hi8(s240_cache+NES_CACHE_Y)
    sbrc r14,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
#endif
    ld r24,Z
    lsr r24
    lsr r24
    std Y+2,r24
    sub r24,r10
    cp r24,r11
    brlo .Lob_kind_read
    /* No helper has clobbered Z since the cached-Y load. */
    subi r31,4
    ld r14,Z
    rjmp .Lob_actor
.Lob_kind_read:
#endif
#if GAUNTLET_TAS_COMPAT
    mov r22,r14
    ldi r23,0
    subi r22,lo8(-(97088+0x400))
    sbci r23,hi8(-(97088+0x400))
    ldi r24,1
    call SpiRamReadU8
#else
    /* Z still points at NES_CACHE_Y[r14]; NES_CACHE_KINDS is 64 bytes below. */
    subi r30,64
    ld r24,Z
#endif
    mov r15,r24
#if GAUNTLET_TAS_COMPAT
    mov r18,r14
    cpi r18,2
    brsh .Lob_actor_filter
    rjmp .Lob_actor_next
.Lob_actor_filter:
#endif
    cpi r24,26
    brne .Lob_actor_family
    rjmp .Lob_actor_next
.Lob_actor_family:
    cpi r24,3
    breq .Lob_actor_position
    subi r24,19
    cpi r24,27
    brlo .Lob_actor_position
    rjmp .Lob_actor_next
.Lob_actor_position:
    mov r24,r14
    mov r22,r15
    call MovingX
    lsr r24
    lsr r24
    std Y+1,r24
#if GAUNTLET_TAS_COMPAT
#if GAUNTLET_TAS_COMPAT
    rcall .Lob_slot_address
#else
    /* Inline the shared cache mapping on this candidate-list hot path. */
    mov r30,r14
    andi r30,63
    ldi r31,hi8(s240_cache+NES_CACHE_LINKS)
    sbrc r14,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
#endif
    subi r31,-4
    ld r24,Z
    lsr r24
    lsr r24
    std Y+2,r24
#endif
#if GAUNTLET_TAS_COMPAT
    std Y+3,r15
#endif
#if GAUNTLET_TAS_COMPAT
    movw r24,r28
    adiw r24,1
#else
    movw r26,r28
    adiw r26,1
#endif
    movw r22,r6
    movw r20,r8
#if GAUNTLET_TAS_COMPAT
    call ActorOverlap
#else
    call ActorOverlapX
#endif
    tst r24
    brne .Lob_old_overlap
    rjmp .Lob_actor_next
.Lob_old_overlap:
#if GAUNTLET_TAS_COMPAT
    movw r24,r28
    adiw r24,1
#endif
    lds r22,player_px
    lds r23,player_px+1
    lds r20,player_py
    lds r21,player_py+1
#if GAUNTLET_TAS_COMPAT
    call ActorOverlap
#else
    call ActorOverlapX
#endif
    tst r24
    breq .Lob_actor_hit
    rjmp .Lob_actor_next
.Lob_actor_hit:
    mov r24,r15
    subi r24,24
    cpi r24,2
    brsh .Lob_melee_hit
    rjmp .Lob_solid
.Lob_melee_hit:
    mov r24,r14
    inc r24
    ldi r25,1
    lds r18,player_px
    lds r19,player_px+1
    cp r6,r18
    cpc r7,r19
    brne .Lob_diagonal_y
    rjmp .Lob_done
.Lob_diagonal_y:
    lds r18,player_py
    lds r19,player_py+1
    cp r8,r18
    cpc r9,r19
    brne .Lob_diagonal
    rjmp .Lob_done
.Lob_diagonal:
    ldi r22,255
    brlo .Lob_diagonal_x
    ldi r22,1
.Lob_diagonal_x:
    lds r18,player_px
    mov r19,r6
    sub r19,r18
    ldi r24,255
    tst r19
    breq .Lob_diagonal_call
    brmi .Lob_diagonal_call
    ldi r24,1
.Lob_diagonal_call:
#if GAUNTLET_TAS_COMPAT
    call DiagonalTarget
#else
    call DiagonalTarget
#endif
    rjmp .Lob_done
.Lob_actor_next:
#if GAUNTLET_TAS_COMPAT
    rcall .Lob_slot_address
#else
    /* Inline the shared cache mapping on this candidate-list hot path. */
    mov r30,r14
    andi r30,63
    ldi r31,hi8(s240_cache+NES_CACHE_LINKS)
    sbrc r14,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
#endif
    ld r14,Z
    rjmp .Lob_actor
.Lob_column_next:
    inc r16
    andi r16,31
    dec r17
    breq .Lob_terrain
    rjmp .Lob_column
.Lob_terrain:
    movw r24,r6
    rcall .Lob_div8
    mov r10,r24
    movw r24,r8
    adiw r24,15
    rcall .Lob_div8
    mov r11,r24
    movw r24,r8
    rcall .Lob_div8
    mov r12,r24
#if !GAUNTLET_TAS_COMPAT
    /* Fine X and therefore row width are invariant for this query.
     * The first three locals remain the SPI row buffer. */
    mov r24,r6
    andi r24,7
    ldi r18,2
    breq 1f
    inc r18
1:  std Y+4,r18
    /* Terrain probes only read state. Reuse the last object's kind across
     * its footprint; zero is never a valid interaction-map object ID. */
    clr r9
#endif
    clr r16
    clr r17
.Lob_row:
#if GAUNTLET_TAS_COMPAT
    mov r24,r12
    ldi r18,64
    mul r24,r18
#else
    ldi r18,64
    mul r12,r18
#endif
    movw r14,r0
    clr r1
    add r14,r10
    adc r15,r1
#if GAUNTLET_TAS_COMPAT
    rcall .Lob_width
#else
    ldd r18,Y+4
#endif
    ldi r24,lo8(88384)
    ldi r25,hi8(88384)
    movw r22,r14
    movw r20,r28
    subi r20,-1
    sbci r21,-1
#if GAUNTLET_TAS_COMPAT
    call ReadWorldRow
#else
    call ReadWorldRow
#endif
    clr r7
.Lob_cell:
    movw r30,r28
    adiw r30,1
    add r30,r7
    adc r31,r1
    ld r24,Z
    tst r24
    brne .Lob_corner
    rjmp .Lob_cell_next
.Lob_corner:
    mov r24,r10
    add r24,r7
    andi r24,254
    lsl r24
    lsl r24
    lsl r24
    sub r24,r6
    sbrc r24,7
    neg r24
.Lob_corner_y:
    mov r18,r12
    andi r18,254
    lsl r18
    lsl r18
    lsl r18
    sub r18,r8
    sbrc r18,7
    neg r18
.Lob_corner_distance:
    add r24,r18
    cpi r24,24
    brlo .Lob_interaction
    rjmp .Lob_cell_next
.Lob_interaction:
    movw r22,r14
    andi r22,192
    mov r24,r10
    add r24,r7
    andi r24,63
    or r22,r24
    subi r22,lo8(-11840)
    sbci r23,hi8(-11840)
    ldi r24,0
    call SpiRamReadU8
    tst r24
    brne .Lob_object_kind
    mov r24,r16
    or r24,r17
    brne .Lob_cell_next
    ldi r16,1
    rjmp .Lob_cell_next
.Lob_object_kind:
    cpi r24,129
    brsh .Lob_cell_next
#if !GAUNTLET_TAS_COMPAT
    cp r24,r9
    breq .Lob_kind_known
#endif
    mov r9,r24
    mov r22,r24
    ldi r23,0
    subi r22,lo8(-(15808-1))
    sbci r23,hi8(-(15808-1))
    ldi r24,0
    call SpiRamReadU8
    mov r13,r24
#if !GAUNTLET_TAS_COMPAT
.Lob_kind_known:
    mov r24,r13
#endif
    call Walkover
    tst r24
    brne .Lob_cell_next
    mov r24,r13
    cpi r24,3
    breq .Lob_object_hit
    cpi r24,18
    brsh .Lob_object_hit
    ldi r16,1
    ldi r17,0
    rjmp .Lob_cell_next
.Lob_object_hit:
    mov r16,r9
    ldi r17,2
.Lob_cell_next:
    inc r7
#if GAUNTLET_TAS_COMPAT
    rcall .Lob_width
#else
    ldd r18,Y+4
#endif
    cp r7,r18
    brsh .Lob_row_next
    rjmp .Lob_cell
.Lob_row_next:
    inc r12
    cp r11,r12
    brlo .Lob_terrain_done
    rjmp .Lob_row
.Lob_terrain_done:
    movw r24,r16
    rjmp .Lob_done
.Lob_solid:
    ldi r24,1
    ldi r25,0
.Lob_done:
    adiw r28,OBSTRUCTION_LOCAL_BYTES
    ldi r30,14
    jmp __epilogue_restores__+8
#if GAUNTLET_TAS_COMPAT
.Lob_slot_address:
    mov r30,r14
    andi r30,63
    ldi r31,0
    sbrc r14,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LINKS))
    ret
#endif
.Lob_div8:
#if GAUNTLET_TAS_COMPAT
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
#else
    /* All three private inputs are 0..511; callers consume only low
     * quotient byte. Preserve bit8 as quotient bit5. */
    lsr r24
    lsr r24
    lsr r24
    bst r25,0
    bld r24,5
#endif
    ret
#if GAUNTLET_TAS_COMPAT
.Lob_width:
    mov r24,r6
    andi r24,7
    ldi r18,2
    breq .Lob_width_done
    inc r18
.Lob_width_done:
    ret
#endif
.size PlayerObstruction,.-PlayerObstruction

#if !GAUNTLET_TAS_COMPAT
/* Display-only terrain query. Deliberately bypass the actor cache: the sprite
 * compositor owns it while previews are drawn. No interactions or writes. */
.section .text.PreviewObstruction,"ax",@progbits
.global PreviewObstruction
.type PreviewObstruction,@function
PreviewObstruction:
    ldi r18,1
    cpi r22,209
    cpc r23,r18
    brlo 1f
    ldi r24,1
    clr r25
    ret
1:  ldi r26,OBSTRUCTION_LOCAL_BYTES
    clr r27
    ldi r30,lo8(pm(.Lpreview_ob_start))
    ldi r31,hi8(pm(.Lpreview_ob_start))
    jmp __prologue_saves__+8
.Lpreview_ob_start:
    andi r25,1
    movw r6,r24
    movw r8,r22
    jmp .Lob_terrain
.size PreviewObstruction,.-PreviewObstruction
#endif

.section .text.DiagonalTarget,"ax",@progbits
.global DiagonalTarget
.type DiagonalTarget,@function
/* dx r24, dy r22; only their sign bits select direction. Actors precede
 * terrain, three ascending wrapped columns in each pass. Strictly smaller
 * clearances replace a component; Y wins the final component tie.
 * r2/r3 direction, r4/r5 clearance, r6/r7 target, r8:r9 ax, r10:r11 ay,
 * r12 current target, r13/r14 ox/oy, r15 terrain left, r16 column,
 * r17 columns left, Y next actor/kind. No local frame. */
DiagonalTarget:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Ldiagonal_start))
    ldi r31,hi8(pm(.Ldiagonal_start))
    jmp __prologue_saves__
.Ldiagonal_start:
    mov r2,r24
    mov r3,r22
    ldi r24,16
    mov r4,r24
    mov r5,r24
    ldi r24,128
    mov r6,r24
    mov r7,r24
    lds r16,player_px
    swap r16
    andi r16,15
    lds r24,player_px+1
    sbrc r24,0
    ori r16,16
    sbrc r2,7
    dec r16
    andi r16,31
    ldi r17,6
.Ldiagonal_column:
    cpi r17,4
    brlo .Ldiagonal_terrain_start
    ldi r30,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r31,hi8(s240_cache+NES_CACHE_HEADS)
    add r30,r16
    adc r31,r1
    ld r28,Z
    clr r15
    rjmp .Ldiagonal_probe
.Ldiagonal_terrain_start:
    ldi r28,128
    ldi r24,5
    mov r15,r24
    /* oy begins one step before the first descending terrain probe. */
    lds r24,player_py
    lds r25,player_py+1
    lsr r25
    ror r24
    andi r24,248
    subi r24,-24
    mov r14,r24
.Ldiagonal_probe:
    cpi r28,128
    brsh .Ldiagonal_terrain
    mov r12,r28
    mov r22,r28
    rcall .Ldiagonal_kind
    mov r29,r24
#if GAUNTLET_TAS_COMPAT
    mov r22,r24
    mov r24,r28
    call MovingX
    mov r13,r24
#endif
    mov r30,r28
    andi r30,63
    ldi r31,0
    sbrc r28,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LINKS))
    subi r31,-4
    ld r14,Z
    subi r31,4
    ld r28,Z
    mov r24,r12
    cpi r24,2
    brlo .Ldiagonal_probe
    mov r24,r29
    tst r24
    breq .Ldiagonal_probe
    cpi r24,18
    breq .Ldiagonal_probe
    call Walkover
    tst r24
    brne .Ldiagonal_probe
#if !GAUNTLET_TAS_COMPAT
    /* Kind/passability and the next link are already known. Ignored
     * objects never contribute a component, so need no SPI X read. */
    mov r22,r29
    mov r24,r12
    call MovingX
    mov r13,r24
#endif
    rjmp .Ldiagonal_components
.Ldiagonal_terrain:
    tst r15
    brne .Ldiagonal_terrain_probe
    rjmp .Ldiagonal_next_column
.Ldiagonal_terrain_probe:
    dec r15
    ldi r24,8
    sub r14,r24
    mov r24,r16
    lsl r24
    lsl r24
    lsl r24
    mov r13,r24
    lsr r24
    lsr r24
    mov r22,r14
    lsr r22
    lsr r22
#if GAUNTLET_TAS_COMPAT
    call TerrainAt
#else
    call TerrainAt
#endif
    tst r24
    breq .Ldiagonal_probe
    ldi r24,128
    mov r12,r24
.Ldiagonal_components:
    mov r24,r13
    ldi r25,0
    lsl r24
    rol r25
    lds r18,player_px
    lds r19,player_px+1
    sub r24,r18
    sbc r25,r19
    andi r25,1
    neg r25
    sbrs r2,7
    rjmp .Ldiagonal_x_positive
    neg r25
    neg r24
    sbc r25,r1
.Ldiagonal_x_positive:
    movw r8,r24
    mov r24,r14
    ldi r25,0
    lsl r24
    rol r25
    lds r18,player_py
    lds r19,player_py+1
    sub r24,r18
    sbc r25,r19
    sbrs r3,7
    rjmp .Ldiagonal_y_positive
    neg r25
    neg r24
    sbc r25,r1
.Ldiagonal_y_positive:
    movw r10,r24
    movw r22,r24
    movw r24,r8
    call DiagonalClearance
    cp r24,r4
    brsh .Ldiagonal_y_clearance
    mov r4,r24
    mov r6,r12
.Ldiagonal_y_clearance:
    movw r24,r10
    movw r22,r8
    call DiagonalClearance
    cp r24,r5
    brsh .Ldiagonal_repeat
    mov r5,r24
    mov r7,r12
.Ldiagonal_repeat:
    rjmp .Ldiagonal_probe
.Ldiagonal_next_column:
    inc r16
    dec r17
    breq .Ldiagonal_select
    cpi r17,3
    brne .Ldiagonal_wrap
    subi r16,3
.Ldiagonal_wrap:
    andi r16,31
    rjmp .Ldiagonal_column
.Ldiagonal_select:
    cp r4,r5
    brlo .Ldiagonal_select_x
    mov r6,r7
.Ldiagonal_select_x:
    mov r22,r6
    sbrc r22,7
    rjmp .Ldiagonal_solid
    rcall .Ldiagonal_kind
    cpi r24,3
    breq .Ldiagonal_actor_hit
    cpi r24,18
    brlo .Ldiagonal_solid
    subi r24,24
    cpi r24,2
    brlo .Ldiagonal_solid
    subi r24,-24
    cpi r24,47
    ldi r25,2
    breq .Ldiagonal_result
.Ldiagonal_actor_hit:
    ldi r25,1
.Ldiagonal_result:
    mov r24,r6
    inc r24
    rjmp .Ldiagonal_done
.Ldiagonal_solid:
    ldi r24,1
    ldi r25,0
.Ldiagonal_done:
    /* Y served as two loop bytes; the shared epilogue requires the SP. */
    in r28,0x3d
    in r29,0x3e
    ldi r30,18
    jmp __epilogue_restores__
.Ldiagonal_kind:
#if GAUNTLET_TAS_COMPAT
    ldi r23,0
    subi r22,lo8(-(97088+0x400))
    sbci r23,hi8(-(97088+0x400))
    ldi r24,1
    jmp SpiRamReadU8
#else
    mov r30,r22
    andi r30,63
    ldi r31,hi8(s240_cache+NES_CACHE_KINDS)
    sbrc r22,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_KINDS))
    ld r24,Z
    ret
#endif
.size DiagonalTarget,.-DiagonalTarget

.section .text.PlayerSwap,"ax",@progbits
.global PlayerSwap
.type PlayerSwap,@function
/* Full 4-player context swap: who r24 (0 = no-op, 1..3 = slot who-1).
 * Swaps 16 hot bytes in SRAM (other + (who-1)*16) and 14 cold bytes in
 * SPI Bank 1 (OTHER_COLD_SPI 129408 + (who-1)*16) via a 14-byte stack buffer. */
PlayerSwap:
    tst r24
    brne 1f
    ret
1:  push r16
    push r17
    push r28
    push r29
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    sbiw r28,14
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
    dec r24
    swap r24
    mov r16,r24
    ldi r26,lo8(other)
    ldi r27,hi8(other)
    add r26,r16
    adc r27,r1
    ldi r30,lo8(.Lswap_hot_fields)
    ldi r31,hi8(.Lswap_hot_fields)
    ldi r17,(.Lswap_hot_end-.Lswap_hot_fields)/2
    rcall .Lswap_table
    mov r24,r16
    ori r24,lo8(129408-65536)
    ldi r25,hi8(129408-65536)
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,14
    call SpiReadSmall1
    movw r26,r28
    adiw r26,1
    ldi r30,lo8(.Lswap_cold_fields)
    ldi r31,hi8(.Lswap_cold_fields)
    ldi r17,(.Lswap_cold_end-.Lswap_cold_fields)/2
    rcall .Lswap_table
    mov r24,r16
    ori r24,lo8(129408-65536)
    ldi r25,hi8(129408-65536)
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    ldi r20,14
    call SpiWriteSmall1
    adiw r28,14
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lswap_table:
    push r28
    push r29
.Lswap_field:
    lpm r28,Z+
    lpm r29,Z+
    sbrs r29,7
    rjmp 1f
    andi r29,127
    ld r20,X
    ld r21,Y
    st X+,r21
    st Y+,r20
1:  ld r20,X
    ld r21,Y
    st X+,r21
    st Y+,r20
    dec r17
    brne .Lswap_field
    pop r29
    pop r28
    ret
.size PlayerSwap,.-PlayerSwap
.Lswap_hot_fields:
    .word player_px+0x8000,player_py+0x8000,player_health+0x8000
    .word player_x,player_y,player_pose,player_invulnerable,player_exit
    .word player_class,player_upgrades,player_repellent,player_teleport
    .word player_effects
.Lswap_hot_end:
.Lswap_cold_fields:
    .word player_direction,player_attack,player_moves+0x8000
    .word player_treasure+0x8000,player_keys,player_bombs,player_rank
    .word bomb_held,player_repellent_time
    .word player_effects+1+0x8000,player_effects+3
.Lswap_cold_end:
