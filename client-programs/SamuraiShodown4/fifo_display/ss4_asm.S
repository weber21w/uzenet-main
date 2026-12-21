/* Samurai Shodown IV combat routines in hand-written AVR assembly.
 *
 * Each routine replaces the C function of the same name on the console
 * (SS4_ASM=1); the C stays the native reference that the host checks run.
 * AVR-GCC ABI: arguments and results in r24/r25..., r18-r27 and r30-r31
 * free, r2-r17 and r28-r29 preserved, r1 zero. Offsets and constants come
 * from ss4_asm_offsets.h, generated from the C headers.
 */
#include <avr/io.h>
#include "ss4_asm_offsets.h"

/* SPI metadata (Ss4MetaByte and friends): r25:r24 address, r18 bytes ->
 * walk_cache+240.., r24 the first byte. Through walk_cache+240 like the C,
 * so for combat code only. */
.section .text.ss4_meta_byte,"ax",@progbits
ss4_meta_byte:
    ldi r18,1
ss4_meta_read:
    movw r22,r24
    ldi r20,lo8(META_OFFSET&0xffff)
    ldi r21,hi8(META_OFFSET&0xffff)
    add r22,r20
    adc r23,r21
    ldi r24,lo8(META_OFFSET>>16)
    adc r24,r1
    clr r25
    ldi r20,lo8(walk_cache+240)
    ldi r21,hi8(walk_cache+240)
    clr r19
    call AudioRead
    lds r24,walk_cache+240
    ret

/* r25:r24 table base, r22 row, r20 row size -> r24 = meta byte at base+row*size */
ss4_meta_row:
    mul r22,r20
    add r24,r0
    adc r25,r1
    clr r1
    rjmp ss4_meta_byte

/* Ss4Resshin: r24 fighter slot -> r24 1 when it is in a special whose
 * direct entry has overhead 1 (the Resshin dive), else 0. */
.section .text.ss4_resshin,"ax",@progbits
ss4_resshin:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+F_STATE))
    sbci r31,hi8(-(game+F_STATE))
    ld r25,Z
    cpi r25,S_UPPERCUT
    brne 1f
    mov r30,r24
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    ld r24,Z
    cpi r24,255
    breq 1f
    ldi r25,SPECIAL_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(SPECIAL_OVERHEAD))
    sbci r25,hi8(-(SPECIAL_OVERHEAD))
    call ss4_meta_byte
    cpi r24,1
    ldi r24,0
    brne 2f
    ldi r24,1
2:  ret
1:  ldi r24,0
    ret

/* r24 box type -> r24 its kind (ss4_box_types[type].kind). */
.section .text.ss4_box_kind,"ax",@progbits
ss4_box_kind:
    ldi r25,BOXTYPE_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(BOXTYPE_KIND))
    sbci r25,hi8(-(BOXTYPE_KIND))
    jmp ss4_meta_byte

/* Ss4Separate: push standing fighters whose first boxes overlap apart,
 * centred on their midpoint and kept inside the arena.
 * Z: game.fighter[0], Y: ss4[0] while testing. */
#define FB (F_SIZE)
#define PB (P_SIZE)
.section .text.Ss4Separate,"ax",@progbits
.global Ss4Separate
.type Ss4Separate,@function
Ss4Separate:
    push r28
    push r29
    lds r24,game+F_LIFT
    tst r24
    breq 1f
    ldi r24,0
    call ss4_resshin
    tst r24
    breq .Lsep_pop
1:  lds r24,game+FB+F_LIFT
    tst r24
    breq 2f
    ldi r24,1
    call ss4_resshin
    tst r24
    breq .Lsep_pop
2:  ldi r30,lo8(game)
    ldi r31,hi8(game)
    ldi r28,lo8(ss4)
    ldi r29,hi8(ss4)
    ldd r24,Z+F_STATE
    ldd r25,Z+FB+F_STATE
    ldd r18,Y+P_COUNT
    ldd r19,Y+PB+P_COUNT
    cpi r24,S_KO
    breq .Lsep_pop
    cpi r25,S_KO
    breq .Lsep_pop
#if HAS_HELD
    cpi r24,S_HELD
    breq .Lsep_pop
    cpi r25,S_HELD
    breq .Lsep_pop
#endif
    cpi r24,S_THROWN
    brne 3f
    sbrc r18,6
    rjmp .Lsep_pop
3:  cpi r25,S_THROWN
    brne 4f
    sbrc r19,6
    rjmp .Lsep_pop
4:  andi r18,7
    breq .Lsep_pop
    andi r19,7
    breq .Lsep_pop
    ldd r24,Y+P_BOX
    call ss4_box_kind
    tst r24
    brne .Lsep_pop
    ldd r24,Y+PB+P_BOX
    call ss4_box_kind
    tst r24
    brne .Lsep_pop
    rjmp .Lsep_go
.Lsep_pop:
    pop r29
    pop r28
    ret
.Lsep_go:
    /* left = a.x!=b.x ? a.x>b.x : a.face */
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    ld r22,Z
    ldd r23,Z+1
    ldd r20,Z+FB+F_X
    ldd r21,Z+FB+F_X+1
    ldd r18,Y+P_BOX+BOX_LEFT
    ldd r19,Y+P_BOX+BOX_RIGHT
    ldd r24,Y+PB+P_BOX+BOX_LEFT
    ldd r25,Y+PB+P_BOX+BOX_RIGHT
    movw r28,r30
    adiw r28,FB
    cp r20,r22
    cpc r21,r23
    brlt 5f
    brne 6f
    ldd r22,Z+F_FACE
    tst r22
    breq 6f
5:  movw r22,r30
    movw r30,r28
    movw r28,r22
    movw r22,r18
    movw r18,r24
    movw r24,r22
6:  /* Z: left fighter, Y: right; r18/r19 its box left/right, r24/r25 the other's.
     * span = 2*((l.face ? -lb.left : lb.right) - (r.face ? -rb.right : rb.left)) */
    ldd r22,Z+F_FACE
    mov r26,r19
    tst r22
    breq 7f
    mov r26,r18
7:  rcall .Lsep_edge
    movw r18,r26
    ldd r22,Y+F_FACE
    mov r26,r24
    tst r22
    breq 8f
    mov r26,r25
8:  rcall .Lsep_edge
    movw r24,r18
    sub r24,r26
    sbc r25,r27
    lsl r24
    rol r25
    /* overlap = span-(r.x-l.x) must be positive */
    ldd r18,Y+F_X
    ldd r19,Y+F_X+1
    ldd r20,Z+F_X
    ldd r21,Z+F_X+1
    movw r26,r24
    sub r26,r18
    sbc r27,r19
    add r26,r20
    adc r27,r21
    cp r1,r26
    cpc r1,r27
    brge .Lsep_end
    /* start = (l.x+r.x-span)/2, rounding toward zero, then into the arena */
    add r20,r18
    adc r21,r19
    sub r20,r24
    sbc r21,r25
    sbrc r21,7
    subi r20,0xff
    sbrc r21,7
    sbci r21,0xff
    asr r21
    ror r20
    sbrs r21,7
    rjmp 9f
    clr r20
    clr r21
9:  ldi r22,lo8(ARENA_RIGHT_X)
    ldi r23,hi8(ARENA_RIGHT_X)
    sub r22,r24
    sbc r23,r25
    cp r22,r20
    cpc r23,r21
    brge 10f
    movw r20,r22
10: std Z+F_X,r20
    std Z+F_X+1,r21
    add r20,r24
    adc r21,r25
    std Y+F_X,r20
    std Y+F_X+1,r21
    sts ss4+P_FRACTION,r1
    sts ss4+PB+P_FRACTION,r1
.Lsep_end:
    pop r29
    pop r28
    ret
.Lsep_edge:     /* r26 edge -> r27:r26, negated when r22 (face) is set */
    clr r27
    sbrc r26,7
    com r27
    tst r22
    breq 1f
    com r27
    neg r26
    sbci r27,0xff
1:  ret
.size Ss4Separate,.-Ss4Separate

/* Ss4Bounds(owner r24, index r23:r22, height r20, flip r18): unpack a pose's
 * run-length row bounds from SPI RAM into bounds[2][owner]. Each 16-bit
 * entry is left/2 (bits 0-6), right/2 (7-13) and repeats-1 (14-15). With
 * flip the first word is the mirrored list's offset from the index. */
.section .text.Ss4Bounds,"ax",@progbits
.global Ss4Bounds
.type Ss4Bounds,@function
Ss4Bounds:
    clr r26
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__+(18-8)*2
1:
    mov r16,r20
    mov r17,r18
    ldi r28,lo8(bounds+4*WALK_ROWS*2)
    ldi r29,hi8(bounds+4*WALK_ROWS*2)
    /* address = offset(+stride for slot 1) + index*2 */
    movw r12,r22
    clr r14
    clr r15
    lsl r12
    rol r13
    rol r14
    ldi r18,lo8(BOUNDS_OFFSET&0xffff)
    ldi r19,hi8(BOUNDS_OFFSET&0xffff)
    ldi r20,lo8(BOUNDS_OFFSET>>16)
    ldi r21,hi8(BOUNDS_OFFSET>>16)
    tst r24
    breq 1f
    subi r28,lo8(-(WALK_ROWS*2))
    sbci r29,hi8(-(WALK_ROWS*2))
    ldi r18,lo8((BOUNDS_OFFSET+BOUNDS_STRIDE)&0xffff)
    ldi r19,hi8((BOUNDS_OFFSET+BOUNDS_STRIDE)&0xffff)
    ldi r20,lo8((BOUNDS_OFFSET+BOUNDS_STRIDE)>>16)
    ldi r21,hi8((BOUNDS_OFFSET+BOUNDS_STRIDE)>>16)
1:  add r12,r18
    adc r13,r19
    adc r14,r20
    adc r15,r21
    ldi r18,2
    clr r19
    tst r17
    breq 2f
    call .Lbounds_read
    lds r18,walk_cache
    lds r19,walk_cache+1
2:  add r12,r18
    adc r13,r19
    adc r14,r1
    adc r15,r1
    clr r17
.Lbounds_block:
    cp r17,r16
    brsh .Lbounds_done
    ldi r18,32
    clr r19
    call .Lbounds_read
    ldi r18,32
    add r12,r18
    adc r13,r1
    adc r14,r1
    adc r15,r1
    ldi r30,lo8(walk_cache)
    ldi r31,hi8(walk_cache)
    ldi r19,16
3:  cp r17,r16
    brsh .Lbounds_done
    ld r24,Z+
    ld r25,Z+
    mov r20,r24
    andi r20,127
    lsl r20
    mov r21,r25
    lsl r21
    lsl r21
    mov r22,r24
    swap r22
    lsr r22
    lsr r22
    andi r22,3
    or r21,r22
    andi r21,254
    mov r22,r25
    swap r22
    lsr r22
    lsr r22
    andi r22,3
    inc r22
4:  st Y+,r20
    st Y+,r21
    inc r17
    cp r17,r16
    brsh .Lbounds_done
    dec r22
    brne 4b
    dec r19
    brne 3b
    rjmp .Lbounds_block
.Lbounds_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,8
    jmp __epilogue_restores__+(18-8)*2
.Lbounds_read:  /* AudioRead(address r15:r12, walk_cache, r19:r18 bytes) */
    movw r22,r12
    movw r24,r14
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    jmp AudioRead
.size Ss4Bounds,.-Ss4Bounds


/* HudRow: draw the lowest pending HUD row (0-5) into the compositor row
 * buffer (walk_cache) and write it to the HUD's SPI RAM rows. Rows 0-2 are
 * the life bars and win marks, 4-5 the sword gauges, 0-4 also the timer
 * digits. On a menu page (hud_opponent >= 192) the row is copied from the
 * page's own picture instead. Sides: hud_sides 1 = left only, 2 = right. */
.section .text.HudRow,"ax",@progbits
.global HudRow
.type HudRow,@function
HudRow:
    push r14
    push r16
    push r15
    push r17
    push r28
    push r29
    lds r24,hud_sides
    clr r15
    cpi r24,2
    brne 1f
    inc r15
1:  ldi r17,2
    cpi r24,1
    brne 1f
    ldi r17,1
1:  lds r24,hud_pending
    lds r25,hud_pending+1
    ldi r22,1
    clr r23
    clr r16
2:  movw r20,r22
    and r20,r24
    and r21,r25
    or r20,r21
    brne 3f
    lsl r22
    rol r23
    inc r16
    rjmp 2b
3:  com r22
    com r23
    and r24,r22
    and r25,r23
    sts hud_pending,r24
    sts hud_pending+1,r25
    or r24,r25
    brne 4f
    sts hud_sides,r1
4:  lds r24,hud_opponent
    cpi r24,192
    brlo .Lhud_bars
    /* A menu page: copy 80 bytes from the page picture's row y. */
    cpi r24,248
    brsh 5f
    subi r24,190
5:  call BackgroundAddress
    ldi r18,200
    mul r16,r18
    movw r18,r0
    clr r1
    subi r18,lo8(-60)
    sbci r19,hi8(-60)
    add r22,r18
    adc r23,r19
    adc r24,r1
    adc r25,r1
    ldi r20,lo8(walk_cache)
    ldi r21,hi8(walk_cache)
    ldi r18,80
    clr r19
    call AudioRead
    clr r15
    ldi r17,2
    rjmp .Lhud_write
.Lhud_bars:
    mov r14,r15
    rjmp .Lhud_side
.Lhud_next:
    inc r14
.Lhud_side:
    cp r14,r17
    brlo 1f
    rjmp .Lhud_digits
1:
    ldi r24,40
    mul r14,r24
    movw r30,r0
    clr r1
    subi r30,lo8(-(walk_cache))
    sbci r31,hi8(-(walk_cache))
    ldi r24,C_DARK*17
    ldi r25,40
6:  st Z+,r24
    dec r25
    brne 6b
    mov r24,r16
    cpi r24,3
    breq .Lhud_next
    mov r30,r14
    clr r31
    brsh 7f
    /* Life bar: the life lost, out of the maximum. */
    subi r30,lo8(-(hud_hp))
    sbci r31,hi8(-(hud_hp))
    ld r25,Z
    ldi r24,MAX_HP
    sub r24,r25
    ldi r22,MAX_HP
    rjmp 8f
7:  subi r30,lo8(-(hud_super))
    sbci r31,hi8(-(hud_super))
    ld r24,Z
    ldi r22,MAX_SUPER
8:  ldi r25,62
    mul r24,r25
    movw r24,r0
    clr r1
    clr r23
    call __udivmodhi4
    mov r20,r22         /* filled */
    cpi r16,3
    brlo 9f
    /* A flashing gauge draws empty. */
    mov r30,r14
    clr r31
    subi r30,lo8(-(hud_flash))
    sbci r31,hi8(-(hud_flash))
    ld r24,Z
    tst r24
    breq 9f
    clr r20
9:  /* 62 pixels from x, filled from the outer end: the left bar counts
     * distance up from its left edge, the right bar down from 61. */
    ldi r18,4
    clr r19
    ldi r21,1
    tst r14
    breq 1f
    ldi r18,94
    ldi r19,61
    ldi r21,-1
1:  ldi r23,62
    mov r24,r18
2:  ldi r22,C_LIFE
    cp r19,r20
    brlo 3f
    ldi r22,C_LIGHT
3:  rcall .Lhud_pixel
    inc r24
    add r19,r21
    dec r23
    brne 2b
    /* End caps at x-1 and x+62. */
    ldi r22,C_LIGHT
    cpi r16,3
    brlo 1f
    ldi r22,C_LIFE
1:  mov r24,r18
    dec r24
    rcall .Lhud_pixel
    subi r24,-63
    rcall .Lhud_pixel
    cpi r16,3
    brsh .Lhud_wins_done
    /* Two round-win marks, three pixels apart, working inward. */
    mov r30,r14
    clr r31
    subi r30,lo8(-(hud_wins))
    sbci r31,hi8(-(hud_wins))
    ld r23,Z
    ldi r24,69
    ldi r21,3
    tst r14
    breq 1f
    ldi r24,87
    ldi r21,-3
1:  clr r19
2:  ldi r22,C_LIFE
    cp r19,r23
    brlo 3f
    ldi r22,C_DARK
3:  rcall .Lhud_pixel
    add r24,r21
    inc r19
    cpi r19,2
    brne 2b
.Lhud_wins_done:
    rjmp .Lhud_next
.Lhud_digits:
    /* Timer digits on rows 0-4: tens on the left side, units on the right,
     * each a 3x5 bitmap, row y in bits 14-3y down to 12-3y. */
    cpi r16,5
    brsh .Lhud_write
    lds r29,hud_seconds
    clr r28
1:  cpi r29,10
    brlo 2f
    subi r29,10
    inc r28
    rjmp 1b
2:  mov r14,r15
.Lhud_digit:
    cp r14,r17
    brsh .Lhud_write
    mov r30,r28
    tst r14
    breq 1f
    mov r30,r29
1:  lsl r30
    clr r31
    subi r30,lo8(-(hud_digits))
    sbci r31,hi8(-(hud_digits))
    lpm r26,Z+
    lpm r27,Z
    mov r19,r16
    lsl r19
    add r19,r16
    breq 2f
1:  lsl r26
    rol r27
    dec r19
    brne 1b
2:  mov r24,r14
    lsl r24
    lsl r24
    subi r24,-76
    ldi r19,3
3:  ldi r22,C_DARK
    sbrc r27,6
    ldi r22,C_LIGHT
    rcall .Lhud_pixel
    lsl r26
    rol r27
    inc r24
    dec r19
    brne 3b
    inc r14
    rjmp .Lhud_digit
.Lhud_write:
    /* AudioWrite(0, HUD + y*80 + first*40, row + first*40, (last-first)*40) */
    ldi r24,40
    mul r15,r24
    movw r20,r0
    ldi r24,80
    mul r16,r24
    movw r22,r0
    sub r17,r15
    ldi r24,40
    mul r17,r24
    movw r18,r0
    clr r1
    add r22,r20
    adc r23,r21
    subi r22,lo8(-(HUD_OFFSET))
    sbci r23,hi8(-(HUD_OFFSET))
    subi r20,lo8(-(walk_cache))
    sbci r21,hi8(-(walk_cache))
    clr r24
    pop r29
    pop r28
    pop r17
    pop r15
    pop r16
    pop r14
    jmp AudioWrite
.Lhud_pixel:    /* pixel r24 of the row = color r22 (clobbers r0, r25, Z) */
    mov r30,r24
    lsr r30
    clr r31
    subi r30,lo8(-(walk_cache))
    sbci r31,hi8(-(walk_cache))
    ld r25,Z
    sbrc r24,0
    rjmp 1f
    andi r25,0x0f
    mov r0,r22
    swap r0
    or r25,r0
    st Z,r25
    ret
1:  andi r25,0xf0
    or r25,r22
    st Z,r25
    ret
hud_digits:
    .word 0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf
.size HudRow,.-HudRow

/* The CPU opponent (Ss4CpuInput and the script, pick and pad helpers it
 * alone uses): player two's pad for this tick. Y holds &game throughout. */
.macro LDG reg, off
.if (\off) < 64
    ldd \reg,Y+(\off)
.else
    lds \reg,game+(\off)
.endif
.endm
.macro STG off, reg
.if (\off) < 64
    std Y+(\off),\reg
.else
    sts game+(\off),\reg
.endif
.endm
#define CPU (F_SIZE)
#define DP_STEP (G_DP1)
#define DP_TIMER (G_DP1+1)

.section .text.Ss4CpuInput,"ax",@progbits
.global Ss4CpuInput
.type Ss4CpuInput,@function
/* r24 state -> r24 1 for a standing or crouching normal (IsNormal). */
.Lcpu_normal:
    cpi r24,S_PUNCH
    breq 1f
    cpi r24,S_KICK
    breq 1f
    cpi r24,S_CPUNCH
    breq 1f
    cpi r24,S_CKICK
    breq 1f
0:  ldi r24,0
    ret
1:  ldi r24,1
    ret
/* r24 state -> r24 1 when free to act (Ready). */
.Lcpu_ready:
    cpi r24,S_IDLE
    breq 1b
    cpi r24,S_WALK
    breq 1b
    cpi r24,S_CROUCH
    breq 1b
    rjmp 0b
/* r24 slot -> walk_cache+240: motion, buttons, near, far; r24 motion,
 * r25 buttons (Ss4CpuMove). */
.Lcpu_move:
    push r24
    ldi r24,1
    call FighterIdentity
    pop r22
    ldi r25,CPU_SLOTS
    mul r24,r25
    add r0,r22
    mov r24,r0
    clr r1
    clr r25
    lsl r24
    rol r25
    lsl r24
    rol r25
    subi r24,lo8(-(CPU_MOVES))
    sbci r25,hi8(-(CPU_MOVES))
    ldi r18,4
    call ss4_meta_read
    lds r25,walk_cache+241
    ret
/* r24 pad code, r22 nonzero when toward is left -> r25:r24 pad (Ss4CpuPad):
 * code bits 2 and 3 are C and D, and toward/away swap when facing left. */
.Lcpu_pad:
    clr r25
    sbrc r24,2
    ori r25,hi8(512)
    sbrc r24,3
    ori r25,hi8(256)
    andi r24,0xf3
    tst r22
    breq 1f
    mov r23,r24
    andi r23,0xc0
    breq 1f
    ldi r23,0xc0
    eor r24,r23
1:  ret

Ss4CpuInput:
    /* Save r2-r17 and Y through libgcc's shared prologue/epilogue. */
    clr r26
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__
1:
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    LDG r24,G_ROUND_DELAY
    LDG r25,G_MATCH_OVER
    or r24,r25
    breq 1f
    STG DP_STEP,r1
    STG DP_TIMER,r1
    rjmp .Lcpu_zero
1:  LDG r24,CPU+F_STATE
    cpi r24,S_DOWNED
    brne 2f
    rjmp .Lcpu_recover
2:  LDG r24,DP_STEP
    sbrc r24,7
    rjmp .Lcpu_script
    /* distance and the direction toward the human (r7 = 1 when left) */
    LDG r24,F_X
    LDG r25,F_X+1
    LDG r18,CPU+F_X
    LDG r19,CPU+F_X+1
    sub r24,r18
    sbc r25,r19
    clr r7
    tst r25
    brpl 3f
    inc r7
    neg r24
3:  mov r17,r24
    ldi r24,1
    call FighterIdentity
    mov r22,r24
    ldi r24,lo8(PROFILE_NEAR)
    ldi r25,hi8(PROFILE_NEAR)
    ldi r20,PROFILE_SIZE
    call ss4_meta_row
    lsr r24
    mov r9,r24
    /* Later opponents on the route react sooner and more often. */
    lds r14,ss4_single_battle
    ldi r24,7
    cp r24,r14
    brsh 4f
    mov r14,r24
4:  rcall .Lcpu_random
    mov r16,r24
    ldi r24,20
    mul r14,r24
    mov r24,r0
    clr r1
    subi r24,-96
    clr r15
    cp r16,r24
    brsh 5f
    inc r15
5:  /* threat: any attack the human has started (Ss4CpuThreat) */
    LDG r24,F_STATE
    rcall .Lcpu_normal
    mov r13,r24
    LDG r24,F_AIR
    or r13,r24
    LDG r24,F_STATE
    cpi r24,S_UPPERCUT
    breq 6f
    cpi r24,S_ART
    breq 6f
    cpi r24,S_COMBO
    breq 6f
    cpi r24,S_DASH
    brne 7f
6:  inc r13
7:  clr r24
    call FighterIdentity
    mov r22,r24
    ldi r24,lo8(PROFILE_NEAR)
    ldi r25,hi8(PROFILE_NEAR)
    ldi r20,PROFILE_SIZE
    call ss4_meta_row
    lsr r24
    mov r8,r24
    /* reach: the human's swing reaches as far as its close range + 32 */
    clr r12
    tst r13
    breq 1f
    subi r24,-32
    cp r17,r24
    brsh 1f
    inc r12
1:  /* slot = a random command in range (Ss4CpuPick), 255 for none; with
     * the human jumping it must be an anti-air one (flag 32). */
    clr r6
    LDG r24,F_STATE
    cpi r24,S_JUMP
    brne 1f
    ldi r24,32
    mov r6,r24
1:  ldi r24,255
    mov r4,r24
    LDG r24,G_BARE+1
    sbrc r24,0
    rjmp .Lpick_done
    LDG r10,G_P1_ACTIVE
    LDG r24,G_SHOT1
    or r10,r24
    clr r3
    clr r2
    mov r5,r16
.Lpick:
    mov r24,r2
    rcall .Lcpu_move
    cpi r24,255
    breq .Lpick_next
    mov r24,r25
    and r24,r6
    cp r24,r6
    brne .Lpick_next
    sbrs r25,4
    rjmp 1f
    tst r10
    brne .Lpick_next
1:  lds r24,walk_cache+242
    cp r17,r24
    brlo .Lpick_next
    lds r24,walk_cache+243
    cp r24,r17
    brlo .Lpick_next
    inc r3
    mov r24,r5
    mov r22,r3
    call __udivmodqi4
    tst r25
    brne 2f
    mov r4,r2
2:  mov r24,r5
    lsl r24
    lsl r24
    add r5,r24
    inc r5
.Lpick_next:
    inc r2
    ldi r24,CPU_SLOTS
    cp r2,r24
    brlo .Lpick
.Lpick_done:
    mov r11,r4
    /* Unarmed with the weapon on the floor: fetch it, unless that means
     * walking into a swing. */
    LDG r10,G_BARE+1
    mov r24,r10
    andi r24,W_UNARMED
    mov r10,r24
    breq .Lcpu_armed
    LDG r24,G_BARE+1
    sbrs r24,1
    rjmp .Lcpu_armed
    LDG r24,CPU+F_STATE
    rcall .Lcpu_ready
    tst r24
    breq .Lcpu_armed
    call Ss4CpuWeaponGap
    cpi r24,0xff
    ldi r18,0x7f
    cpc r25,r18
    breq .Lcpu_armed
    tst r12
    breq 1f
    /* (weapon<0) != toward left */
    mov r18,r25
    rol r18
    clr r18
    rol r18
    cp r18,r7
    breq .Lcpu_armed
1:  /* within reach: crouch and press A every other two fields */
    movw r18,r24
    subi r18,lo8(-W_PICKUP)
    sbci r19,hi8(-W_PICKUP)
    cpi r18,lo8(2*W_PICKUP+1)
    ldi r20,hi8(2*W_PICKUP+1)
    cpc r19,r20
    brsh 2f
    LDG r24,G_TICK
    ldi r18,32
    sbrs r24,1
    ldi r18,32|1
    mov r24,r18
    rjmp .Lcpu_byte
2:  ldi r24,128
    sbrc r25,7
    ldi r24,64
    rjmp .Lcpu_byte
.Lcpu_armed:
    LDG r24,CPU+F_STATE
    rcall .Lcpu_normal
    tst r24
    breq 1f
    /* A connected normal is canceled into a special in range. */
    LDG r24,CPU+F_HIT_DONE
    tst r24
    breq .Lcpu_zero2
    tst r15
    breq .Lcpu_zero2
    tst r14
    breq .Lcpu_zero2
    mov r24,r11
    cpi r24,255
    breq .Lcpu_zero2
    rcall .Lcpu_move
    cpi r24,4
    brsh .Lcpu_zero2
    rjmp .Lcpu_start
1:  LDG r24,CPU+F_STATE
    cpi r24,S_JUMP
    brne 2f
    STG DP_TIMER,r1
    LDG r24,CPU+F_AIR
    tst r24
    brne .Lcpu_zero2
    LDG r24,CPU+F_LIFT
    tst r24
    breq .Lcpu_zero2
    cp r17,r9
    brsh .Lcpu_zero2
    LDG r25,F_STATE
    ldi r24,2
    cpi r25,S_JUMP
    breq .Lcpu_byte2
    ldi r24,lo8(512)
    ldi r25,hi8(512)
    rjmp .Lcpu_ret
.Lcpu_zero2:
    rjmp .Lcpu_zero
.Lcpu_byte2:
    rjmp .Lcpu_byte
2:  /* r3 = guarding */
    clr r3
    cpi r24,S_BLOCK
    breq 3f
    cpi r24,S_CBLOCK
    brne 4f
3:  inc r3
4:  rcall .Lcpu_ready
    or r24,r3
    brne 5f
    STG DP_TIMER,r1
    LDG r24,CPU+F_STATE
    cpi r24,S_RUN
    brne .Lcpu_zero2
    LDG r24,G_PREV1
    andi r24,0xc0
    rjmp .Lcpu_byte
5:  /* r2 = incoming: a fireball travelling toward the CPU */
    clr r2
    LDG r24,G_P0_ACTIVE
    tst r24
    breq 6f
    LDG r18,CPU+F_X
    LDG r19,CPU+F_X+1
    lsl r18
    rol r19
    LDG r24,G_P0_X
    LDG r25,G_P0_X+1
    clr r20
    cp r24,r18
    cpc r25,r19
    brge 7f
    inc r20
7:  LDG r24,G_P0_FACE
    cp r20,r24
    breq 6f
    inc r2
6:  /* r6 = guard: away, and down against a crouching attack */
    ldi r24,64
    tst r7
    breq 7f
    ldi r24,128
7:  mov r6,r24
    LDG r24,F_STATE
    cpi r24,S_CPUNCH
    breq 8f
    cpi r24,S_CKICK
    brne 9f
8:  ldi r24,32
    or r6,r24
9:  mov r24,r2
    or r24,r12
    breq .Lcpu_noguard
    /* Keep a guard while the attack lasts; otherwise decide once. */
    LDG r24,DP_TIMER
    tst r24
    breq 1f
    LDG r25,G_PREV1
    and r25,r6
    andi r25,0xc0
    breq 1f
    dec r24
    STG DP_TIMER,r24
    rjmp .Lcpu_guard
1:  tst r15
    breq .Lcpu_noguard
    /* Deflect a close normal slash: slot 7. */
    tst r10
    brne 2f
    tst r2
    brne 2f
    ldi r24,2
    cp r14,r24
    brlo 2f
    sbrs r16,0
    rjmp 2f
    cp r17,r8
    brsh 2f
    LDG r24,F_STATE
    rcall .Lcpu_normal
    tst r24
    breq 2f
    LDG r24,F_AGE
    cpi r24,3
    brsh 2f
    LDG r24,G_NMOVE0
    andi r24,3
    cpi r24,2
    brne 2f
    ldi r24,7
    mov r11,r24
    rjmp .Lcpu_start
2:  ldi r24,12
    STG DP_TIMER,r24
    rjmp .Lcpu_guard
.Lcpu_start2:
    rjmp .Lcpu_start
.Lcpu_noguard:
    /* Meet a jump with an uppercut in range; punish an attack that missed. */
    mov r24,r11
    cpi r24,255
    breq 3f
    LDG r25,F_STATE
    cpi r25,S_JUMP
    brne 1f
    ldi r24,24
    mul r14,r24
    mov r24,r0
    clr r1
    subi r24,-64
    cp r16,r24
    brlo .Lcpu_start2
    rjmp 3f
1:  tst r12
    brne 3f
    tst r15
    breq 3f
    cpi r25,S_FIREBALL
    breq .Lcpu_start2
    cpi r25,S_WEAPON
    breq .Lcpu_start2
    tst r13
    breq 3f
    LDG r24,F_AGE
    cpi r24,10
    brsh .Lcpu_start2
3:  /* A guard still held, or a swing that cannot reach yet but is within
     * 64 pixels of reaching: wait it out. Farther off, play on. */
    mov r24,r2
    or r24,r12
    brne 4f
    mov r24,r8
    subi r24,-64
    cp r17,r24
    sbc r24,r24
    and r24,r13
    or r24,r3
    breq 4f
    rjmp .Lcpu_guard
4:  LDG r24,DP_TIMER
    tst r24
    breq 5f
    dec r24
    STG DP_TIMER,r24
    LDG r24,G_PREV1
    LDG r25,G_PREV1+1
    rjmp .Lcpu_ret
5:  /* On low life from close: the Rage Explosion, then Issen while it lasts. */
    tst r14
    breq 6f
    tst r15
    breq 6f
    cp r17,r9
    brsh 6f
    LDG r24,CPU+F_HP
    cpi r24,96
    brsh 6f
    LDG r18,G_BARE+1
    ldi r24,lo8(1|2|512)
    ldi r25,hi8(1|2|512)
    sbrs r18,7
    rjmp .Lcpu_ret
    ldi r24,lo8(2|512|256)
    ldi r25,hi8(2|512|256)
    rjmp .Lcpu_ret
6:  mov r24,r11
    cpi r24,255
    breq 7f
    cp r9,r17
    brsh 7f
    LDG r24,F_STATE
    rcall .Lcpu_ready
    tst r24
    breq 7f
    ldi r24,6
    mul r14,r24
    mov r24,r0
    clr r1
    subi r24,-8
    cp r16,r24
    brsh 7f
    rjmp .Lcpu_start
7:  /* The C+D combination from close. */
    mov r24,r16
    swap r24
    lsr r24
    andi r24,7
    mov r5,r24          /* choice */
    cpi r24,2
    brne 8f
    cp r17,r9
    brsh 8f
    tst r10
    brne 8f
    tst r14
    breq 8f
    ldi r24,lo8(512|256)
    ldi r25,hi8(512|256)
    rjmp .Lcpu_ret
8:  /* Walk, jump, crouch or slash by range: ss4_cpu_neutral. */
    clr r22
    cp r9,r17
    brlo 9f
    inc r22
    mov r24,r9
    lsr r24
    cp r24,r17
    brlo 9f
    inc r22
9:  lsl r22
    lsl r22
    lsl r22
    add r22,r5
    lsl r22
    mov r4,r22
    ldi r24,lo8(CPU_NEUTRAL+1)
    ldi r25,hi8(CPU_NEUTRAL+1)
    add r24,r22
    adc r25,r1
    call ss4_meta_byte
    tst r24
    breq 1f
    mov r25,r16
    andi r25,7
    add r24,r25
1:  STG DP_TIMER,r24
    ldi r24,lo8(CPU_NEUTRAL)
    ldi r25,hi8(CPU_NEUTRAL)
    add r24,r4
    adc r25,r1
    call ss4_meta_byte
    mov r22,r7
    rcall .Lcpu_pad
    rjmp .Lcpu_ret

.Lcpu_guard:
    mov r24,r6
.Lcpu_byte:
    clr r25
    rjmp .Lcpu_ret
.Lcpu_start:
    /* Begin script slot r11 (Ss4CpuStart). */
    mov r24,r11
    swap r24
    ori r24,CPU_SCRIPT
    STG DP_STEP,r24
    STG DP_TIMER,r1
.Lcpu_script:
    /* One field of a command (Ss4CpuScript): directions, then the press;
     * a held command (flag 64) presses on even positions up to 8. */
    LDG r17,DP_STEP
    mov r16,r17
    andi r16,15         /* pos */
    mov r24,r17
    swap r24
    andi r24,7          /* slot */
    ldi r25,CPU_DEFLECT
    mov r12,r25
    ldi r25,8
    cpi r24,CPU_SLOTS
    brsh 1f
    rcall .Lcpu_move
    mov r12,r24
1:  mov r14,r25         /* buttons */
    mov r13,r25
    ldi r24,15
    and r13,r24         /* code */
    inc r17
    STG DP_STEP,r17
    sbrc r14,6
    rjmp 4f
    ldi r24,6
    mul r12,r24
    movw r24,r0
    clr r1
    subi r24,lo8(-(CPU_MOTIONS))
    sbci r25,hi8(-(CPU_MOTIONS))
    movw r14,r24
    ldi r24,255
    cpi r16,6
    brsh 2f
    movw r24,r14
    add r24,r16
    adc r25,r1
    call ss4_meta_byte
    cpi r24,255
    breq 2f
    mov r13,r24
    rjmp 5f
2:  STG DP_STEP,r1
    movw r24,r14
    add r24,r16
    adc r25,r1
    sbiw r24,1
    call ss4_meta_byte
    or r13,r24
    rjmp 5f
4:  sbrs r16,0
    rjmp 3f
    clr r13
    rjmp 5f
3:  cpi r16,8
    brlo 5f
    STG DP_STEP,r1
5:  mov r24,r13
    LDG r22,CPU+F_FACE
    rcall .Lcpu_pad
    rjmp .Lcpu_ret
.Lcpu_recover:
    /* Downed (Ss4CpuRecover): once the fall's early window opens, choose a
     * recovery from the arcade's tables, then play it. */
    call Ss4CpuEarly
    mov r17,r24         /* early */
    LDG r24,CPU+F_AGE
    cp r24,r17
    brlo 1f
    LDG r24,DP_STEP
    sbrc r24,7
    rjmp .Lrec_play
1:  /* A one-bit personality per round, in player two's dormant random byte. */
    LDG r24,G_M1_RANDOM
    sbrc r24,7
    rjmp 2f
    rcall .Lcpu_random
    andi r24,1
    ori r24,128
    STG G_M1_RANDOM,r24
2:  rcall .Lcpu_random
    ldi r24,1
    call FighterIdentity
    mov r16,r24         /* identity */
    lds r24,game_seconds
    clr r25
3:  cpi r24,10
    brlo 4f
    subi r24,10
    inc r25
    rjmp 3b
4:  swap r25
    or r24,r25
    mov r15,r24         /* clock, packed BCD */
    LDG r14,G_M1_RANDOM
    ldi r24,1
    and r14,r24         /* seed */
    LDG r11,CPU+F_HP
    clr r10             /* hp band: (hp-1)>>5, 0 for none */
    mov r24,r11
    tst r24
    breq 5f
    dec r24
    swap r24
    lsr r24
    andi r24,7
    mov r10,r24
5:  /* mood: the selector, or a bit by clock phase, life gap and band */
    ldi r20,2
    rcall .Lrec_row
    add r24,r14
    adc r25,r1
    subi r24,lo8(-(CPU_MOOD_SEL))
    sbci r25,hi8(-(CPU_MOOD_SEL))
    call ss4_meta_byte
    mov r13,r24
    andi r24,1
    ldi r25,2
    cp r13,r25
    mov r13,r24
    breq 6f
    rjmp .Lrec_choice
6:
    clr r12             /* phase */
.Lrec_phase:
    ldi r24,3
    cp r12,r24
    brsh 7f
    ldi r20,6
    rcall .Lrec_row
    ldi r22,3
    mul r14,r22
    add r24,r0
    adc r25,r1
    clr r1
    add r24,r12
    adc r25,r1
    subi r24,lo8(-(CPU_MOOD_THRESH))
    sbci r25,hi8(-(CPU_MOOD_THRESH))
    call ss4_meta_byte
    cp r15,r24
    brlo 7f
    inc r12
    rjmp .Lrec_phase
7:  LDG r24,F_HP
    clr r25
    sub r24,r11
    sbc r25,r1          /* gap = opponent - hp */
    clr r22
    cpi r24,11
    cpc r25,r1
    brlt 8f
    inc r22
    rjmp 9f
8:  cpi r24,lo8(-10)
    ldi r23,hi8(-10)
    cpc r25,r23
    brge 9f
    ldi r22,2
9:  ldi r24,3
    mul r10,r24
    mov r9,r0
    clr r1
    add r9,r22          /* entry */
    ldi r20,24
    rcall .Lrec_row
    ldi r22,12
    mul r14,r22
    add r24,r0
    adc r25,r1
    ldi r22,3
    mul r12,r22
    add r24,r0
    adc r25,r1
    clr r1
    mov r22,r9
    lsr r22
    lsr r22
    lsr r22
    add r24,r22
    adc r25,r1
    subi r24,lo8(-(CPU_MOOD_BITS))
    sbci r25,hi8(-(CPU_MOOD_BITS))
    call ss4_meta_byte
    mov r22,r9
    andi r22,7
    breq 2f
1:  lsr r24
    dec r22
    brne 1b
2:  andi r24,1
    mov r13,r24
.Lrec_choice:
    /* rank by clock and band, then a weighted bucket for the move */
    mov r24,r15
    tst r24
    breq 1f
    dec r24
1:  swap r24
    andi r24,15
    cpi r24,6
    brlo 2f
    ldi r24,5
2:  lsl r24
    lsl r24
    lsl r24
    add r24,r10
    clr r25
    subi r24,lo8(-(CPU_RANK))
    sbci r25,hi8(-(CPU_RANK))
    call ss4_meta_byte
    mov r12,r24         /* rank */
    LDG r9,G_RANDOM     /* roll */
    clr r8              /* bucket */
3:  ldi r24,7
    cp r8,r24
    brsh 4f
    mov r24,r12
    lsl r24
    lsl r24
    lsl r24
    add r24,r8
    clr r25
    subi r24,lo8(-(CPU_WEIGHTS))
    sbci r25,hi8(-(CPU_WEIGHTS))
    call ss4_meta_byte
    cp r9,r24
    brlo 4f
    sub r9,r24
    inc r8
    rjmp 3b
4:  ldi r20,16
    rcall .Lrec_row
    mov r22,r13
    swap r22
    lsr r22
    add r22,r8
    add r24,r22
    adc r25,r1
    subi r24,lo8(-(CPU_RECOVERY))
    sbci r25,hi8(-(CPU_RECOVERY))
    call ss4_meta_byte
    ori r24,128
    /* Roll away from the opponent's live position. */
    LDG r18,CPU+F_X
    LDG r19,CPU+F_X+1
    LDG r20,F_X
    LDG r21,F_X+1
    cp r20,r18
    cpc r21,r19
    brge 5f
    ori r24,16
5:  STG DP_STEP,r24
    STG DP_TIMER,r1
.Lrec_play:
    LDG r18,DP_STEP
    mov r24,r18
    andi r24,7
    cpi r24,1
    brne 1f
    ldi r24,16
    rjmp .Lcpu_byte
1:  cpi r24,2
    breq 2f
    cpi r24,3
    brne 4f
2:  ldi r25,128
    sbrc r18,4
    ldi r25,64
    cpi r24,3
    brne 3f
    ldi r24,0xc0
    eor r25,r24
3:  mov r24,r25
    rjmp .Lcpu_byte
4:  cpi r24,4
    brne .Lcpu_zero
    /* Crouch, pressing A every four fields from one past the window. */
    ldi r24,32
    LDG r25,CPU+F_AGE
    cp r17,r25
    brsh .Lcpu_byte3
    sub r25,r17
    dec r25
    sbrs r25,2
    ori r24,1
.Lcpu_byte3:
    rjmp .Lcpu_byte
.Lrec_row:      /* r25:r24 = identity (r16) * r20 */
    mul r16,r20
    movw r24,r0
    clr r1
    ret
.Lcpu_random:   /* game.random = random*17+43 -> r24 */
    LDG r24,G_RANDOM
    mov r25,r24
    swap r25
    andi r25,0xf0
    add r24,r25
    subi r24,-43
    STG G_RANDOM,r24
    ret
.Lcpu_zero:
    clr r24
    clr r25
.Lcpu_ret:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,18
    jmp __epilogue_restores__
.size Ss4CpuInput,.-Ss4CpuInput

/* Ss4Overlap(a r25:r24, b r23:r22, dx r21:r20, dy r19:r18, faces r16): 1
 * when box a, mirrored by faces bit 0, overlaps box b, mirrored by bit 1,
 * at offset dx, dy (quarter units); edges are signed bytes. */
.section .text.Ss4Overlap,"ax",@progbits
.global Ss4Overlap
.type Ss4Overlap,@function
Ss4Overlap:
    push r28
    push r29
    movw r30,r24
    movw r26,r22
    ldd r22,Z+BOX_LEFT
    ldd r23,Z+BOX_RIGHT
    sbrs r16,0
    rjmp 1f
    mov r0,r22
    mov r22,r23
    neg r22
    mov r23,r0
    neg r23
1:  adiw r26,BOX_LEFT
    ld r28,X+
    ld r29,X+
    sbrs r16,1
    rjmp 2f
    mov r0,r28
    mov r28,r29
    neg r28
    mov r29,r0
    neg r29
2:  mov r24,r22
    mov r25,r29
    rcall .Lov_span
    cp r20,r24
    cpc r21,r25
    brlt .Lov_no
    mov r24,r23
    mov r25,r28
    rcall .Lov_span
    cp r24,r20
    cpc r25,r21
    brlt .Lov_no
    ld r28,X+           /* b bottom */
    ld r29,X            /* b top */
    ldd r24,Z+BOX_LEFT+2
    mov r25,r29
    rcall .Lov_span
    cp r18,r24
    cpc r19,r25
    brlt .Lov_no
    ldd r24,Z+BOX_LEFT+3
    mov r25,r28
    rcall .Lov_span
    cp r24,r18
    cpc r25,r19
    brlt .Lov_no
    ldi r24,1
    rjmp 3f
.Lov_no:
    ldi r24,0
3:  pop r29
    pop r28
    ret
.Lov_span:      /* r25:r24 = (signed r24 - signed r25) * 4; uses r0 */
    mov r0,r25
    clr r25
    sbrc r24,7
    com r25
    sub r24,r0
    sbc r25,r1
    sbrc r0,7
    inc r25
    lsl r24
    rol r25
    lsl r24
    rol r25
    ret
.size Ss4Overlap,.-Ss4Overlap

/* Ss4ApplyFrame(i r24): Ss4Apply with the current frame's height and dx,
 * dx mirrored by facing. Ss4Apply(i r24, height r22, dx r20): lift from
 * height (15/28 of it, rounded up), the landing and bounce sounds, then
 * Ss4Move: x in half pixels kept within 256 of the other fighter and in
 * the arena, the half pixel in fraction. */
.section .text.Ss4Apply,"ax",@progbits
.global Ss4ApplyFrame
.type Ss4ApplyFrame,@function
.global Ss4Apply
.type Ss4Apply,@function
Ss4ApplyFrame:
    ldi r25,P_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r22,Z+P_HEIGHT
    ldd r20,Z+P_DX
    ldi r25,F_SIZE
    mul r24,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(game+F_FACE))
    sbci r27,hi8(-(game+F_FACE))
    ld r25,X
    tst r25
    breq Ss4Apply
    neg r20
Ss4Apply:
    push r16
    push r17
    push r28
    push r29
    mov r17,r24
    mov r16,r20
    ldi r25,15
    mul r22,r25
    movw r24,r0
    clr r1
    adiw r24,14
    ldi r22,28
    clr r23
    call __udivmodhi4   /* r22 = lift */
    ldi r24,F_SIZE
    mul r17,r24
    movw r28,r0
    clr r1
    subi r28,lo8(-(game))
    sbci r29,hi8(-(game))
    ldi r24,P_SIZE
    mul r17,r24
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    mov r26,r17
    clr r27
    subi r26,lo8(-(game_sfx))
    sbci r27,hi8(-(game_sfx))
    ldd r23,Y+F_STATE
    /* Touching down from a jump, fall, rise or knockout: land or bounce. */
    tst r22
    brne .Lap_ko
    ldd r24,Y+F_LIFT
    tst r24
    breq .Lap_ko
    ld r24,X
    tst r24
    brne .Lap_ko
    cpi r23,S_JUMP
    breq 1f
    cpi r23,S_FALL
    breq 2f
    cpi r23,S_DOWNED
    breq 2f
    cpi r23,S_RISE
    breq 2f
    cpi r23,S_KO
    brne .Lap_ko
    ldd r24,Y+F_AIR
    tst r24
    brne .Lap_ko
2:  ldi r24,SOUND_KO_BOUNCE
    ldd r25,Z+P_CLIP
    cpi r25,CLIP_FALL
    brne 3f
1:  ldi r24,SOUND_LAND
3:  st X,r24
.Lap_ko:
    /* An airborne knockout bounces once per frame flagged 128. */
    cpi r23,S_KO
    brne .Lap_lift
    ldd r24,Y+F_AIR
    tst r24
    breq .Lap_lift
    ldd r25,Y+F_HIT_DONE
    ldd r24,Z+P_COUNT
    sbrs r24,7
    rjmp 4f
    sbrc r25,0
    rjmp 5f
    ldi r24,SOUND_KO_BOUNCE
    st X,r24
5:  ori r25,1
    rjmp 6f
4:  andi r25,0xfe
6:  std Y+F_HIT_DONE,r25
.Lap_lift:
    std Y+F_LIFT,r22
    ldd r24,Y+F_X
    ldd r25,Y+F_X+1
    lsl r24
    rol r25
    ldd r18,Z+P_FRACTION
    add r24,r18
    adc r25,r1
    mov r18,r16
    clr r19
    sbrc r18,7
    com r19
    add r24,r18
    adc r25,r19
    lds r18,game+F_X
    lds r19,game+F_X+1
    tst r17
    brne 7f
    ldd r18,Y+F_SIZE+F_X
    ldd r19,Y+F_SIZE+F_X+1
7:  lsl r18
    rol r19
    movw r20,r18
    dec r21
    cp r24,r20
    cpc r25,r21
    brge 8f
    movw r24,r20
8:  inc r19
    cp r18,r24
    cpc r19,r25
    brge 9f
    movw r24,r18
9:  clr r20
    tst r25
    brmi 1f
    cpi r24,lo8(ARENA_RIGHT_X*2+1)
    ldi r21,hi8(ARENA_RIGHT_X*2+1)
    cpc r25,r21
    brge 1f
    mov r20,r24
    andi r20,1
1:  std Z+P_FRACTION,r20
    asr r25
    ror r24
    tst r25
    brpl 2f
    clr r24
    clr r25
    rjmp 3f
2:  cpi r24,lo8(ARENA_RIGHT_X+1)
    ldi r21,hi8(ARENA_RIGHT_X+1)
    cpc r25,r21
    brlt 3f
    ldi r24,lo8(ARENA_RIGHT_X)
    ldi r25,hi8(ARENA_RIGHT_X)
3:  std Y+F_X,r24
    std Y+F_X+1,r25
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size Ss4Apply,.-Ss4ApplyFrame

/* Ss4RageTick(i r24): Rage runs down while fighter i is free to act or
 * jumping without attacking, emptying the gauge when it ends; the meter
 * flashes with tick bit 2 while it runs. */
.section .text.Ss4RageTick,"ax",@progbits
.global Ss4RageTick
.type Ss4RageTick,@function
Ss4RageTick:
    mov r26,r24
    lsl r26
    clr r27
    subi r26,lo8(-(ss4_rage_left))
    sbci r27,hi8(-(ss4_rage_left))
    ld r18,X+
    ld r19,X
    sbiw r26,1
    mov r20,r18
    or r20,r19
    breq 3f
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ldd r25,Z+F_STATE
    cpi r25,S_IDLE
    breq 1f
    cpi r25,S_WALK
    breq 1f
    cpi r25,S_CROUCH
    breq 1f
    cpi r25,S_JUMP
    brne 3f
    ldd r25,Z+F_AIR
    tst r25
    brne 3f
1:  subi r18,1
    sbc r19,r1
    st X+,r18
    st X,r19
    mov r20,r18
    or r20,r19
    brne 3f
    mov r26,r24
    lsl r26
    clr r27
    subi r26,lo8(-(ss4_rage))
    sbci r27,hi8(-(ss4_rage))
    st X+,r1
    st X,r1
    mov r30,r24
    clr r31
    subi r30,lo8(-(game+G_SUPER))
    sbci r31,hi8(-(game+G_SUPER))
    st Z,r1
3:  /* r20 = left != 0 */
    tst r20
    breq 4f
    lds r20,game+G_TICK
    andi r20,4
4:  mov r30,r24
    clr r31
    subi r30,lo8(-(game_meter_flash))
    sbci r31,hi8(-(game_meter_flash))
    st Z,r20
    ret
.size Ss4RageTick,.-Ss4RageTick

/* AudioRefill: top up the music ring (192 bytes) and both effect rings
 * (102 bytes each) from SPI RAM, in bursts up to each ring's end. At the
 * end of a music segment the next one starts (marking the ring position
 * for the consumer), or the music ends. Run before every scanline unit, so
 * a full ring returns at once. */
#define MUSIC_RING 192
#define SFX_RING 102
.section .text.AudioRefill,"ax",@progbits
.global AudioRefill
.type AudioRefill,@function
/* r16 head, r24 tail, r22 size -> r17 free bytes (one slot stays empty) */
.Lring_space:
    mov r17,r24
    sub r17,r16
    dec r17
    cp r16,r24
    brlo 1f
    add r17,r22
1:  ret
/* r24 bytes to the ring's end, r17 free, r19:r18 bytes left -> r15 burst */
.Lburst:
    cp r17,r24
    brsh 1f
    mov r24,r17
1:  tst r19
    brne 2f
    cp r18,r24
    brsh 2f
    mov r24,r18
2:  mov r15,r24
    ret
/* Z = u32 position: AudioRead(*Z, r21:r20, r15), then *Z += r15 */
.Lburst_read:
    push r30
    push r31
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    mov r18,r15
    clr r19
    call AudioRead
    pop r31
    pop r30
    ld r24,Z
    add r24,r15
    st Z+,r24
    ldi r25,3
3:  ld r24,Z
    adc r24,r1
    st Z+,r24
    dec r25
    brne 3b
    ret

AudioRefill:
    push r14
    push r15
    push r16
    push r17
    lds r16,audio_music_head
    lds r24,audio_music_tail
    ldi r22,MUSIC_RING
    rcall .Lring_space
.Lmusic:
    tst r17
    brne 0f
    rjmp .Lmusic_done
0:
    lds r18,music_left
    lds r19,music_left+1
    lds r20,music_left+2
    lds r21,music_left+3
    mov r24,r20
    or r24,r21
    breq 1f
    ser r19             /* 64 KiB or more left: plenty */
1:  mov r24,r18
    or r24,r19
    breq .Lmusic_done
    ldi r24,MUSIC_RING
    sub r24,r16
    rcall .Lburst
    ldi r20,lo8(audio_music_ring)
    ldi r21,hi8(audio_music_ring)
    add r20,r16
    adc r21,r1
    ldi r30,lo8(music_pos)
    ldi r31,hi8(music_pos)
    rcall .Lburst_read
    add r16,r15
    cpi r16,MUSIC_RING
    brne 2f
    clr r16
2:  sts audio_music_head,r16
    sub r17,r15
    /* music_left -= burst */
    ldi r30,lo8(music_left)
    ldi r31,hi8(music_left)
    ld r24,Z
    sub r24,r15
    st Z+,r24
    ldi r25,3
    clr r14
3:  ld r24,Z
    sbc r24,r1
    st Z+,r24
    or r14,r24
    dec r25
    brne 3b
    lds r24,music_left
    or r14,r24
    brne .Lmusic
    /* The segment is done: the next, the loop point, or the end. */
    lds r24,producer_segment
    inc r24
    breq 4f
    lds r25,music_end
    cp r24,r25
    brlo 5f
4:  lds r24,music_loop
5:  sts producer_segment,r24
    cpi r24,255
    brne 6f
    ldi r24,1
    sts audio_music_eof,r24
    rjmp .Lmusic
6:  sts audio_music_reset_at,r16
    ldi r24,1
    sts audio_music_reset_pending,r24
    call MusicSegment
    rjmp .Lmusic
.Lmusic_done:
    clr r14             /* effect lane */
.Lsfx_lane:
    mov r30,r14
    clr r31
    subi r30,lo8(-(audio_sfx_head))
    sbci r31,hi8(-(audio_sfx_head))
    ld r16,Z
    mov r30,r14
    clr r31
    subi r30,lo8(-(audio_sfx_tail))
    sbci r31,hi8(-(audio_sfx_tail))
    ld r24,Z
    ldi r22,SFX_RING
    rcall .Lring_space
.Lsfx:
    tst r17
    breq .Lsfx_next
    mov r30,r14
    lsl r30
    clr r31
    subi r30,lo8(-(sfx_left))
    sbci r31,hi8(-(sfx_left))
    ld r18,Z+
    ld r19,Z
    mov r24,r18
    or r24,r19
    breq .Lsfx_next
    ldi r24,SFX_RING
    sub r24,r16
    rcall .Lburst
    ldi r24,SFX_RING
    mul r14,r24
    movw r20,r0
    clr r1
    subi r20,lo8(-(audio_sfx_ring))
    sbci r21,hi8(-(audio_sfx_ring))
    add r20,r16
    adc r21,r1
    mov r30,r14
    lsl r30
    lsl r30
    clr r31
    subi r30,lo8(-(sfx_pos))
    sbci r31,hi8(-(sfx_pos))
    rcall .Lburst_read
    add r16,r15
    cpi r16,SFX_RING
    brne 1f
    clr r16
1:  mov r30,r14
    clr r31
    subi r30,lo8(-(audio_sfx_head))
    sbci r31,hi8(-(audio_sfx_head))
    st Z,r16
    sub r17,r15
    mov r30,r14
    lsl r30
    clr r31
    subi r30,lo8(-(sfx_left))
    sbci r31,hi8(-(sfx_left))
    ld r24,Z
    ldd r25,Z+1
    sub r24,r15
    sbc r25,r1
    st Z,r24
    std Z+1,r25
    or r24,r25
    brne .Lsfx
    mov r30,r14
    clr r31
    subi r30,lo8(-(audio_sfx_eof))
    sbci r31,hi8(-(audio_sfx_eof))
    ldi r24,1
    st Z,r24
    rjmp .Lsfx
.Lsfx_next:
    inc r14
    ldi r24,2
    cp r14,r24
    brsh 0f
    rjmp .Lsfx_lane
0:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size AudioRefill,.-AudioRefill

/* Ss4SpecialInput(i r24, motion r22, quarter r20, move r18) -> r24 1 when a
 * special move, a desperation art or the tornado starts. Bare-handed
 * fighters have none. The direct or quarter-circle motion's table entry
 * picks the special; Haohmaru's old uppercut has none. */
#if !HAS_ART_CUES || !HAS_WEAPONS || SI_SWING_ROW != 16
#error Ss4SpecialInput assumes art cues, weapons and 16 swing sounds a fighter
#endif
.section .text.Ss4SpecialInput,"ax",@progbits
.global Ss4SpecialInput
.type Ss4SpecialInput,@function
/* Z += r17 (the fighter slot) * r25 */
.Lsi_slot:
    mul r17,r25
    add r30,r0
    adc r31,r1
    clr r1
    ret
/* Z = &game + r30 offset + r17 (the fighter slot) */
.Lsi_game:
    add r30,r17
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* r24 = ss4_special_lookup[r13][r16][r14] */
.Lsi_lookup:
    mov r24,r13
    swap r24            /* 16 entries a fighter */
    mov r25,r16
    lsl r25
    lsl r25
    add r24,r25
    add r24,r14
    ldi r25,0
    subi r24,lo8(-(SI_LOOKUP))
    sbci r25,hi8(-(SI_LOOKUP))
    jmp ss4_meta_byte
Ss4SpecialInput:
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    mov r16,r22
    mov r15,r20
    mov r14,r18
    ldi r30,G_BARE
    rcall .Lsi_game
    ld r24,Z
    sbrc r24,0
    rjmp .Lsi_none
    mov r24,r17
    call FighterIdentity
    mov r13,r24
    ldi r24,4
    cp r14,r24
    brlo 0f
    rjmp .Lsi_tornado
0:  ldi r24,255         /* special */
    cpi r16,2
    brsh 1f
    rcall .Lsi_lookup
1:  mov r12,r24
    clr r11             /* r11: the old uppercut */
    mov r25,r13
    or r25,r16
    or r25,r14
    brne 2f
    inc r11
    rjmp 3f
2:  cpi r24,255
    brne 3f
    ldi r25,4
    cp r15,r25
    brsh 3f
    mov r16,r15
    rcall .Lsi_lookup
    mov r12,r24
3:  mov r24,r12
    cpi r24,255
    breq 4f
    cpi r24,ART_BASE
    brlo 4f
    /* A desperation art; Kazuki's flame arts spend stored flames. */
    subi r24,ART_BASE
    mov r22,r24
    subi r24,FLAME_ART  /* kind */
    cpi r24,2
    brsh 5f
    ldi r30,lo8(game+G_FLAMES)
    ldi r31,hi8(game+G_FLAMES)
    ldi r25,G_REACTION_STRIDE
    rcall .Lsi_slot
    ld r25,Z            /* count */
    cp r14,r25
    brsh 6f
    mov r25,r14
6:  tst r25
    breq 5f
    lsl r24
    add r22,r24
    add r22,r25
    subi r22,-3
5:  mov r24,r17
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    jmp Ss4ArtStart
4:  tst r11
    brne 7f
    cpi r24,255
    brne 7f
    rjmp .Lsi_tornado
7:  /* A special move. */
    ldi r30,lo8(ss4+P_MOTION)
    ldi r31,hi8(ss4+P_MOTION)
    ldi r25,P_SIZE
    rcall .Lsi_slot
    st Z,r1
    ldi r30,lo8(game+G_QCF_TIMER)
    ldi r31,hi8(game+G_QCF_TIMER)
    ldi r25,G_MOTION_STRIDE
    rcall .Lsi_slot
    st Z,r1
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lsi_game
    st Z,r12
    ldi r30,G_NMOVE0
    rcall .Lsi_game
    ldi r24,2
    st Z,r24
    ldi r20,HAOH_UPPERCUT
    tst r11
    brne 8f
    ldi r25,SPECIAL_SIZE
    mul r12,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(SI_CLIP))
    sbci r25,hi8(-(SI_CLIP))
    call ss4_meta_byte
    mov r20,r24
8:  mov r24,r17
    ldi r22,S_UPPERCUT
    call Ss4State
    ldi r24,SOUND_UPPERCUT
    mov r25,r13
    or r25,r16
    breq 9f
    mov r24,r13
    swap r24
    add r24,r14
    ldi r25,0
    subi r24,lo8(-(SI_SWING))
    sbci r25,hi8(-(SI_SWING))
    call ss4_meta_byte
9:  rcall .Lsi_sfx
    mov r24,r12
    subi r24,SND_BASE
    cpi r24,SYS_BASE-SND_BASE
    brsh 10f
    ldi r25,SI_SFX_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(SI_SFX))
    sbci r25,hi8(-(SI_SFX))
    call ss4_meta_byte
    rcall .Lsi_sfx
    rjmp .Lsi_apply
10: mov r24,r12
    cpi r24,SND_BASE
    brsh .Lsi_apply1
    lsl r24
    ldi r25,0
    subi r24,lo8(-(SI_CUE))
    sbci r25,hi8(-(SI_CUE))
    movw r12,r24
    call ss4_meta_byte
    tst r24
    breq .Lsi_apply
    movw r22,r12
    mov r24,r17
    call Ss4CueLater
.Lsi_apply1:
    rjmp .Lsi_apply
.Lsi_sfx:
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game_sfx))
    sbci r31,hi8(-(game_sfx))
    st Z,r24
    ret
.Lsi_tornado:
    /* Haohmaru's tornado: a quarter circle forward with a slash. */
    tst r13
    brne .Lsi_none
    ldi r24,2
    cp r15,r24
    brne .Lsi_none
    ldi r24,3
    cp r14,r24
    brsh .Lsi_none
    ldi r30,lo8(game+G_P0_ACTIVE)
    ldi r31,hi8(game+G_P0_ACTIVE)
    ldi r25,PROJ_STRIDE
    rcall .Lsi_slot
    ld r24,Z
    tst r24
    brne .Lsi_none
    ldi r30,G_SHOT_FRACTION
    rcall .Lsi_game
    ld r24,Z
    tst r24
    brne .Lsi_none
    ldi r30,lo8(game+G_QCF_TIMER)
    ldi r31,hi8(game+G_QCF_TIMER)
    ldi r25,G_MOTION_STRIDE
    rcall .Lsi_slot
    st Z,r1
    ldi r30,G_SHOT_STRENGTH
    rcall .Lsi_game
    st Z,r14
    ldi r25,TORNADO_SIZE
    mul r14,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(SI_TORNADO_CAST))
    sbci r25,hi8(-(SI_TORNADO_CAST))
    call ss4_meta_byte
    mov r20,r24
    mov r24,r17
    ldi r22,S_FIREBALL
    call Ss4State
    ldi r24,SOUND_TORNADO_CAST
    rcall .Lsi_sfx
.Lsi_apply:
    ldi r30,lo8(ss4+P_HEIGHT)
    ldi r31,hi8(ss4+P_HEIGHT)
    ldi r25,P_SIZE
    rcall .Lsi_slot
    ld r22,Z
    mov r24,r17
    ldi r20,0
    call Ss4Apply
    ldi r24,1
    rjmp .Lsi_done
.Lsi_none:
    ldi r24,0
.Lsi_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    ret
.size Ss4SpecialInput,.-Ss4SpecialInput

/* Ss4ComboHit(i r24, input r23:r22, contact r21:r20, rage r18): a hit of
 * the C+D combination route lands (contact bit 6). A standing or crouching
 * defender holding back guards it; otherwise damage, scaled by the route's
 * random column, the node's own reaction or the shared fall/hit clip, and
 * the hit sounds. */
#if !HAS_COMBO_CUES
#error Ss4ComboHit assumes combo cues
#endif
#define CH_ATTACK 1     /* Y+1: Ss4Impact of the attacker, later the victim's */
#define CH_DEFENSE (1+IMP_SIZE)
#define CH_MASKS (1+2*IMP_SIZE)     /* falls, scaled */
#define CH_KIND (CH_MASKS+2)
#define CH_CLIP (CH_MASKS+3)
#define CH_FRAME (CH_MASKS+3)
.section .text.Ss4ComboHit,"ax",@progbits
.global Ss4ComboHit
.type Ss4ComboHit,@function
/* Z = &game.fighter[r24] */
.Lch_fighter:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* Z = &game + r30 + r24 */
.Lch_game:
    add r30,r24
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* Z = &game.reaction[r15].forced */
.Lch_forced:
    ldi r25,G_REACTION_STRIDE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    ret
/* r24 = game_sfx[r15] */
.Lch_sfx:
    mov r30,r15
    ldi r31,0
    subi r30,lo8(-(game_sfx))
    sbci r31,hi8(-(game_sfx))
    st Z,r24
    ret
/* Ss4ComboRead(r24, offset r23:r22, Y+r20, r18 bytes) */
.Lch_read:
    movw r30,r28
    add r30,r20
    adc r31,r1
    movw r20,r30
    jmp Ss4ComboRead
Ss4ComboHit:
    ldi r26,CH_FRAME
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__+(18-16)*2
1:  mov r17,r24             /* i */
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    movw r12,r22            /* input */
    movw r10,r20            /* contact */
    mov r9,r18              /* rage */
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lch_game
    ld r8,Z                 /* node */
    mov r7,r20
    lsr r7
    lsr r7
    ldi r25,7
    and r7,r25              /* phase */
    ldi r25,1               /* r5: 1<<phase */
    mov r24,r7
2:  subi r24,1
    brcs 3f
    lsl r25
    rjmp 2b
3:  mov r5,r25
    mov r24,r17
    rcall .Lch_fighter
    ldd r24,Z+F_HIT_DONE
    or r24,r5
    std Z+F_HIT_DONE,r24
    ld r20,Z                /* a->x */
    ldd r21,Z+1
    mov r24,r15
    rcall .Lch_fighter
    ld r22,Z
    ldd r23,Z+1
    ldi r24,0
    cp r20,r22
    cpc r21,r23
    brge 4f
    ldi r24,1
4:  mov r14,r24             /* forced: the attacker on the left */
    rcall .Lch_forced
    st Z,r14
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_LIFT
    tst r24
    breq 0f
    rjmp .Lch_hit
0:  ldd r24,Z+F_STATE
    cpi r24,S_IDLE
    breq 5f
    cpi r24,S_WALK
    breq 5f
    cpi r24,S_CROUCH
    breq 5f
    cpi r24,S_BLOCK
    breq 5f
    cpi r24,S_CBLOCK
    breq 5f
    rjmp .Lch_hit
5:  ldi r24,lo8(PAD_LEFT)
    ldi r25,hi8(PAD_LEFT)
    sbrs r14,0
    rjmp 6f
    ldi r24,lo8(PAD_RIGHT)
    ldi r25,hi8(PAD_RIGHT)
6:  and r24,r12
    and r25,r13
    or r24,r25
    brne 0f
    rjmp .Lch_hit
0:  /* Guarded. */
    movw r24,r28
    adiw r24,CH_ATTACK
    mov r22,r17
    ldi r20,0
    ldi r18,0
    call Ss4ImpactAt
    movw r24,r28
    adiw r24,CH_DEFENSE
    mov r22,r15
    ldi r20,0
    movw r30,r12
    andi r30,lo8(PAD_DOWN)
    andi r31,hi8(PAD_DOWN)
    or r30,r31
    breq 7f
    ldi r20,8
7:  ldi r18,0
    call Ss4ImpactAt
    mov r24,r17
    ldi r30,G_PENDING_NORMAL
    rcall .Lch_game
    st Z,r1
    mov r24,r17
    ldi r30,G_COMBO_HITS
    rcall .Lch_game
    st Z,r1
    mov r24,r17
    ldi r30,G_JUGGLE_HITS
    rcall .Lch_game
    st Z,r1
    ldd r20,Y+CH_ATTACK+IMP_REBOUND
    cpi r20,255
    breq 8f
    mov r24,r17
    ldi r22,S_PUNCH
    call Ss4State
    rjmp 9f
8:  ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_FREEZE))
    sbci r31,hi8(-(ss4+P_FREEZE))
    ldd r24,Y+CH_ATTACK+IMP_GUARD_PAUSE
    st Z,r24
9:  ldi r22,S_BLOCK
    movw r30,r12
    andi r30,lo8(PAD_DOWN)
    andi r31,hi8(PAD_DOWN)
    or r30,r31
    breq 10f
    ldi r22,S_CBLOCK
10: mov r24,r15
    ldd r20,Y+CH_DEFENSE+IMP_GUARD
    call Ss4State
    mov r24,r15
    rcall .Lch_fighter
    ld r20,Z
    ldd r21,Z+1
    mov r24,r17
    rcall .Lch_fighter
    ldd r16,Z+F_FACE
    mov r24,r15
    ldi r22,FX_GUARD
    ldi r18,46
    call Ss4Visual
    mov r24,r17
    call FighterIdentity
    ldi r25,CH_GUARD_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(CH_GUARD_SFX))
    sbci r25,hi8(-(CH_GUARD_SFX))
    call ss4_meta_byte
    rcall .Lch_sfx
    rjmp .Lch_done
.Lch_hit:
    mov r24,r15
    rcall .Lch_fighter
    ldd r20,Z+F_HP
    mov r24,r17
    mov r22,r11             /* raw: contact>>8 */
    mov r18,r9
    mov r25,r10
    andi r25,3
    ldi r16,0
    cpi r25,2
    brne 11f
    ldi r16,1
11: call Ss4Damage
    mov r6,r24              /* damage */
    mov r24,r17
    ldi r25,COMBO_NODE_BYTES
    mul r8,r25
    movw r22,r0
    clr r1
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    ldi r20,CH_MASKS
    ldi r18,2
    rcall .Lch_read
    ldi r24,3
    mul r7,r24
    movw r22,r0
    ldi r24,COMBO_NODE_BYTES
    mul r8,r24
    add r22,r0
    adc r23,r1
    clr r1
    subi r22,lo8(-5)
    sbci r23,hi8(-5)
    mov r24,r17
    ldi r20,CH_KIND
    ldi r18,1
    rcall .Lch_read
    /* The route's random column scales the hits it marks. */
    lds r24,game+G_DAMAGE_RANDOM
    sbrc r17,0
    swap r24
    andi r24,15
    breq 12f
    ldd r25,Y+CH_MASKS+1
    and r25,r5
    breq 12f
    ldi r25,0
    subi r24,lo8(-(CH_RATES))
    sbci r25,hi8(-(CH_RATES))
    call ss4_meta_byte
    mov r22,r24
    mov r24,r6
    call Ss4ScaleDamage
    mov r6,r24
12: mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_HP
    sub r24,r6
    brsh 13f
    ldi r24,0
13: std Z+F_HP,r24
    mov r24,r15
    mov r22,r6
    call Ss4RageGain
    mov r24,r17
    rcall .Lch_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_COMBO
    brne 14f
    mov r24,r17
    ldi r30,G_JUGGLE_HITS
    rcall .Lch_game
    ld r24,Z
    ori r24,128
    st Z,r24
14: mov r24,r17
    rcall .Lch_fighter
    ldd r16,Z+F_FACE
    mov r24,r15
    rcall .Lch_fighter
    ld r20,Z
    ldd r21,Z+1
    ldd r25,Z+F_LIFT
    ldi r18,46
    sub r18,r25
    subi r20,lo8(7)
    sbci r21,hi8(7)
    tst r16
    breq 15f
    subi r20,lo8(-14)
    sbci r21,hi8(-14)
15: mov r24,r15
    ldi r22,FX_HIT
    call Ss4Visual
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_HP
    tst r24
    brne 16f
    ldi r24,SOUND_KO
    rcall .Lch_sfx
    mov r24,r15
    ldi r22,0
    call Ss4Knockout
    rjmp .Lch_push
16: mov r24,r17
    call FighterIdentity
    ldi r25,CH_SOUND_FIGHTER
    mul r24,r25
    movw r22,r0
    ldi r25,CH_SOUND_NODE
    mul r8,r25
    add r22,r0
    adc r23,r1
    clr r1
    add r22,r7
    adc r23,r1
    movw r24,r22
    subi r24,lo8(-(CH_SOUND+2))
    sbci r25,hi8(-(CH_SOUND+2))
    call ss4_meta_byte
    mov r20,r24
    mov r24,r15
    mov r22,r17
    ldi r18,0
    call Ss4Cue
    /* The node's own reaction clip, else the shared knockdown or hit. */
    mov r24,r15
    ldd r22,Y+CH_KIND
    ldi r23,0
    subi r22,lo8(-(27*COMBO_NODE_BYTES))
    sbci r23,hi8(-(27*COMBO_NODE_BYTES))
    ldi r20,CH_CLIP
    ldi r18,1
    rcall .Lch_read
    ldd r4,Y+CH_MASKS
    and r4,r5               /* falls */
    ldd r24,Y+CH_CLIP
    cpi r24,255
    brne 17f
    movw r24,r28
    adiw r24,CH_ATTACK
    mov r22,r15
    ldi r20,0
    ldi r18,0
    call Ss4ImpactAt
    ldi r24,CLIP_KNOCKDOWN
    tst r4
    brne 17f
    ldd r24,Y+CH_ATTACK+IMP_HIT
17: mov r20,r24
    ldi r22,S_HIT
    tst r4
    breq 18f
    ldi r22,S_FALL
18: mov r24,r15
    call Ss4State
.Lch_push:
    rcall .Lvictim_push
.Lch_done:
    adiw r28,CH_FRAME
    ldi r30,16
    jmp __epilogue_restores__+(18-16)*2
.size Ss4ComboHit,.-Ss4ComboHit

.section .text.Ss4ComboHit,"ax",@progbits
/* After a hit: Ss4Apply(r15, its frame's height, its frame's dx mirrored on
 * the reaction's forced side). */
.Lvictim_push:
    /* The victim moves by its new frame, mirrored on the forced side. */
    ldi r25,P_SIZE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r22,Z+P_HEIGHT
    ldd r20,Z+P_DX
    rcall .Lch_forced
    ld r24,Z
    tst r24
    breq 19f
    neg r20
19: mov r24,r15
    jmp Ss4Apply

/* Ss4HitNormal(i r24, move r22, input r21:r20, traded r18, contact r17:r16,
 * rage r14): a slash, kick, special or bare-handed blow lands. The victim
 * guards it standing, crouching (low blows) or standing (overheads) while
 * holding back; otherwise damage, the hit sound, the knockout or reaction
 * clip, and the push. Down attacks and leaps have their own handler. */
#if !HAS_REACTION_MOVES || !HAS_BARE_CUES || BR_ELEM != 2 || EXEC_ELEM != 1 || HIT_M != 4
#error Ss4HitNormal assumes reaction moves, bare cues and the table shapes
#endif
#if !HAS_SPECIAL_FALLS || FALL_ROW != FIGHTERS || FALL_ROWS != SYS_BASE
#error Ss4HitNormal assumes one special fall per direct special and victim
#endif
#define HN_IMPACT 1             /* Y+1: the attacker's Ss4Impact */
#define HN_REACTION (1+IMP_SIZE)  /* the victim's */
#define HN_VICTIM_ID (1+2*IMP_SIZE)
#define HN_OVERHEAD (HN_VICTIM_ID+1) /* the direct special's overhead byte, else 0 */
#define HN_BARE (HN_VICTIM_ID+2)   /* 2 bytes: Ss4BareAt */
#define HN_DAMAGE (HN_VICTIM_ID+4)
#define HN_FRAME HN_DAMAGE
/* flags in r16 */
#define HN_SYSTEM 0
#define HN_ISBARE 1
#define HN_OVER 2
#define HN_GUARD 3
#define HN_AIR 4
#define HN_DIRECT 5
.global Ss4HitNormal
.type Ss4HitNormal,@function
/* r24 = meta byte at the direct special (r4:r3) + r24 */
.Lhn_direct:
    mov r25,r4
    add r24,r3
    adc r25,r1
    jmp ss4_meta_byte
/* r24 = meta byte at the bare impact + r24 */
.Lhn_bare:
    ldd r25,Y+HN_BARE+1
    ldd r30,Y+HN_BARE
    add r24,r30
    adc r25,r1
    jmp ss4_meta_byte
/* r24 = 1 << r24 */
.Lhn_bit:
    mov r25,r24
    ldi r24,1
1:  subi r25,1
    brcs 2f
    lsl r24
    rjmp 1b
2:  ret
/* r24 = the normal phase: 0 for a special */
.Lhn_nphase:
    mov r24,r7
    sbrc r6,0
    clr r24
    ret
/* Z = &ss4[r17] */
.Lhn_mine:
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ret
/* Z set by flag test: input & PAD_DOWN -> Z flag clear when held */
.Lhn_down:
    mov r24,r12
    andi r24,lo8(PAD_DOWN)
    ret
Ss4HitNormal:
    ldi r26,HN_FRAME
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__
1:  movw r10,r16            /* contact: r10 low, r11 raw */
    mov r8,r14              /* rage */
    mov r17,r24             /* i */
    mov r14,r22             /* move */
    movw r12,r20            /* input */
    mov r9,r18              /* traded */
    clr r16                 /* flags */
    rcall .Lch_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_DOWN_ATTACK
    breq 2f
    cpi r24,S_LEAP
    brne 3f
2:  mov r24,r17
    movw r22,r10
    mov r20,r9
    mov r18,r8
    call Ss4DownHit
    rjmp .Lhn_done
3:  clr r6
    cpi r24,S_UPPERCUT
    brne 4f
    inc r6                  /* special */
4:  mov r15,r17
    ldi r24,1
    eor r15,r24             /* victim */
    mov r7,r10
    lsr r7
    lsr r7
    ldi r24,7
    and r7,r24              /* phase */
    mov r24,r17
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lch_game
    ld r5,Z                 /* id */
    clr r3
    clr r4
    std Y+HN_OVERHEAD,r1
    sbrs r6,0
    rjmp 5f
    mov r24,r5
    cpi r24,255
    breq 5f
    ldi r25,SPECIAL_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(SP_BASE))
    sbci r25,hi8(-(SP_BASE))
    mov r3,r24              /* direct: r3 low, r4 high */
    mov r4,r25
    ori r16,1<<HN_DIRECT
    ldi r24,SP_OVERHEAD
    rcall .Lhn_direct
    std Y+HN_OVERHEAD,r24
5:  mov r24,r15
    call FighterIdentity
    std Y+HN_VICTIM_ID,r24
    mov r24,r17
    call FighterIdentity
    mov r2,r24              /* fighter */
    /* The attack's impact, and the victim's reaction clip for it. */
    rcall .Lhn_nphase
    mov r18,r24
    movw r24,r28
    adiw r24,HN_IMPACT
    mov r22,r17
    mov r20,r14
    call Ss4ImpactAt
    mov r24,r14
    subi r24,12
    mov r25,r14
    cpi r25,12
    brsh 6f
    ldi r25,RM_ROW1
    mul r2,r25
    movw r24,r0
    ldd r22,Y+HN_VICTIM_ID
    ldi r23,RM_ROW2
    mul r22,r23
    add r24,r0
    adc r25,r1
    clr r1
    add r24,r14
    adc r25,r1
    subi r24,lo8(-(RMOVES))
    sbci r25,hi8(-(RMOVES))
    call ss4_meta_byte
6:  mov r20,r24
    andi r20,15
    swap r24
    andi r24,15
    mov r18,r24
    rcall .Lhn_nphase
    add r18,r24
    movw r24,r28
    adiw r24,HN_REACTION
    mov r22,r15
    call Ss4ImpactAt
    sbrs r6,0
    rjmp 8f
    ldi r24,STOP0
    tst r7
    breq 7f
    ldi r24,STOP1
7:  sbrs r16,HN_DIRECT
    rjmp 0f
    mov r24,r7
    subi r24,-SP_PAUSE
    rcall .Lhn_direct
0:  std Y+HN_IMPACT+IMP_PAUSE,r24
    ldi r24,255
    std Y+HN_IMPACT+IMP_REBOUND,r24
8:  ldd r24,Y+HN_OVERHEAD
    sbrc r24,2
    ori r16,1<<HN_SYSTEM
    mov r24,r17
    ldi r30,G_BARE
    rcall .Lch_game
    ld r24,Z
    sbrs r24,0
    rjmp 9f
    /* Bare hands: the fist's own impact. */
    ori r16,1<<HN_ISBARE
    mov r24,r17
    mov r22,r14
    mov r20,r7
    call Ss4BareAt
    std Y+HN_BARE,r24
    std Y+HN_BARE+1,r25
    ldi r24,BI_FALL
    rcall .Lhn_bare
    neg r24                 /* carry: a fall */
    ldi r24,0
    ror r24                 /* 128 for a fall */
    std Y+HN_IMPACT+IMP_RAW,r24
    ldi r24,BI_RAW
    rcall .Lhn_bare
    ldd r25,Y+HN_IMPACT+IMP_RAW
    or r24,r25
    std Y+HN_IMPACT+IMP_RAW,r24
    ldi r24,BI_PAUSE
    rcall .Lhn_bare
    std Y+HN_IMPACT+IMP_PAUSE,r24
    ldi r24,255
    std Y+HN_IMPACT+IMP_REBOUND,r24
    ldi r24,BI_GUARD_PAUSE
    rcall .Lhn_bare
    std Y+HN_IMPACT+IMP_GUARD_PAUSE,r24
9:  /* Overheads cannot be guarded crouching. */
    ldd r24,Y+HN_OVERHEAD
    sbrs r16,HN_SYSTEM
    rjmp 10f
    sbrc r24,0
    ori r16,1<<HN_OVER
    rjmp 11f
10: tst r24
    brne 12f
    mov r24,r14
    cpi r24,12
    brsh 12f
    ldi r25,1
    cp r2,r25
    brne 11f
    cpi r24,3
    breq 12f
    cpi r24,7
    brne 11f
12: ori r16,1<<HN_OVER
11: /* forced: the attacker on the left */
    mov r24,r17
    rcall .Lch_fighter
    ld r20,Z
    ldd r21,Z+1
    mov r24,r15
    rcall .Lch_fighter
    ld r22,Z
    ldd r23,Z+1
    ldi r24,0
    cp r20,r22
    cpc r21,r23
    brge 13f
    ldi r24,1
13: mov r23,r24
    rcall .Lch_forced
    st Z,r23
    /* Guard: on the ground, standing or crouching, holding back. */
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_LIFT
    tst r24
    breq 0f
    rjmp .Lhn_guarded
0:  ldd r24,Z+F_STATE
    cpi r24,S_IDLE
    breq 14f
    cpi r24,S_WALK
    breq 14f
    cpi r24,S_CROUCH
    breq 14f
    cpi r24,S_BLOCK
    breq 14f
    cpi r24,S_CBLOCK
    breq 14f
    rjmp .Lhn_guarded
14: mov r24,r12
    sbrc r23,0
    rjmp 15f
    andi r24,lo8(PAD_LEFT)
    rjmp 16f
15: andi r24,lo8(PAD_RIGHT)
16: brne 0f
    rjmp .Lhn_guarded
0:  rcall .Lhn_down
    brne 17f                /* held down: low blows are guarded */
    ldd r24,Y+HN_OVERHEAD
    sbrs r16,HN_SYSTEM
    rjmp 18f
    sbrc r24,1
    rjmp .Lhn_guarded       /* a low system special */
    rjmp 17f
18: mov r24,r14
    subi r24,8
    cpi r24,4
    brsh 17f
    mov r20,r24
    mov r24,r2
    ldi r25,0
    subi r24,lo8(-(LOW_NORMALS))
    sbci r25,hi8(-(LOW_NORMALS))
    call ss4_meta_byte
    mov r25,r20
19: subi r25,1
    brcs 20f
    lsr r24
    rjmp 19b
20: sbrc r24,0
    rjmp .Lhn_guarded       /* a low normal */
17: sbrs r16,HN_OVER
    rjmp 21f
    rcall .Lhn_down
    brne .Lhn_guarded       /* an overhead, crouching */
21: ori r16,1<<HN_GUARD
.Lhn_guarded:
    mov r24,r7
    rcall .Lhn_bit
    mov r20,r24
    mov r24,r17
    rcall .Lch_fighter
    ldd r24,Z+F_HIT_DONE
    or r24,r20
    std Z+F_HIT_DONE,r24
    /* The spark: guard or hit, high or low. */
    push r16
    ldi r22,FX_HIT
    sbrc r16,HN_GUARD
    ldi r22,FX_GUARD
    ldd r16,Z+F_FACE
    mov r24,r15
    rcall .Lch_fighter
    ld r20,Z
    ldd r21,Z+1
    subi r20,lo8(7)
    sbci r21,hi8(7)
    tst r16
    breq 22f
    subi r20,lo8(-14)
    sbci r21,hi8(-14)
22: ldi r18,46
    mov r24,r14
    subi r24,8
    cpi r24,4
    brsh 23f
    ldi r18,59
23: ldd r24,Z+F_LIFT
    sub r18,r24
    mov r24,r15
    call Ss4Visual
    pop r16
    sbrs r16,HN_GUARD
    rjmp .Lhn_hit
    /* Guarded. */
    mov r24,r14
    cpi r24,12
    brlo 24f
    std Y+HN_IMPACT+IMP_GUARD_PAUSE,r1
    subi r24,12
24: mov r10,r24             /* the guard sound's move */
    tst r9
    brne 26f
    ldd r22,Y+HN_IMPACT+IMP_REBOUND
    cpi r22,255
    breq 25f
    rcall .Lhn_mine
    movw r24,r30
    call Ss4Start
    rjmp 26f
25: rcall .Lhn_mine
    ldd r24,Y+HN_IMPACT+IMP_GUARD_PAUSE
    std Z+P_FREEZE,r24
26: ldi r25,CH_GUARD_ROW
    mul r2,r25
    movw r24,r0
    clr r1
    add r24,r10
    adc r25,r1
    subi r24,lo8(-(CH_GUARD_SFX))
    sbci r25,hi8(-(CH_GUARD_SFX))
    call ss4_meta_byte
    rcall .Lch_sfx
    sbrs r16,HN_ISBARE
    rjmp 27f
    mov r24,r17
    mov r22,r14
    ldi r20,4
    call Ss4BareImpactCue
27: ldi r22,S_BLOCK
    rcall .Lhn_down
    breq 28f
    ldi r22,S_CBLOCK
28: mov r24,r15
    ldd r20,Y+HN_REACTION+IMP_GUARD
    call Ss4State
    rjmp .Lhn_done
.Lhn_hit:
    /* A special's first hit confirms the chain unless it is an overhead. */
    sbrs r6,0
    rjmp 29f
    ldd r24,Y+HN_OVERHEAD
    sbrs r16,HN_DIRECT
    rjmp 0f
    tst r24
    brne 29f
0:  mov r24,r17
    rcall .Lch_fighter
    ldd r24,Z+F_HIT_DONE
    ori r24,128
    std Z+F_HIT_DONE,r24
29: mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_LIFT
    tst r24
    breq 30f
    ori r16,1<<HN_AIR
30: mov r22,r11             /* raw from the contact, else the impact's */
    tst r22
    brne 32f
    ldd r22,Y+HN_IMPACT+IMP_RAW
    andi r22,127
    sbrs r16,HN_AIR
    rjmp 32f
    mov r24,r14
    cpi r24,2
    brne 32f
    ldi r24,lo8(AIR_RAW)
    ldi r25,hi8(AIR_RAW)
    call ss4_meta_byte
    mov r22,r24
32: mov r24,r15
    rcall .Lch_fighter
    ldd r20,Z+F_HP
    mov r24,r17
    mov r18,r8
    push r16
    mov r25,r10
    andi r25,3
    ldi r16,0
    cpi r25,2
    brne 33f
    ldi r16,1
33: call Ss4Damage
    pop r16
    std Y+HN_DAMAGE,r24
    mov r22,r24
    mov r24,r15
    call Ss4RageGain
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_HP
    ldd r25,Y+HN_DAMAGE
    sub r24,r25
    brsh 34f
    ldi r24,0
34: std Z+F_HP,r24
    mov r10,r24             /* the victim's life */
    /* The hit sound. */
    ldi r24,SOUND_KO
    tst r10
    breq 36f
    sbrs r6,0
    rjmp 35f
    sbrc r16,HN_DIRECT
    rjmp 35f
    ldi r24,UPHIT0
    tst r7
    breq 36f
    ldi r24,UPHIT1
    rjmp 36f
35: ldi r25,HIT_F
    mul r2,r25
    movw r22,r0
    clr r1
    mov r24,r14
    lsl r24
    lsl r24                 /* move*HIT_M */
    add r22,r24
    adc r23,r1
    rcall .Lhn_nphase
    add r22,r24
    adc r23,r1
    movw r24,r22
    subi r24,lo8(-(HIT_SFX))
    sbci r25,hi8(-(HIT_SFX))
    call ss4_meta_byte
36: rcall .Lch_sfx
    tst r10
    brne 0f
    rjmp 40f
0:  sbrs r16,HN_DIRECT
    rjmp 37f
    mov r24,r5
    subi r24,SND_BASE
    cpi r24,SYS_BASE-SND_BASE
    brsh 37f
    ldi r25,SI_SFX_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r7
    adc r25,r1
    subi r24,lo8(-(SI_SFX+1))
    sbci r25,hi8(-(SI_SFX+1))
    call ss4_meta_byte
    rcall .Lch_sfx
37: sbrs r16,HN_SYSTEM
    rjmp 38f
    ldd r20,Y+HN_OVERHEAD
    lsr r20
    lsr r20
    lsr r20
    andi r20,3
    mov r18,r7
    inc r18
    mov r24,r15
    mov r22,r17
    call Ss4SystemSound
38: sbrs r16,HN_ISBARE
    rjmp 40f
    ldi r20,5
    mov r24,r7
    cpi r24,2
    breq 39f
    andi r24,1
    subi r24,-2
    mov r20,r24
39: mov r24,r17
    mov r22,r14
    call Ss4BareImpactCue
40: tst r9
    brne 41f
    rcall .Lhn_mine
    ldd r24,Y+HN_IMPACT+IMP_PAUSE
    std Z+P_FREEZE,r24
41: tst r10
    breq 0f
    rjmp .Lhn_react
0:  /* Knocked out: a finish-ready slash stalls for the execution. */
    ldi r22,0
    tst r9
    brne 42f
    mov r24,r17
    ldi r30,G_BARE
    rcall .Lch_game
    ld r24,Z
    sbrc r24,0
    rjmp 42f
    mov r24,r17
    rcall .Lch_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_PUNCH
    brne 42f
    mov r24,r14
    cpi r24,8
    brsh 42f
    ldd r24,Y+HN_VICTIM_ID
    ldi r25,EXEC_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r2
    adc r25,r1
    subi r24,lo8(-(EXEC_MASKS))
    sbci r25,hi8(-(EXEC_MASKS))
    call ss4_meta_byte
    mov r25,r14
43: subi r25,1
    brcs 44f
    lsr r24
    rjmp 43b
44: ldi r22,0
    sbrs r24,0
    rjmp 42f
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_LIFT
    tst r24
    brne 42f
    ldi r22,1
42: mov r24,r15
    call Ss4Knockout
    rjmp .Lhn_push
.Lhn_react:
    sbrs r16,HN_ISBARE
    rjmp .Lhn_special
    /* Bare hands: the victim's own reaction to the fist. */
    ldi r24,BI_REACTION
    rcall .Lhn_bare
    mov r10,r24             /* kind */
    mov r24,r15
    ldi r30,G_BARE
    rcall .Lch_game
    ld r24,Z
    sbrc r24,0
    inc r10
    ldd r24,Y+HN_VICTIM_ID
    ldi r25,BR_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r10
    adc r25,r1
    add r24,r10
    adc r25,r1
    subi r24,lo8(-(BARE_REACT))
    sbci r25,hi8(-(BARE_REACT))
    ldi r18,2
    call ss4_meta_read
    lds r10,walk_cache+240
    lds r11,walk_cache+241  /* index */
    ldi r24,BI_FALL
    rcall .Lhn_bare
    sbrc r16,HN_AIR
    ldi r24,1
    ldi r22,S_HIT
    ldd r20,Y+HN_REACTION+IMP_HIT
    tst r24
    breq 45f
    ldi r22,S_FALL
    ldi r20,CLIP_FALL
45: mov r9,r20              /* primary */
    mov r24,r15
    call Ss4State
    mov r24,r10
    and r24,r11
    cpi r24,255
    breq .Lhn_push1
    mov r24,r15
    ldi r25,P_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ss4))
    sbci r25,hi8(-(ss4))
    mov r22,r9
    movw r20,r10
    call Ss4StartIndex
.Lhn_push1:
    rjmp .Lhn_push
.Lhn_special:
    sbrs r6,0
    rjmp .Lhn_direct_hit
    ldi r24,1
    cp r24,r2
    brlo .Lhn_direct_hit
    sbrs r16,HN_DIRECT
    rjmp 46f
    ldd r24,Y+HN_OVERHEAD
    tst r24
    brne .Lhn_direct_hit
    /* Haohmaru's and Genjuro's rising specials: by strength and phase. */
    clr r10                 /* strength */
47: mov r24,r2
    swap r24
    add r24,r10
    ldi r25,0
    subi r24,lo8(-(SI_LOOKUP))
    sbci r25,hi8(-(SI_LOOKUP))
    call ss4_meta_byte
    cp r24,r5
    breq 48f
    inc r10
    ldi r24,3
    cp r10,r24
    brlo 47b
    clr r10
48: ldi r24,SP_FALL
    rcall .Lhn_direct
    mov r11,r24
    mov r24,r7
    rcall .Lhn_bit
    and r11,r24
    rjmp 49f
46: clr r10
    mov r11,r7              /* fall from the second phase on */
49: ldd r24,Y+HN_VICTIM_ID
    ldi r25,RIS_V
    mul r24,r25
    movw r22,r0
    ldi r25,RIS_F
    mul r2,r25
    add r22,r0
    adc r23,r1
    ldi r25,RIS_S
    mul r10,r25
    add r22,r0
    adc r23,r1
    clr r1
    add r22,r7
    adc r23,r1
    movw r24,r22
    subi r24,lo8(-(RISING))
    sbci r25,hi8(-(RISING))
    call ss4_meta_byte
    mov r20,r24
    rjmp .Lhn_fall_state
.Lhn_direct_hit:
    sbrs r16,HN_DIRECT
    rjmp .Lhn_plain
    ldi r24,SP_FALL
    rcall .Lhn_direct
    mov r11,r24
    mov r24,r7
    rcall .Lhn_bit
    and r11,r24
    ldd r24,Y+HN_VICTIM_ID
    cp r24,r2
    brne 50f
    mov r24,r7
    subi r24,-SP_REACTION
    rcall .Lhn_direct
    mov r20,r24
    rjmp .Lhn_fall_state
50: tst r11
    breq 57f
    /* A different victim's fall: the clip nearest the mirror match. */
    ldi r20,CLIP_KNOCKDOWN
    mov r24,r5
    cpi r24,SYS_BASE
    brsh .Lhn_fall_state
    ldi r25,FALL_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    ldd r22,Y+HN_VICTIM_ID
    add r24,r22
    adc r25,r1
    subi r24,lo8(-(SPECIAL_FALLS))
    sbci r25,hi8(-(SPECIAL_FALLS))
    call ss4_meta_byte
    ldi r20,CLIP_KNOCKDOWN
    cpi r24,255
    breq .Lhn_fall_state
    mov r20,r24
    rjmp .Lhn_fall_state
57: ldd r20,Y+HN_REACTION+IMP_HIT
.Lhn_fall_state:
    ldi r22,S_HIT
    tst r11
    breq 51f
    ldi r22,S_FALL
51: mov r24,r15
    call Ss4State
    rjmp .Lhn_push
.Lhn_plain:
    ldd r24,Y+HN_IMPACT+IMP_RAW
    sbrc r24,7
    rjmp 52f
    sbrs r16,HN_AIR
    rjmp 53f
52: ldi r20,CLIP_FALL
    sbrs r24,7
    rjmp 54f
    ldd r24,Y+HN_VICTIM_ID
    cp r24,r2
    brne 54f
    ldd r20,Y+HN_IMPACT+IMP_HIT
54: ldi r22,S_FALL
    rjmp 55f
53: ldi r22,S_HIT
    ldd r20,Y+HN_REACTION+IMP_HIT
55: mov r24,r15
    call Ss4State
.Lhn_push:
    rcall .Lvictim_push
.Lhn_done:
    adiw r28,HN_FRAME
    ldi r30,18
    jmp __epilogue_restores__
.size Ss4HitNormal,.-Ss4HitNormal

/* Ss4TornadoTick(i r24, input r23:r22): Haohmaru's tornado flies, hits or
 * is guarded (one point of chip), and its victim takes the separate landing
 * damage when it comes down. Desperation-art shots go to Ss4ShotTick. */
#define TT_BOX 1                    /* Y+1: the tornado's Ss4Box */
#define TT_REACTION (1+BOX_SIZE)    /* the victim's Ss4Impact */
#define TT_FRAME (TT_REACTION+IMP_SIZE-1)
.section .text.Ss4TornadoTick,"ax",@progbits
.global Ss4TornadoTick
.type Ss4TornadoTick,@function
/* r24 = meta byte at the tornado profile (r9:r8) + r24 */
.Ltt_profile:
    mov r25,r9
    add r24,r8
    adc r25,r1
    jmp ss4_meta_byte
/* Z = &game.fighter[r15] */
.Ltt_victim:
    ldi r25,F_SIZE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* game_sfx[r15] = r24 */
.Ltt_sfx:
    mov r30,r15
    ldi r31,0
    subi r30,lo8(-(game_sfx))
    sbci r31,hi8(-(game_sfx))
    st Z,r24
    ret
/* Z = &game.shot_fraction[r17] */
.Ltt_fraction:
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_SHOT_FRACTION))
    sbci r31,hi8(-(game+G_SHOT_FRACTION))
    ret
/* X = the shot: &game.projectile[r17] */
.Ltt_shot:
    ldi r25,PROJ_STRIDE
    mul r17,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(game+G_PROJ))
    sbci r27,hi8(-(game+G_PROJ))
    ret
/* Ss4Visual(r17, r22 kind, the victim's x, 46 - its lift, the shot's face) */
.Ltt_visual:
    rcall .Ltt_shot
    adiw r26,PJ_FACE
    ld r16,X
    rcall .Ltt_victim
    ld r20,Z
    ldd r21,Z+1
    ldi r18,46
    ldd r24,Z+F_LIFT
    sub r18,r24
    mov r24,r17
    jmp Ss4Visual
Ss4TornadoTick:
    mov r30,r24
    ldi r25,PROJ_STRIDE
    mul r30,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_PROJ+PJ_ACTIVE))
    sbci r31,hi8(-(game+G_PROJ+PJ_ACTIVE))
    ld r25,Z
    cpi r25,2
    brlo 0f
    jmp Ss4ShotTick
0:  ldi r26,TT_FRAME
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__+(18-17)*2
1:  mov r17,r24
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    movw r12,r22            /* input */
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_SHOT_STRENGTH))
    sbci r31,hi8(-(game+G_SHOT_STRENGTH))
    ld r24,Z
    ldi r25,TORNADO_SIZE
    mul r24,r25
    movw r8,r0
    clr r1
    ldi r24,lo8(TO_BASE)
    ldi r25,hi8(TO_BASE)
    add r8,r24
    adc r9,r25              /* profile */
    rcall .Ltt_fraction
    ld r24,Z
    tst r24
    breq .Ltt_fly
    /* Landing: the separate damage once the victim comes down. */
    dec r24
    st Z,r24
    brne .Ltt_done1
    rcall .Ltt_victim
    ldd r24,Z+F_STATE
    cpi r24,S_FALL
    brne .Ltt_done1
    ldi r24,18
    mov r14,r24
    ldi r24,SOUND_TORNADO_LAND
    rcall .Ltt_sfx
    rjmp .Ltt_damage
.Ltt_done1:
    rjmp .Ltt_done
.Ltt_fly:
    rcall .Ltt_shot
    adiw r26,PJ_ACTIVE
    ld r24,X
    tst r24
    breq .Ltt_done1
    ldi r24,TO_SPEED
    rcall .Ltt_profile
    rcall .Ltt_shot
    ld r20,X+               /* x */
    ld r21,X
    sbiw r26,1
    adiw r26,PJ_LIFE
    ld r22,X                /* life */
    sbiw r26,PJ_LIFE
    tst r22
    breq 3f
    adiw r26,PJ_FACE
    ld r25,X
    sbiw r26,PJ_FACE
    tst r25
    breq 2f
    mov r25,r24             /* x -= (int8_t)speed */
    lsl r25
    sbc r25,r25
    sub r20,r24
    sbc r21,r25
    rjmp 4f
2:  add r20,r24             /* x += speed */
    adc r21,r1
4:  st X+,r20
    st X,r21
    sbiw r26,1
3:  mov r24,r22
    inc r24
    adiw r26,PJ_LIFE
    st X,r24
    movw r10,r20            /* x */
    mov r14,r22             /* the old life */
    ldi r24,TO_LIFE
    rcall .Ltt_profile
    cp r14,r24
    brsh 5f
    ldi r24,lo8(-24)
    ldi r25,hi8(-24)
    cp r10,r24
    cpc r11,r25
    brlt 5f
    ldi r24,lo8(ARENA_RIGHT_X*2+24)
    ldi r25,hi8(ARENA_RIGHT_X*2+24)
    cp r24,r10
    cpc r25,r11
    brge 6f
5:  rcall .Ltt_shot         /* spent, or off the stage */
    adiw r26,PJ_ACTIVE
    st X,r1
.Ltt_done2:
    rjmp .Ltt_done
6:  rcall .Ltt_victim
    ldd r24,Z+F_HP
    tst r24
    breq .Ltt_done2
    ldd r24,Z+F_STATE
    cpi r24,S_FALL
    breq .Ltt_done2
    cpi r24,S_KO
    breq .Ltt_done2
    cpi r24,S_THROWN
    brne 7f
    ldi r25,P_SIZE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_COUNT))
    sbci r31,hi8(-(ss4+P_COUNT))
    ld r24,Z
    sbrc r24,6
    rjmp .Ltt_done
7:  /* The tornado's box against each of the victim's hurt boxes. */
    std Y+TT_BOX+BOX_TYPE,r1
    clr r7
8:  mov r24,r7
    subi r24,-TO_BOX
    rcall .Ltt_profile
    movw r30,r28
    add r30,r7
    adc r31,r1
    std Z+TT_BOX+1,r24      /* left, right, bottom, top */
    inc r7
    ldi r24,4
    cp r7,r24
    brlo 8b
    rcall .Ltt_victim
    ld r24,Z
    ldd r25,Z+1
    lsl r24
    rol r25
    ldd r16,Z+F_FACE
    lsl r16
    ldi r30,P_SIZE
    mul r15,r30
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r22,Z+P_FRACTION
    add r24,r22
    adc r25,r1
    sub r24,r10
    sbc r25,r11
    movw r4,r24             /* dx */
    ldd r7,Z+P_COUNT
    ldi r24,7
    and r7,r24              /* boxes */
    rcall .Ltt_shot
    adiw r26,PJ_FACE
    ld r24,X
    or r16,r24              /* faces */
    mov r24,r15
    call Ss4Height
    mov r3,r24
    clr r6                  /* k */
9:  cp r6,r7
    brlo 0f
    rjmp .Ltt_done
0:  ldi r25,P_SIZE
    mul r15,r25
    movw r10,r0
    ldi r25,BOX_SIZE
    mul r6,r25
    add r10,r0
    adc r11,r1
    clr r1
    ldi r24,lo8(ss4+P_BOX)
    ldi r25,hi8(ss4+P_BOX)
    add r10,r24
    adc r11,r25             /* hurt */
    movw r30,r10
    ldd r24,Z+BOX_TYPE
    ldi r22,1
    call Ss4Type
    sbrs r25,6              /* 0x40000000: a hurt box */
    rjmp 10f
    sbrs r23,0              /* 0x00000100: struck by the tornado */
    rjmp 10f
    movw r24,r28
    adiw r24,TT_BOX
    movw r22,r10
    movw r20,r4
    mov r18,r3
    clr r19
    call Ss4Overlap
    tst r24
    brne .Ltt_hit
10: inc r6
    rjmp 9b
.Ltt_hit:
    rcall .Ltt_shot
    adiw r26,PJ_FACE
    ld r24,X
    sbiw r26,PJ_FACE-PJ_ACTIVE
    st X,r1                 /* the shot is spent */
    ldi r25,1
    eor r24,r25
    mov r20,r24
    ldi r25,G_REACTION_STRIDE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    st Z,r20                /* forced: away from the shot */
    movw r24,r28
    adiw r24,TT_REACTION
    mov r22,r15
    ldi r20,2
    ldi r18,0
    call Ss4ImpactAt
    rcall .Ltt_victim
    ldd r24,Z+F_LIFT
    tst r24
    brne .Ltt_struck
    ldd r24,Z+F_STATE
    cpi r24,S_IDLE
    breq 11f
    cpi r24,S_WALK
    breq 11f
    cpi r24,S_CROUCH
    breq 11f
    cpi r24,S_BLOCK
    breq 11f
    cpi r24,S_CBLOCK
    brne .Ltt_struck
11: rcall .Ltt_shot
    adiw r26,PJ_FACE
    ld r25,X
    mov r24,r12
    tst r25
    breq 12f
    andi r24,lo8(PAD_LEFT)
    rjmp 13f
12: andi r24,lo8(PAD_RIGHT)
13: breq .Ltt_struck
    /* Guarded: one point of chip. */
    ldi r22,FX_GUARD
    rcall .Ltt_visual
    ldi r22,S_BLOCK
    mov r24,r12
    andi r24,lo8(PAD_DOWN)
    breq 14f
    ldi r22,S_CBLOCK
14: mov r24,r15
    ldd r20,Y+TT_REACTION+IMP_GUARD
    call Ss4State
    rcall .Ltt_victim
    ldd r24,Z+F_HP
    cpi r24,2
    brlo 15f
    dec r24
    std Z+F_HP,r24
15: ldi r24,lo8(CH_GUARD_SFX+2)
    ldi r25,hi8(CH_GUARD_SFX+2)
    call ss4_meta_byte
    rcall .Ltt_sfx
    rjmp .Ltt_done
.Ltt_struck:
    mov r30,r17
    lsl r30
    ldi r31,0
    subi r30,lo8(-(ss4_rage_left))
    sbci r31,hi8(-(ss4_rage_left))
    ld r18,Z+
    ld r24,Z
    or r18,r24
    breq 16f
    ldi r18,1
16: rcall .Ltt_victim
    ldd r20,Z+F_HP
    mov r24,r17
    ldi r22,9
    clr r16
    call Ss4Damage
    mov r14,r24
    ldi r22,FX_HIT
    rcall .Ltt_visual
    ldi r24,SOUND_TORNADO_HIT
    rcall .Ltt_sfx
    mov r24,r15
    call FighterIdentity
    ldi r20,CLIP_FALL
    tst r24
    brne 17f
    ldi r24,TO_REACTION
    rcall .Ltt_profile
    mov r20,r24
17: mov r24,r15
    ldi r22,S_FALL
    call Ss4State
    ldi r25,P_SIZE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r22,Z+P_HEIGHT
    mov r24,r15
    ldi r20,0
    call Ss4Apply
    ldi r24,TO_LANDING
    rcall .Ltt_profile
    rcall .Ltt_fraction
    st Z,r24
.Ltt_damage:
    mov r24,r15
    mov r22,r14
    call Ss4RageGain
    rcall .Ltt_victim
    ldd r24,Z+F_HP
    sub r24,r14
    brsh 18f
    ldi r24,0
18: std Z+F_HP,r24
    tst r24
    brne .Ltt_done
    rcall .Ltt_fraction
    st Z,r1
    mov r24,r15
    ldi r22,0
    call Ss4Knockout
    ldi r24,SOUND_KO
    rcall .Ltt_sfx
.Ltt_done:
    adiw r28,TT_FRAME
    ldi r30,17
    jmp __epilogue_restores__+(18-17)*2
.size Ss4TornadoTick,.-Ss4TornadoTick

/* Ss4Knockout(victim r24, finisher r22): the knockout clip (a final round's
 * own, or the finish-ready stall for an execution), the winner's freeze or
 * full-speed stance, the defeat voice's delay and the final blow's sound. */
#if KO_ELEMENTS != 5
#error Ss4Knockout assumes byte tables
#endif
.section .text.Ss4Knockout,"ax",@progbits
.global Ss4Knockout
.type Ss4Knockout,@function
/* r24 = meta byte at r25:r24 + r15 (the victim's identity) */
/* X = &game.fighter[r17] */
.Lko_victim:
    ldi r25,F_SIZE
    mul r17,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(game))
    sbci r27,hi8(-(game))
    ret
.Lko_by_id:
    add r24,r15
    adc r25,r1
    jmp ss4_meta_byte
Ss4Knockout:
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r17,r24             /* victim */
    mov r16,r24
    ldi r25,1
    eor r16,r25             /* winner */
    mov r13,r22             /* finisher, then ready */
    call FighterIdentity
    mov r15,r24
    ldi r25,F_SIZE
    mul r16,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+F_WINS))
    sbci r31,hi8(-(game+F_WINS))
    ld r14,Z
    tst r14
    breq 1f
    ldi r24,1
    mov r14,r24             /* final */
    ldi r24,lo8(KO_FINAL_CLIPS)
    ldi r25,hi8(KO_FINAL_CLIPS)
    rcall .Lko_by_id
    mov r20,r24
    tst r13
    breq 2f
    mov r24,r16
    call FighterIdentity
    ldi r25,KO_EXEC_COL
    mul r24,r25
    movw r22,r0
    ldi r25,KO_EXEC_ROW
    mul r15,r25
    add r22,r0
    adc r23,r1
    clr r1
    movw r24,r22
    subi r24,lo8(-(KO_EXEC))
    sbci r25,hi8(-(KO_EXEC))
    push r20
    call ss4_meta_byte
    pop r20
    clr r13
    cpi r24,255
    breq 3f
    mov r20,r24             /* the finish-ready stall */
    inc r13
    rjmp 3f
1:  ldi r20,CLIP_KO
2:  clr r13                 /* ready */
3:  mov r24,r17
    ldi r22,S_KO
    call Ss4State
    rcall .Lko_victim
    mov r24,r14
    add r24,r13
    adiw r26,F_AIR
    st X,r24
    tst r14
    breq 4f
    tst r13
    brne 5f
    ldi r24,lo8(KO_AFTER)
    ldi r25,hi8(KO_AFTER)
    rcall .Lko_by_id
    cpi r24,90
    brsh 4f
5:  rcall .Lko_victim
    ldi r24,4
    adiw r26,F_HIT_DONE
    st X,r24
    rjmp 6f
4:  ldi r25,P_SIZE
    mul r16,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_FREEZE))
    sbci r31,hi8(-(ss4+P_FREEZE))
    ldi r24,25
    st Z,r24
6:  ldi r24,lo8(KO_DELAY)
    ldi r25,hi8(KO_DELAY)
    tst r14
    breq 7f
    ldi r24,lo8(KO_FINAL_DELAY)
    ldi r25,hi8(KO_FINAL_DELAY)
7:  rcall .Lko_by_id
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_SOUND_DELAY))
    sbci r31,hi8(-(ss4+P_SOUND_DELAY))
    st Z,r24
    tst r14
    breq 8f
    /* The final blow: its sound by the winner's weapon, and the victim
     * turns to the forced side. */
    ldi r25,VISUAL_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_VISUAL_LIFE))
    sbci r31,hi8(-(game+G_VISUAL_LIFE))
    st Z,r1
    mov r30,r16
    ldi r31,0
    subi r30,lo8(-(game+G_NMOVE0))
    sbci r31,hi8(-(game+G_NMOVE0))
    ld r24,Z
    andi r24,3
    cpi r24,3
    ldi r24,SOUND_KO_SLASH
    brne 9f
    ldi r24,SOUND_KO_BLUNT
9:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game_sfx))
    sbci r31,hi8(-(game_sfx))
    st Z,r24
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    ld r24,Z
    rcall .Lko_victim
    adiw r26,F_FACE
    st X,r24
8:  ldi r25,G_MOTION_STRIDE
    mul r16,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_QCF_STEP))
    sbci r31,hi8(-(game+G_QCF_STEP))
    st Z,r1
    ldi r25,G_QCF_TIMER-G_QCF_STEP
    add r30,r25
    adc r31,r1
    st Z,r1
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    ret
.size Ss4Knockout,.-Ss4Knockout

/* Ss4ArtHistory(i r24, input r23:r22, edge r21:r20): the art commands'
 * input memory in the reaction motion: the last eight directions (14 fields
 * apart at most), the slash mash count and the kick hold time. */
#define AH_HISTORY (RM_HEIGHT)
#define AH_CLOCK (RM_FRACTION)      /* timer, previous direction */
#define AH_MASH (RM_VY)             /* presses, window */
#define AH_HOLD (RM_VX)             /* held fields, last slash */
.section .text.Ss4ArtHistory,"ax",@progbits
.global Ss4ArtHistory
.type Ss4ArtHistory,@function
Ss4ArtHistory:
    ldi r25,G_REACTION_STRIDE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_REACTION))
    sbci r31,hi8(-(game+G_REACTION))
    mov r19,r22
    swap r19
    andi r19,15             /* direction */
    ldd r24,Z+AH_CLOCK
    subi r24,1
    brcc 1f
    std Z+AH_HISTORY,r1
    std Z+AH_HISTORY+1,r1
    std Z+AH_HISTORY+2,r1
    std Z+AH_HISTORY+3,r1
    rjmp 2f
1:  std Z+AH_CLOCK,r24
2:  ldd r24,Z+AH_CLOCK+1
    cp r24,r19
    breq 4f
    std Z+AH_CLOCK+1,r19
    tst r19
    breq 4f
    ldd r24,Z+AH_HISTORY
    ldd r25,Z+AH_HISTORY+1
    ldd r26,Z+AH_HISTORY+2
    ldd r27,Z+AH_HISTORY+3
    ldi r18,4
3:  lsl r24
    rol r25
    rol r26
    rol r27
    dec r18
    brne 3b
    or r24,r19
    std Z+AH_HISTORY,r24
    std Z+AH_HISTORY+1,r25
    std Z+AH_HISTORY+2,r26
    std Z+AH_HISTORY+3,r27
    ldi r24,14
    std Z+AH_CLOCK,r24
4:  ldd r24,Z+AH_MASH+1     /* the mash window closes */
    tst r24
    breq 5f
    dec r24
    std Z+AH_MASH+1,r24
    brne 5f
    std Z+AH_MASH,r1
5:  ldi r24,2               /* the slash pressed: strong, medium, light */
    sbrc r21,1
    rjmp 6f
    ldi r24,1
    sbrc r20,1
    rjmp 6f
    ldi r24,0
    sbrs r20,0
    rjmp 7f
6:  ldd r25,Z+AH_HOLD+1
    cp r24,r25
    breq 8f
    std Z+AH_MASH,r1
8:  std Z+AH_HOLD+1,r24
    ldi r24,14
    std Z+AH_MASH+1,r24
    ldd r24,Z+AH_MASH
    cpi r24,255
    breq 7f
    inc r24
    std Z+AH_MASH,r24
7:  ldd r24,Z+AH_HOLD       /* the kick held */
    sbrs r23,0
    rjmp 9f
    cpi r24,255
    breq 10f
    inc r24
    rjmp 11f
9:  cpi r24,100
    brlo 12f
    breq 12f                /* one release field at 100 */
    ldi r24,100
    rjmp 11f
12: ldi r24,0
11: std Z+AH_HOLD,r24
10: ret
.size Ss4ArtHistory,.-Ss4ArtHistory


/* Ss4ArtStart(i r24, art r22) -> r24 1 when the art starts: Rage arts need
 * the gauge, shots need the last one gone; the Rage Explosion is once a
 * match (its gauge lasts longer at lower life), and Issen needs it. */
#if ART_ELEMENTS != 122 || AF_RAGE != 16 || AF_EXPLODE != 32 || AF_AIR != 1 || W_EXPLODED != 128
#error Ss4ArtStart assumes the art table shapes
#endif
.section .text.Ss4ArtStart,"ax",@progbits
.global Ss4ArtStart
.type Ss4ArtStart,@function
/* r24 = meta byte at the art record (r15:r14) + r24 */
.Las_record:
    mov r25,r15
    add r24,r14
    adc r25,r1
    jmp ss4_meta_byte
/* Z = &game + r30 + r17 */
.Las_game:
    add r30,r17
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* X = &ss4_rage_left[r17] */
.Las_left:
    mov r26,r17
    lsl r26
    ldi r27,0
    subi r26,lo8(-(ss4_rage_left))
    sbci r27,hi8(-(ss4_rage_left))
    ret
Ss4ArtStart:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    mov r16,r22
    ldi r25,ART_SIZE
    mul r22,r25
    movw r14,r0
    clr r1
    ldi r24,lo8(ARTS)
    ldi r25,hi8(ARTS)
    add r14,r24
    adc r15,r25             /* record */
    ldi r24,ART_FLAGS
    rcall .Las_record
    mov r13,r24             /* flags */
    sbrs r13,4              /* AF_RAGE */
    rjmp 1f
    rcall .Las_left
    ld r24,X+
    ld r25,X
    or r24,r25
    brne 1f
    rjmp .Las_none
1:  ldi r24,ART_SHOT
    rcall .Las_record
    cpi r24,255
    breq 2f
    ldi r25,PROJ_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_PROJ+PJ_ACTIVE))
    sbci r31,hi8(-(game+G_PROJ+PJ_ACTIVE))
    ld r24,Z
    tst r24
    breq 2f
    rjmp .Las_none
2:  mov r24,r17
    call Ss4Height
    mov r12,r24             /* height */
    sbrs r13,5              /* AF_EXPLODE */
    rjmp 4f
    ldi r30,G_BARE
    rcall .Las_game
    ld r24,Z
    sbrs r13,4
    rjmp 3f
    /* Issen: after the Explosion, by the gauge left. */
    sbrs r24,7
    rjmp .Las_none
    rcall .Las_left
    ld r24,X+
    ld r25,X
    ldi r18,5
5:  lsr r25
    ror r24
    dec r18
    brne 5b
    subi r24,lo8(-(ISSEN_DAMAGE))
    sbci r25,hi8(-(ISSEN_DAMAGE))
    call ss4_meta_byte
    sts ss4_issen,r24
    rjmp 4f
3:  /* The Rage Explosion. */
    sbrc r24,7
    rjmp .Las_none
    ori r24,W_EXPLODED
    st Z,r24
    ldi r30,G_SUPER
    rcall .Las_game
    ldi r24,MAX_SUPER
    st Z,r24
    ldi r25,F_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+F_HP))
    sbci r31,hi8(-(game+F_HP))
    ld r24,Z
    swap r24
    andi r24,15
    lsl r24
    ldi r25,0
    subi r24,lo8(-(EXPLOSION_FIELDS))
    sbci r25,hi8(-(EXPLOSION_FIELDS))
    ldi r18,2
    call ss4_meta_read
    rcall .Las_left
    st X+,r24
    lds r24,walk_cache+241
    st X,r24
    clr r13                 /* flags */
4:  sbrs r13,4
    rjmp 6f
    rcall .Las_left         /* the bonus lasts through the move */
    ldi r24,1
    st X+,r24
    st X,r1
6:  ldi r30,G_SPECIAL_STRENGTH
    rcall .Las_game
    st Z,r16
    ldi r30,G_NMOVE0
    rcall .Las_game
    ldi r24,2
    st Z,r24
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_MOTION))
    sbci r31,hi8(-(ss4+P_MOTION))
    st Z,r1
    ldi r25,G_MOTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_QCF_TIMER))
    sbci r31,hi8(-(game+G_QCF_TIMER))
    st Z,r1
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_REACTION))
    sbci r31,hi8(-(game+G_REACTION))
    std Z+RM_HEIGHT,r1
    std Z+RM_HEIGHT+1,r1
    std Z+RM_HEIGHT+2,r1
    std Z+RM_HEIGHT+3,r1
    std Z+RM_VY,r1
    std Z+RM_VY+1,r1
    ldi r25,F_SIZE
    mul r17,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(game))
    sbci r25,hi8(-(game))
    ldi r22,S_ART
    call State
    ldi r24,ART_CLIP
    mov r25,r15
    add r24,r14
    adc r25,r1
    ldi r18,2
    call ss4_meta_read
    mov r20,r24
    lds r21,walk_cache+241
    ldi r25,P_SIZE
    mul r17,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ss4))
    sbci r25,hi8(-(ss4))
    ldi r22,CLIP_ART
    call Ss4StartIndex
    /* An airborne start keeps the caster's height above the art's frames. */
    ldi r24,0
    ldi r25,0
    sbrs r13,0              /* AF_AIR */
    rjmp 7f
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_HEIGHT))
    sbci r31,hi8(-(ss4+P_HEIGHT))
    ld r18,Z
    mov r24,r12
    ldi r25,0
    sub r24,r18
    sbc r25,r1
7:  ldi r18,AIR_STRIDE
    mul r17,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_AIR_VX))
    sbci r31,hi8(-(game+G_AIR_VX))
    st Z+,r24
    st Z,r25
    /* The art's own voice, else the heavy swing. */
    mov r24,r16
    ldi r25,0
    lsl r24
    rol r25
    subi r24,lo8(-(ART_SOUND))
    sbci r25,hi8(-(ART_SOUND))
    movw r14,r24
    call ss4_meta_byte
    tst r24
    breq 8f
    movw r22,r14
    mov r24,r17
    call Ss4CueLater
    rjmp 9f
8:  mov r24,r17
    call FighterIdentity
    swap r24
    ldi r25,0
    subi r24,lo8(-(SI_SWING+2))
    sbci r25,hi8(-(SI_SWING+2))
    call ss4_meta_byte
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game_sfx))
    sbci r31,hi8(-(game_sfx))
    st Z,r24
9:  mov r24,r17
    call Ss4ArtApply
    mov r24,r17
    ldi r22,4
    call Ss4FlameSpend
    ldi r24,1
    rjmp .Las_done
.Las_none:
    ldi r24,0
.Las_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size Ss4ArtStart,.-Ss4ArtStart

/* Ss4ArtStrike(i r24, blow r23:r22, input r21:r20, flags r18, shot r16) ->
 * r24 1 when an art's blow (or its shot's) is guarded: low arts crouching,
 * overheads standing, shots for one point of chip. Otherwise damage (Issen
 * its own), the hit sound, the knockout or reaction, and the push. */
#if AF_LOW != 4 || AF_OVERHEAD != 2 || AF_GRAB != 8 || ART_HIT != 4 || ART_LINKED != 1
#error Ss4ArtStrike assumes the art flags
#endif
.section .text.Ss4ComboHit,"ax",@progbits
.global Ss4ArtStrike
.type Ss4ArtStrike,@function
/* r24 1 when the victim r15 can guard: on the ground, standing or crouching,
 * holding back from the forced side r23 (r12 the input's low byte), and
 * down for a low art (flags r11). */
.Las_guardable:
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_LIFT
    tst r24
    brne 3f
    ldd r24,Z+F_STATE
    cpi r24,S_IDLE
    breq 1f
    cpi r24,S_WALK
    breq 1f
    cpi r24,S_CROUCH
    breq 1f
    cpi r24,S_BLOCK
    breq 1f
    cpi r24,S_CBLOCK
    brne 3f
1:  mov r24,r12
    sbrc r23,0
    rjmp 2f
    andi r24,lo8(PAD_LEFT)
    breq 3f
    rjmp 4f
2:  andi r24,lo8(PAD_RIGHT)
    breq 3f
4:  sbrc r11,2              /* low: down held */
    sbrc r12,5
    rjmp 5f
    rjmp 3f
5:  ldi r24,1
    ret
3:  ldi r24,0
    ret
Ss4ArtStrike:
    ldi r26,IMP_SIZE
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__+(18-14)*2
1:  mov r17,r24             /* i */
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    movw r8,r22             /* blow */
    movw r12,r20            /* input */
    mov r11,r18             /* flags */
    mov r10,r16             /* shot */
    rcall .Lch_forced
    ld r14,Z                /* forced */
    movw r24,r8
    adiw r24,BLOW_KIND
    call ss4_meta_byte
    mov r7,r24              /* kind */
    mov r20,r24
    sbrc r24,7
    ldi r20,2
    movw r24,r28
    adiw r24,1
    mov r22,r15
    ldi r18,0
    call Ss4ImpactAt
    mov r23,r14
    rcall .Las_guardable
    tst r24
    breq .Lstr_hit
    sbrs r11,1              /* overhead: not crouching */
    rjmp 2f
    sbrc r12,5
    rjmp .Lstr_hit
2:  /* Guarded. */
    mov r24,r15
    rcall .Lch_fighter
    ld r20,Z
    ldd r21,Z+1
    ldi r16,1
    eor r16,r14
    mov r24,r15
    ldi r22,FX_GUARD
    ldi r18,46
    call Ss4Visual
    mov r24,r17
    call FighterIdentity
    ldi r25,CH_GUARD_ROW
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(CH_GUARD_SFX+2))
    sbci r25,hi8(-(CH_GUARD_SFX+2))
    call ss4_meta_byte
    rcall .Lch_sfx
    tst r10
    breq 3f
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_HP
    cpi r24,2
    brlo 3f
    dec r24
    std Z+F_HP,r24
3:  ldi r22,S_BLOCK
    sbrc r12,5
    ldi r22,S_CBLOCK
    mov r24,r15
    ldd r20,Y+1+IMP_GUARD
    call Ss4State
    ldi r24,1
    rjmp .Lstr_done
.Lstr_hit:
    mov r24,r15
    rcall .Lch_fighter
    ldd r6,Z+F_LIFT         /* airborne */
    ldd r20,Z+F_HP
    push r20
    movw r24,r8
    adiw r24,BLOW_RAW
    call ss4_meta_byte
    mov r22,r24
    pop r20
    mov r24,r17
    mov r18,r11
    call Ss4ArtDamage
    mov r10,r24             /* damage */
    mov r22,r24
    mov r24,r15
    call Ss4RageGain
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_HP
    sub r24,r10
    brsh 4f
    ldi r24,0
4:  std Z+F_HP,r24
    mov r10,r24             /* life */
    ld r20,Z
    ldd r21,Z+1
    subi r20,lo8(-7)
    sbci r21,hi8(-7)
    tst r14
    breq 5f
    subi r20,lo8(14)
    sbci r21,hi8(14)
5:  ldi r18,46
    ldd r24,Z+F_LIFT
    sub r18,r24
    ldi r16,1
    eor r16,r14
    mov r24,r15
    ldi r22,FX_HIT
    call Ss4Visual
    ldi r24,SOUND_KO
    tst r10
    breq 6f
    mov r24,r17
    call FighterIdentity
    ldi r25,HIT_F
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(HIT_SFX+2*HIT_M))
    sbci r25,hi8(-(HIT_SFX+2*HIT_M))
    call ss4_meta_byte
6:  rcall .Lch_sfx
    tst r10
    brne 7f
    mov r24,r15
    ldi r22,0
    call Ss4Knockout
    rjmp 9f
7:  ldi r22,S_FALL
    ldi r20,CLIP_KNOCKDOWN
    sbrc r7,7
    rjmp 8f
    ldi r20,CLIP_FALL
    tst r6
    brne 8f
    ldi r22,S_HIT
    ldd r20,Y+1+IMP_HIT
8:  mov r24,r15
    call Ss4State
9:  rcall .Lvictim_push
    ldi r24,0
.Lstr_done:
    adiw r28,IMP_SIZE
    ldi r30,14
    jmp __epilogue_restores__+(18-14)*2
.size Ss4ArtStrike,.-Ss4ArtStrike

/* Ss4ArtHit(i r24, input r23:r22, contact r21:r20, traded r18): blow number
 * (contact >> 8) of an art lands. A grab art's catch that is not guarded
 * holds the victim (Ss4ArtBranch); otherwise Ss4ArtStrike, linking the
 * caster's next blow when it hits. */
.global Ss4ArtHit
.type Ss4ArtHit,@function
Ss4ArtHit:
    push r8
    push r9
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    movw r12,r22            /* input */
    mov r14,r21             /* number */
    mov r16,r18             /* traded */
    mov r24,r17
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lch_game
    ld r24,Z
    ldi r25,ART_SIZE
    mul r24,r25
    movw r8,r0
    clr r1
    ldi r24,lo8(ARTS)
    ldi r25,hi8(ARTS)
    add r8,r24
    adc r9,r25              /* record */
    movw r24,r8
    adiw r24,ART_FLAGS
    call ss4_meta_byte
    mov r11,r24             /* flags */
    mov r24,r17
    rcall .Lch_fighter
    ld r20,Z
    ldd r21,Z+1
    mov r24,r14
    inc r24
    std Z+F_HIT_DONE,r24
    mov r24,r15
    rcall .Lch_fighter
    ld r22,Z
    ldd r23,Z+1
    ldi r24,0
    cp r20,r22
    cpc r21,r23
    brge 1f
    ldi r24,1
1:  mov r23,r24             /* forced */
    rcall .Lch_forced
    st Z,r23
    push r23
    movw r24,r8
    adiw r24,ART_CONTACT
    ldi r18,2
    call ss4_meta_read
    pop r23
    lds r25,walk_cache+241
    and r24,r25
    cpi r24,255
    breq 3f
    /* A catch: held unless guarded. */
    rcall .Las_guardable
    tst r24
    brne 3f
    sbrc r11,3              /* AF_GRAB */
    rjmp .Lah_done
    mov r24,r17
    call Ss4ArtBranch
    rjmp .Lah_done
3:  movw r24,r8
    adiw r24,ART_BLOW
    ldi r18,2
    call ss4_meta_read
    lds r25,walk_cache+241
    add r24,r14
    adc r25,r1
    ldi r18,BLOW_SIZE
    mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    subi r22,lo8(-(BLOWS))
    sbci r23,hi8(-(BLOWS))
    movw r8,r22             /* blow */
    mov r24,r17
    movw r20,r12
    mov r18,r11
    push r16
    ldi r16,0
    call Ss4ArtStrike
    pop r16
    tst r24
    breq 4f
    ldi r24,8               /* guarded: the caster stops */
    rjmp 5f
4:  mov r24,r17
    rcall .Lch_fighter
    ldd r24,Z+F_AIR
    subi r24,-ART_HIT
    ori r24,ART_LINKED
    std Z+F_AIR,r24
    movw r24,r8
    adiw r24,BLOW_PAUSE
    call ss4_meta_byte
5:  tst r16
    brne .Lah_done
    mov r25,r24
    ldi r24,P_SIZE
    mul r17,r24
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_FREEZE))
    sbci r31,hi8(-(ss4+P_FREEZE))
    st Z,r25
.Lah_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r9
    pop r8
    ret
.size Ss4ArtHit,.-Ss4ArtHit

/* Ss4ShotTick(i r24, input r23:r22): an art's shot travels its path. Each
 * strike window can hit once (separate strikers must touch; one following
 * a hit carries on while the victim reels), then the shot plays its impact
 * where it struck. */
#define ST_ENTRY 1                  /* Y+1: the path entry, then its box */
.section .text.Ss4ComboHit,"ax",@progbits
.global Ss4ShotTick
.type Ss4ShotTick,@function
/* X = &game.projectile[r17] */
.Lst_shot:
    ldi r25,PROJ_STRIDE
    mul r17,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(game+G_PROJ))
    sbci r27,hi8(-(game+G_PROJ))
    ret
/* r24 = meta byte at the shot record (r3:r2) + r24 */
.Lst_record:
    mov r25,r3
    add r24,r2
    adc r25,r1
    jmp ss4_meta_byte
/* r25:r24 = meta word at the shot record + r24 */
.Lst_word:
    mov r25,r3
    add r24,r2
    adc r25,r1
    ldi r18,2
    call ss4_meta_read
    lds r25,walk_cache+241
    ret
Ss4ShotTick:
    ldi r26,8
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__
1:  mov r17,r24
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    movw r12,r22            /* input */
    ldi r30,G_SHOT_STRENGTH
    rcall .Lch_game
    ld r24,Z
    ldi r25,SHOT_SIZE
    mul r24,r25
    movw r2,r0
    clr r1
    ldi r24,lo8(SHOTS)
    ldi r25,hi8(SHOTS)
    add r2,r24
    adc r3,r25              /* record */
    rcall .Lst_shot
    adiw r26,PJ_LIFE
    ld r16,X                /* field */
    mov r24,r16
    inc r24
    st X,r24
    sbiw r26,PJ_LIFE-PJ_ACTIVE
    ld r14,X                /* active */
    ldi r24,SHOT_LENGTH
    sbrc r14,7
    ldi r24,SHOT_IMPACT
    rcall .Lst_record
    cp r16,r24
    brlo 2f
    rcall .Lst_shot         /* the path or the impact is over */
    adiw r26,PJ_ACTIVE
    st X,r1
    rjmp .Lst_done
2:  sbrc r14,7
    rjmp .Lst_done
    mov r7,r14
    dec r7
    dec r7                  /* hits */
    mov r24,r17
    movw r22,r28
    subi r22,lo8(-(ST_ENTRY))
    sbci r23,hi8(-(ST_ENTRY))
    call Ss4ShotRead
    ldd r24,Y+ST_ENTRY+7
    andi r24,127
    mov r6,r24              /* window */
    ldd r5,Y+ST_ENTRY+7     /* apart: bit 7 */
    ldd r24,Y+ST_ENTRY+6
    cpi r24,255
    brne 0f
    rjmp .Lst_done
0:  cp r6,r7
    brsh 0f
    rjmp .Lst_done
0:  mov r24,r15
    mov r22,r7
    call Ss4ArtTarget
    tst r24
    brne 0f
    rjmp .Lst_done
0:  /* Where the strike is: the shot's x plus its travel along its facing. */
    ldd r20,Y+ST_ENTRY+2
    ldd r21,Y+ST_ENTRY+3
    rcall .Lst_shot
    ld r10,X+
    ld r11,X
    adiw r26,PJ_FACE-1
    ld r4,X                 /* face */
    tst r4
    breq 3f
    com r20
    com r21
    subi r20,lo8(-1)
    sbci r21,hi8(-1)
3:  add r10,r20
    adc r11,r21             /* x */
    mov r24,r15
    rcall .Lch_fighter
    ld r8,Z
    ldd r9,Z+1
    lsl r8
    rol r9
    ldi r25,P_SIZE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_FRACTION))
    sbci r31,hi8(-(ss4+P_FRACTION))
    ld r24,Z
    add r8,r24
    adc r9,r1
    sub r8,r10
    sbc r9,r11              /* dx */
    ldi r24,SHOT_BOXES
    rcall .Lst_word
    ldd r22,Y+ST_ENTRY+6
    ldi r23,BOX_SIZE
    mul r22,r23
    add r24,r0
    adc r25,r1
    clr r1
    movw r22,r24
    mov r24,r17
    movw r20,r28
    subi r20,lo8(-(ST_ENTRY))
    sbci r21,hi8(-(ST_ENTRY))
    ldi r18,BOX_SIZE
    call Ss4ArtRead
    /* A following strike carries on while the victim reels nearby. */
    sbrc r5,7
    rjmp 4f
    tst r7
    breq 4f
    mov r24,r15
    rcall .Lch_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_HIT
    breq 5f
    cpi r24,S_FALL
    brne 4f
5:  ldi r24,lo8(200)
    ldi r25,hi8(200)
    cp r8,r24
    cpc r9,r25
    brge 4f
    ldi r24,lo8(-200)
    ldi r25,hi8(-200)
    cp r24,r8
    cpc r25,r9
    brlt 6f
4:  mov r24,r15
    call Ss4Height
    mov r18,r24
    clr r19
    movw r24,r28
    adiw r24,ST_ENTRY
    mov r22,r15
    movw r20,r8
    mov r16,r4
    call Ss4ArtTouch
    tst r24
    breq .Lst_done
6:  ldi r24,1
    eor r24,r4
    mov r23,r24
    rcall .Lch_forced
    st Z,r23
    tst r7                  /* the first strike may hold instead */
    brne 61f
    mov r24,r17
    movw r22,r12
    call Ss4ShotHold
    tst r24
    breq 61f
    rjmp .Lst_done
61: ldi r24,SHOT_BLOW
    rcall .Lst_word
    add r24,r6
    adc r25,r1
    ldi r18,BLOW_SIZE
    mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    subi r22,lo8(-(BLOWS))
    sbci r23,hi8(-(BLOWS))
    mov r24,r17
    movw r20,r12
    ldi r18,0
    ldi r16,1
    call Ss4ArtStrike
    ldi r24,SHOT_HITS
    rcall .Lst_record
    rcall .Lst_shot
    mov r25,r6
    inc r25
    cp r25,r24
    brlo 7f
    st X+,r10               /* the last strike: the impact plays there */
    st X,r11
    adiw r26,PJ_LIFE-1
    st X,r1
    sbiw r26,PJ_LIFE-PJ_ACTIVE
    ldi r24,128
    st X,r24
    rjmp .Lst_done
7:  adiw r26,PJ_ACTIVE
    subi r25,-2
    st X,r25
.Lst_done:
    adiw r28,8
    ldi r30,18
    jmp __epilogue_restores__
.size Ss4ShotTick,.-Ss4ShotTick

/* Ss4Load(p r25:r24): the playback's next frame header (8 bytes) and its
 * boxes from the bank's pool, with the frame flags' side effects: weapon
 * drops and pickups, the prone hurt pause, an art's warp, a rise or throw
 * turning to face the opponent, and a teleport special's placement. */
#if LOAD_SHAPES != 1122 || W_UNARMED != 1 || W_DROPPED != 2 || !HAS_WEAPONS || !defined(ART_BASE)
#error Ss4Load assumes the frame layout and the weapon flags
#endif
.section .text.Ss4Load,"ax",@progbits
.global Ss4Load
.type Ss4Load,@function
/* r23:r22:r25:r24... AudioRead(the pool + r21:r20 offset of the bank of
 * r17, dst r19:r18 -> r21:r20 swapped, n r16) */
.Lld_pool:
    movw r30,r18            /* dst */
    ldi r22,lo8(BOX_POOL)
    ldi r23,hi8(BOX_POOL)
    ldi r24,hlo8(BOX_POOL)
    ldi r25,hhi8(BOX_POOL)
    add r22,r20
    adc r23,r21
    adc r24,r1
    adc r25,r1
    tst r17
    breq 1f
    subi r22,lo8(-(COMBAT_STRIDE))
    sbci r23,hi8(-(COMBAT_STRIDE))
    sbci r24,hlo8(-(COMBAT_STRIDE))
    sbci r25,hhi8(-(COMBAT_STRIDE))
1:  movw r20,r30
    mov r18,r16
    clr r19
    jmp AudioRead
/* Z = &game.fighter[r17] */
.Lld_fighter:
    ldi r25,F_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* X = &game.fighter[r17 ^ 1] */
.Lld_other:
    ldi r25,F_SIZE
    mov r26,r17
    ldi r27,1
    eor r26,r27
    mul r26,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(game))
    sbci r27,hi8(-(game))
    ret
/* r25:r24 = the other fighter's x*2 + its fraction */
.Lld_anchor:
    rcall .Lld_other
    ld r24,X+
    ld r25,X
    lsl r24
    rol r25
    ldi r26,P_SIZE
    sbrc r17,0
    ldi r26,0
    clr r27
    subi r26,lo8(-(ss4+P_FRACTION))
    sbci r27,hi8(-(ss4+P_FRACTION))
    ld r26,X
    add r24,r26
    adc r25,r1
    ret
Ss4Load:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r28,r24            /* p */
    ldi r17,0               /* i */
    subi r24,lo8(ss4+P_SIZE)
    sbci r25,hi8(ss4+P_SIZE)
    brne 1f
    inc r17
1:  ldd r22,Y+P_NEXT
    ldd r23,Y+P_NEXT+1
    ldd r24,Y+P_NEXT+2
    ldd r25,Y+P_NEXT+3
    movw r20,r28
    ldi r18,FRAME_BYTES
    clr r19
    call AudioRead
    ldd r14,Y+P_COUNT       /* flags */
    mov r15,r14
    ldi r24,7
    and r15,r24             /* boxes */
    ldd r20,Y+P_BOX         /* offset in the pool */
    ldd r21,Y+P_BOX+1
    movw r18,r28
    subi r18,lo8(-(P_BOX))
    sbci r19,hi8(-(P_BOX))
    ldi r24,BOX_SIZE
    mul r15,r24
    mov r16,r0              /* bytes */
    clr r1
    tst r15
    breq 2f
    push r20
    push r21
    rcall .Lld_pool
    pop r21
    pop r20
2:  movw r30,r28            /* clear the unused boxes */
    subi r30,lo8(-(P_BOX))
    sbci r31,hi8(-(P_BOX))
    add r30,r16
    adc r31,r1
    ldi r24,7*BOX_SIZE
    sub r24,r16
    breq 4f
3:  st Z+,r1
    dec r24
    brne 3b
4:  sbrs r14,5
    rjmp 5f
    add r20,r16             /* two more boxes after them */
    adc r21,r1
    movw r18,r28
    subi r18,lo8(-(P_BOX+5*BOX_SIZE))
    sbci r19,hi8(-(P_BOX+5*BOX_SIZE))
    ldi r16,2*BOX_SIZE
    rcall .Lld_pool
5:  ldd r24,Y+P_NEXT
    ldd r25,Y+P_NEXT+1
    adiw r24,FRAME_BYTES
    std Y+P_NEXT,r24
    std Y+P_NEXT+1,r25
    ldd r24,Y+P_NEXT+2
    ldd r25,Y+P_NEXT+3
    adc r24,r1
    adc r25,r1
    std Y+P_NEXT+2,r24
    std Y+P_NEXT+3,r25
    ldd r24,Y+P_LEFT
    dec r24
    std Y+P_LEFT,r24
    ldd r24,Y+P_DURATION
    std Y+P_REMAINING,r24
    rcall .Lld_fighter
    ldd r16,Z+F_STATE
    cpi r16,S_WEAPON
    brne 7f
    /* A weapon frame turns, drops or picks up the weapon. */
    sbrs r14,3
    rjmp 0f
    ldd r24,Z+F_FACE
    ldi r25,1
    eor r24,r25
    std Z+F_FACE,r24
0:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    ld r24,Z
    sbrc r14,7
    ori r24,W_UNARMED
    sbrc r14,6
    ori r24,W_DROPPED
    sbrs r14,4
    rjmp 0f
    andi r24,lo8(~(W_UNARMED|W_DROPPED|W_DISCARD|W_CATCH))
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_DIZZY))
    sbci r31,hi8(-(game+G_DIZZY))
    st Z,r1
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_DIZZY_TIMER))
    sbci r31,hi8(-(game+G_DIZZY_TIMER))
    st Z,r1
0:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    st Z,r24
    rjmp 8f
7:  cpi r16,S_DOWNED
    brne 8f
    ldd r24,Z+F_AIR
    sbrs r24,7
    rjmp 8f
    mov r24,r14
    andi r24,72
    cpi r24,72
    brne 8f
    /* The prone hurt script pauses the down timer. */
    mov r24,r17
    call FighterIdentity
    lsl r24
    sbrc r14,4
    inc r24
    mov r15,r24
    ldi r25,0
    subi r24,lo8(-(DOWN_HURT_AGE))
    sbci r25,hi8(-(DOWN_HURT_AGE))
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    ld r18,Z
    sbrs r18,0
    rjmp 0f
    mov r24,r15
    ldi r25,0
    subi r24,lo8(-(BARE_DOWN_AGE))
    sbci r25,hi8(-(BARE_DOWN_AGE))
0:  call ss4_meta_byte
    rcall .Lld_fighter
    ldd r25,Z+F_AIR
    andi r25,127
    sub r24,r25
    std Z+F_AIR,r1
    ldd r25,Y+P_REMAINING
    add r25,r24
    std Y+P_REMAINING,r25
8:  cpi r16,S_ART
    brne 9f
    sbrs r14,7
    rjmp .Lld_done
    /* An art's warp: a measured distance from the opponent. */
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    ld r24,Z
    ldi r25,ART_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ARTS+ART_WARP))
    sbci r25,hi8(-(ARTS+ART_WARP))
    ldi r18,2
    call ss4_meta_read
    lds r15,walk_cache+241
    mov r14,r24             /* warp */
    rcall .Lld_anchor
    movw r22,r24
    rcall .Lld_fighter
    ld r20,Z
    ldd r21,Z+1
    rcall .Lld_other
    ld r18,X+
    ld r19,X
    cp r20,r18
    cpc r21,r19
    brge 0f
    add r22,r14
    adc r23,r15
    rjmp 1f
0:  sub r22,r14
    sbc r23,r15
1:  mov r24,r17
    call Ss4ArtPlace
    rcall .Lld_fighter
    ld r20,Z
    ldd r21,Z+1
    rcall .Lld_other
    ld r18,X+
    ld r19,X
    ldi r24,0
    cp r18,r20
    cpc r19,r21
    brge 2f
    ldi r24,1
2:  std Z+F_FACE,r24
    rjmp .Lld_done
9:  cpi r16,S_HELD
    brne 0f
    rjmp .Lld_done
0:  cpi r16,S_RISE
    breq 1f
    cpi r16,S_THROWN
    brne 2f
1:  sbrs r14,4
    rjmp 2f
    /* Rising or thrown: turn to the opponent. */
    rcall .Lld_fighter
    ld r20,Z
    ldd r21,Z+1
    rcall .Lld_other
    ld r18,X+
    ld r19,X
    ldi r24,0
    cp r18,r20
    cpc r19,r21
    brge 3f
    ldi r24,1
3:  std Z+F_FACE,r24
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    st Z,r24
2:  mov r24,r14
    andi r24,192
    breq .Lld_done
    cpi r16,S_UPPERCUT
    brne .Lld_done
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    ld r24,Z
    cpi r24,255
    breq .Lld_done
    /* A teleport special: turn, then land beside the opponent. */
    ldi r25,SPECIAL_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(SP_BASE+SP_TELEPORT))
    sbci r25,hi8(-(SP_BASE+SP_TELEPORT))
    ldi r18,2
    call ss4_meta_read
    lds r25,walk_cache+241
    mov r16,r24             /* placement */
    mov r15,r25
    or r24,r25
    breq .Lld_done
    sbrs r14,6
    rjmp 4f
    rcall .Lld_fighter
    ld r20,Z
    ldd r21,Z+1
    rcall .Lld_other
    ld r18,X+
    ld r19,X
    ldi r24,0
    cp r18,r20
    cpc r19,r21
    brge 5f
    ldi r24,1
5:  sbrc r15,7              /* the placement's top bit: the far side */
    com r24
    andi r24,1
    std Z+F_FACE,r24
4:  sbrs r14,7
    rjmp .Lld_done
    rcall .Lld_anchor
    movw r22,r24
    mov r25,r15
    andi r25,127            /* distance */
    rcall .Lld_fighter
    ldd r24,Z+F_FACE
    tst r24
    breq 6f
    add r22,r16
    adc r23,r25
    rjmp 7f
6:  sub r22,r16
    sbc r23,r25
7:  mov r24,r17
    call Ss4ArtPlace
.Lld_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size Ss4Load,.-Ss4Load

/* Ss4Connect(i r24) -> r25:r24 fighter i's attack this field: 0, or the raw
 * damage in the high byte and phase << 2 | 64 for a combo | 1 + counter.
 * Each hit phase strikes once. Box damage comes from the box types (the
 * first fighter's normals have none), combo nodes, direct specials or the
 * unarmed table; a confirmed chain carries on while the victim reels. */
#define CN_HIT 1                    /* Y+1, Y+2: a combo node's raw, earliest age */
.section .text.Ss4Connect,"ax",@progbits
.global Ss4Connect
.type Ss4Connect,@function
/* Z = &game.fighter[r24] */
.Lcn_fighter:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* Z = &ss4[r24] */
.Lcn_play:
    ldi r25,P_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ret
/* r24 = game byte r30 of fighter r17 */
.Lcn_game:
    add r30,r17
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ld r24,Z
    ret
/* r25:r24 = the box types entry of box r25:r24's type, plus r22 */
.Lcn_type:
    movw r30,r24
    ld r24,Z
    ldi r25,BT_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r22
    adc r25,r1
    subi r24,lo8(-(BOX_TYPES))
    sbci r25,hi8(-(BOX_TYPES))
    ret
/* r25:r24 = &ss4[r24].frame.box[r22] */
.Lcn_box:
    rcall .Lcn_play
    ldi r25,BOX_SIZE
    mul r22,r25
    add r30,r0
    adc r31,r1
    clr r1
    adiw r30,P_BOX
    movw r24,r30
    ret
Ss4Connect:
    mov r23,r24
    ldi r24,1
    eor r24,r23
    rcall .Lcn_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_HELD
    brne 0f
    rjmp .Lcn_none_quick
0:  mov r24,r23
    rcall .Lcn_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_ART
    brne 0f
    mov r24,r23
    jmp Ss4ArtConnect
0:  ldi r26,2
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__
1:  mov r17,r23             /* i */
    mov r16,r24             /* a's state */
    mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_COUNT
    clr r15                 /* phase */
    cpi r16,S_LEAP
    breq 2f
    mov r15,r24
    lsr r15
    lsr r15
    lsr r15
    andi r24,64
    lsr r24
    lsr r24
    lsr r24
    lsr r24
    ldi r25,3
    and r15,r25
    or r15,r24
2:  clr r14                 /* bit 0 special, 1 box damage, 6 combo */
    cpi r16,S_UPPERCUT
    brne 3f
    inc r14
3:  cpi r16,S_COMBO
    brne 4f
    ldi r24,65+2
    mov r14,r24
4:  /* Each phase strikes once. */
    mov r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_HIT_DONE
    mov r25,r15
    inc r25
5:  dec r25
    breq 6f
    lsr r24
    rjmp 5b
6:  sbrc r24,0
    rjmp .Lcn_none
    ldi r24,1
    eor r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_HP
    tst r24
    brne 0f
    rjmp .Lcn_none
0:  ldd r24,Z+F_STATE
    cpi r24,S_FALL
    brne 7f
    cpi r16,S_COMBO          /* only later combo steps strike the falling */
    breq 0f
    rjmp .Lcn_none
0:  ldi r30,G_SPECIAL_STRENGTH
    rcall .Lcn_game
    cpi r24,2
    brsh 9f
    rjmp .Lcn_none
7:  cpi r24,S_THROWN
    brne 8f
    ldi r24,1
    eor r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_COUNT
    sbrc r24,6
    rjmp .Lcn_none
    rjmp 9f
8:  cpi r24,S_EVADE
    brne 9f
    ldd r25,Z+F_AGE
    ldi r24,1
    eor r24,r17
    push r25
    rcall .Lcn_play
    pop r25
    ldd r24,Z+P_CLIP
    cpi r24,CLIP_DODGE
    brne 9f
    dec r25
    cpi r25,21
    brsh 9f
    rjmp .Lcn_none
9:  /* Normals strike from their attack clips, while they last. */
    sbrc r14,0
    rjmp 1f
    cpi r16,S_LEAP
    breq 1f
    cpi r16,S_DOWN_ATTACK
    breq 1f
    cpi r16,S_DASH
    breq 1f
    mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_CLIP
    subi r24,CLIP_ATTACK
    cpi r24,16
    brlo 0f
    rjmp .Lcn_none
0:  cpi r16,S_PUNCH
    breq 1f
    cpi r16,S_KICK
    breq 1f
    cpi r16,S_CPUNCH
    breq 1f
    cpi r16,S_CKICK
    breq 1f
    mov r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_AIR
    tst r24
    brne 1f
    rjmp .Lcn_none
1:  /* Box damage: all but the first fighter's normals. */
    cpi r16,S_LEAP
    breq 2f
    cpi r16,S_DOWN_ATTACK
    breq 2f
    cpi r16,S_DASH
    breq 2f
    sbrc r14,6
    rjmp 2f
    mov r24,r17
    call FighterIdentity
    tst r24
    breq 3f
2:  ldi r24,2
    or r14,r24
3:  /* dx, dy, faces */
    mov r24,r17
    rcall .Lcn_fighter
    ld r10,Z
    ldd r11,Z+1
    ldd r7,Z+F_FACE
    ldi r24,1
    eor r24,r17
    rcall .Lcn_fighter
    ld r24,Z
    ldd r25,Z+1
    ldd r18,Z+F_FACE
    lsl r18
    or r7,r18
    sub r24,r10
    sbc r25,r11
    lsl r24
    rol r25
    movw r10,r24
    ldi r24,1
    eor r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_FRACTION
    add r10,r24
    adc r11,r1
    mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_FRACTION
    sub r10,r24
    sbc r11,r1
    ldi r24,1
    eor r24,r17
    call Ss4Height
    mov r8,r24
    clr r9
    mov r24,r17
    call Ss4Height
    sub r8,r24
    sbc r9,r1
    clr r13                 /* n */
.Lcn_box_loop:
    mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_COUNT
    andi r24,7
    cp r13,r24
    brlo 0f
    rjmp .Lcn_none
0:  mov r24,r17
    mov r22,r13
    rcall .Lcn_box
    movw r30,r24
    ld r24,Z
    ldi r22,0
    call Ss4Type
    movw r2,r22
    movw r4,r24             /* mask */
    sbrs r5,7
    rjmp .Lcn_next
    clr r6                  /* raw */
    sbrs r14,1
    rjmp 1f
    mov r24,r17
    mov r22,r13
    rcall .Lcn_box
    ldi r22,BT_RAW
    rcall .Lcn_type
    call ss4_meta_byte
    mov r6,r24
1:  sbrs r14,6
    rjmp 3f
    /* A combo step's own damage and earliest age. */
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lcn_game
    ldi r25,COMBO_NODE_BYTES
    mul r24,r25
    movw r22,r0
    clr r1
    mov r24,r15
    lsl r24
    add r24,r15
    subi r24,-3
    add r22,r24
    adc r23,r1
    movw r20,r28
    subi r20,lo8(-(CN_HIT))
    sbci r21,hi8(-(CN_HIT))
    mov r24,r17
    ldi r18,2
    call Ss4ComboRead
    ldd r6,Y+CN_HIT
    mov r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_AGE
    ldd r25,Y+CN_HIT+1
    cp r24,r25
    brsh 0f
    rjmp .Lcn_next
0:  tst r6
    breq 5f
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lcn_game
    cpi r24,2
    brlo 5f
    ldi r24,1
    eor r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_HIT
    breq 2f
    cpi r24,S_FALL
    brne 5f
2:  rjmp .Lcn_strike
3:  sbrs r14,0
    rjmp 5f
    /* A direct special's damage by phase. */
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lcn_game
    cpi r24,255
    brne 4f
    ldi r24,UPPERCUT_RAW0
    tst r15
    breq 0f
    ldi r24,UPPERCUT_RAW1
0:  mov r6,r24
    rjmp 5f
4:  ldi r25,SPECIAL_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r15
    adc r25,r1
    subi r24,lo8(-(SP_BASE+SP_RAW))
    sbci r25,hi8(-(SP_BASE+SP_RAW))
    call ss4_meta_byte
    mov r6,r24
5:  /* Unarmed: the bare table. */
    ldi r30,G_BARE
    rcall .Lcn_game
    sbrs r24,0
    rjmp 6f
    cpi r16,S_LEAP
    breq 6f
    cpi r16,S_DOWN_ATTACK
    breq 6f
    ldi r30,G_NMOVE0
    rcall .Lcn_game
    mov r22,r24
    mov r24,r17
    mov r20,r15
    call Ss4BareAt
    adiw r24,BI_RAW
    call ss4_meta_byte
    mov r6,r24
6:  mov r24,r14
    andi r24,3
    breq 7f
    tst r6
    brne 7f
    rjmp .Lcn_next
7:  /* A confirmed chain carries on while the victim reels. */
    tst r15
    breq 9f
    mov r24,r17
    rcall .Lcn_fighter
    ldd r18,Z+F_HIT_DONE
    sbrs r18,7
    rjmp 9f
    ldi r24,1
    eor r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_HIT
    brne 9f
    ldi r24,1
    mov r25,r15
8:  lsl r24
    dec r25
    brne 8b
    dec r24                 /* (1 << phase) - 1 */
    and r18,r24
    cp r18,r24
    brne 9f
    rjmp .Lcn_strike
9:  clr r12                 /* m */
.Lcn_hurt_loop:
    ldi r24,1
    eor r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_COUNT
    andi r24,7
    cp r12,r24
    brsh .Lcn_next
    ldi r24,1
    eor r24,r17
    mov r22,r12
    rcall .Lcn_box
    movw r30,r24
    ld r24,Z
    ldi r22,1
    call Ss4Type
    sbrs r25,6
    rjmp 1f
    and r22,r2
    and r23,r3
    and r24,r4
    and r25,r5
    andi r25,15
    or r22,r23
    or r22,r24
    or r22,r25
    breq 1f
    mov r24,r17
    mov r22,r13
    rcall .Lcn_box
    push r24
    push r25
    ldi r24,1
    eor r24,r17
    mov r22,r12
    rcall .Lcn_box
    movw r22,r24
    pop r25
    pop r24
    movw r20,r10
    movw r18,r8
    push r16
    mov r16,r7
    call Ss4Overlap
    pop r16
    tst r24
    breq 1f
    ldi r24,1
    eor r24,r17
    mov r22,r12
    rcall .Lcn_box
    ldi r22,BT_COUNTER
    rcall .Lcn_type
    call ss4_meta_byte
    inc r24
    rjmp .Lcn_return
1:  inc r12
    rjmp .Lcn_hurt_loop
.Lcn_next:
    inc r13
    rjmp .Lcn_box_loop
.Lcn_strike:
    ldi r24,1
.Lcn_return:
    mov r25,r15
    lsl r25
    lsl r25
    or r24,r25
    mov r25,r14
    andi r25,64
    or r24,r25
    mov r25,r6
    rjmp .Lcn_done
.Lcn_none:
    ldi r24,0
    ldi r25,0
.Lcn_done:
    adiw r28,2
    ldi r30,18
    jmp __epilogue_restores__
.Lcn_none_quick:
    ldi r24,0
    ldi r25,0
    ret
.size Ss4Connect,.-Ss4Connect

/* Ss4ArtConnect(i r24) -> r25:r24 an art's contact this field: 0, or the
 * strike window to deal in the high byte and 1. Windows count modulo
 * eight; a rush reaches four pixels farther each field; the Explosion's
 * push box blows the opponent away instead, dealing nothing. */
#if !HAS_BLOWN || ART_HOLDING != 2 || AF_RUSH != 128
#error Ss4ArtConnect assumes the blown clips and the art flags
#endif
.section .text.Ss4Connect,"ax",@progbits
.global Ss4ArtConnect
.type Ss4ArtConnect,@function
/* r24 = meta byte at the art record (r3:r2) + r24 */
.Lac_record:
    mov r25,r3
    add r24,r2
    adc r25,r1
    jmp ss4_meta_byte
Ss4ArtConnect:
    ldi r26,0
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__
1:  mov r17,r24             /* i */
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lcn_game
    ldi r25,ART_SIZE
    mul r24,r25
    movw r2,r0
    clr r1
    ldi r24,lo8(ARTS)
    ldi r25,hi8(ARTS)
    add r2,r24
    adc r3,r25              /* record */
    ldi r24,ART_FLAGS
    rcall .Lac_record
    mov r14,r24             /* flags */
    mov r24,r17
    rcall .Lcn_fighter
    ldd r16,Z+F_AIR         /* linked */
    clr r13                 /* blow */
    mov r24,r14
    andi r24,AF_EXPLODE|AF_RAGE
    cpi r24,AF_EXPLODE
    brne 2f
    inc r13
    mov r24,r15
    rcall .Lcn_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_EXPLOSION
    brne 0f
    rjmp .Lac_none
0:  clr r16
    rjmp 3f
2:  sbrc r16,1              /* holding */
    rjmp .Lac_none
    ldi r24,ART_LIMIT
    rcall .Lac_record
    mov r25,r16
    lsr r25
    lsr r25
    cp r25,r24
    brlo 3f
    rjmp .Lac_none
3:  mov r24,r15
    mov r22,r16
    call Ss4ArtTarget
    tst r24
    brne 0f
    rjmp .Lac_none
0:  mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_COUNT
    mov r15,r24             /* (victim again below) */
    lsr r15
    lsr r15
    lsr r15
    ldi r25,3
    and r15,r25
    andi r24,64
    lsr r24
    lsr r24
    lsr r24
    lsr r24
    or r15,r24              /* phase */
    mov r24,r17
    rcall .Lcn_fighter
    ldd r12,Z+F_HIT_DONE
    sub r15,r12
    ldi r24,7
    and r15,r24             /* ahead */
    tst r13
    brne 4f
    ldi r24,6
    cp r15,r24
    brlo 4f
    rjmp .Lac_none
4:  /* dx, dy */
    mov r24,r17
    rcall .Lcn_fighter
    ld r10,Z
    ldd r11,Z+1
    ldd r7,Z+F_FACE
    ldi r24,1
    eor r24,r17
    rcall .Lcn_fighter
    ld r24,Z
    ldd r25,Z+1
    sub r24,r10
    sbc r25,r11
    lsl r24
    rol r25
    movw r10,r24
    ldi r24,1
    eor r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_FRACTION
    add r10,r24
    adc r11,r1
    mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_FRACTION
    sub r10,r24
    sbc r11,r1
    ldi r24,1
    eor r24,r17
    call Ss4Height
    mov r8,r24
    clr r9
    mov r24,r17
    call Ss4Height
    sub r8,r24
    sbc r9,r1
    /* An unseen rush reaches four pixels farther every field. */
    sbrs r14,7
    rjmp 6f
    tst r12
    brne 6f
    ldi r24,ART_GRAB_AT
    rcall .Lac_record
    mov r25,r24
    mov r24,r17
    push r25
    rcall .Lcn_fighter
    pop r25
    ldd r6,Z+F_AGE
    sub r6,r25              /* rushed */
    ldi r24,17
    cp r6,r24
    brsh 6f
    movw r4,r10             /* gap */
    tst r7
    breq 5f
    com r4
    com r5
    ldi r24,1
    add r4,r24
    adc r5,r1
5:  tst r5
    brmi 6f
    ldi r24,ART_RANGE
    rcall .Lac_record
    mov r22,r6
    ldi r23,0
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r24
    adc r23,r1
    cp r22,r4
    cpc r23,r5
    brlt 6f
    ldi r24,60
    cp r8,r24
    cpc r9,r1
    brge 6f
    ldi r24,1
    ldi r25,0
    rjmp .Lac_done
6:  /* Catch boxes carry no damage of their own. */
    ldi r24,ART_CONTACT
    mov r25,r3
    add r24,r2
    adc r25,r1
    ldi r18,2
    call ss4_meta_read
    lds r25,walk_cache+241
    and r24,r25
    inc r24
    breq 7f
    ldi r24,2
    or r13,r24              /* catches: no raw needed */
7:  clr r6                  /* n */
.Lac_loop:
    mov r24,r17
    rcall .Lcn_play
    ldd r24,Z+P_COUNT
    andi r24,7
    cp r6,r24
    brlo 0f
    rjmp .Lac_none
0:  mov r24,r17
    mov r22,r6
    rcall .Lcn_box
    movw r30,r24
    ld r24,Z
    ldi r22,0
    call Ss4Type
    sbrs r25,7
    rjmp .Lac_next
    tst r13
    brne 1f
    mov r24,r17
    mov r22,r6
    rcall .Lcn_box
    ldi r22,BT_RAW
    rcall .Lcn_type
    call ss4_meta_byte
    tst r24
    breq .Lac_next
1:  /* A linked art reaches a reeling victim nearby. */
    tst r16
    breq 2f
    ldi r24,1
    eor r24,r17
    rcall .Lcn_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_HIT
    breq 3f
    cpi r24,S_FALL
    brne 2f
3:  ldi r24,lo8(200)
    ldi r25,hi8(200)
    cp r10,r24
    cpc r11,r25
    brge 2f
    ldi r24,lo8(-200)
    ldi r25,hi8(-200)
    cp r24,r10
    cpc r25,r11
    brlt .Lac_contact
2:  mov r24,r17
    mov r22,r6
    rcall .Lcn_box
    ldi r22,1
    eor r22,r17
    movw r20,r10
    movw r18,r8
    push r16
    mov r16,r7
    call Ss4ArtTouch
    pop r16
    tst r24
    brne .Lac_contact
.Lac_next:
    inc r6
    rjmp .Lac_loop
.Lac_contact:
    sbrs r13,0
    rjmp 8f
    /* The Explosion's push: blown away, flashing. */
    ldi r24,1
    eor r24,r17
    mov r15,r24
    ldi r22,S_EXPLOSION
    ldi r20,CLIP_IDLE
    call Ss4State
    mov r24,r15
    call FighterIdentity
    lsl r24
    ldi r25,0
    subi r24,lo8(-(BLOWN_CLIPS))
    sbci r25,hi8(-(BLOWN_CLIPS))
    ldi r18,2
    call ss4_meta_read
    mov r20,r24
    lds r21,walk_cache+241
    mov r24,r15
    rcall .Lcn_play
    movw r24,r30
    ldi r22,255
    call Ss4StartIndex
    mov r24,r17
    rcall .Lcn_fighter
    ld r20,Z
    ldd r21,Z+1
    mov r24,r15
    rcall .Lcn_fighter
    ld r22,Z
    ldd r23,Z+1
    ldi r24,0
    cp r20,r22
    cpc r21,r23
    brge 9f
    ldi r24,1
9:  std Z+F_FACE,r24
    std Z+F_LIFT,r1
    mov r24,r15
    call Ss4ApplyFrame
    rjmp .Lac_none
8:  add r15,r12             /* hit_done + ahead */
    ldi r24,1
    mov r25,r15
.Lac_done:
    ldi r30,18
    jmp __epilogue_restores__
.Lac_none:
    ldi r24,0
    ldi r25,0
    rjmp .Lac_done
.size Ss4ArtConnect,.-Ss4ArtConnect

/* Ss4ArtFollow(i r24): one field of a held victim's path beside the
 * caster's contact animation: its gap, height and reaction kind (held
 * poses, else the hit clip), with the path's blows. The victim keeps the
 * art, its place on the path and the caster's last anchor, as the caster
 * may recover first. At the end it falls or stands. */
#if HELD_ELEMENTS != 6 || ART_LINKED != 1
#error Ss4ArtFollow assumes the held poses
#endif
#define AF_POINT 1                  /* Y+1..4: gap, height, code */
#define AF_IMPACT 5
.section .text.Ss4ArtFollow,"ax",@progbits
.Lfo_fighter:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
.Lfo_forced:
    ldi r25,G_REACTION_STRIDE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    ret
.Lfo_game:
    add r30,r24
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
.Lfo_sfx:
    mov r30,r15
    ldi r31,0
    subi r30,lo8(-(game_sfx))
    sbci r31,hi8(-(game_sfx))
    st Z,r24
    ret
.global Ss4ArtFollow
.type Ss4ArtFollow,@function
/* r25:r24 = meta word at the art record (r13:r12) + r24 */
.Laf_word:
    mov r25,r13
    add r24,r12
    adc r25,r1
    ldi r18,2
    call ss4_meta_read
    lds r25,walk_cache+241
    ret
/* r21:r20 = held pose r24 (0..2) of the victim r15 */
.Laf_held:
    push r24
    mov r24,r15
    call FighterIdentity
    pop r25
    mov r18,r24
    lsl r24
    add r24,r18
    add r24,r25
    lsl r24
    ldi r25,0
    subi r24,lo8(-(ART_HELD))
    sbci r25,hi8(-(ART_HELD))
    ldi r18,2
    call ss4_meta_read
    mov r20,r24
    lds r21,walk_cache+241
    ret
/* Z = &game.air[r15] + r24 */
.Laf_air:
    ldi r25,AIR_STRIDE
    mul r15,r25
    movw r30,r0
    clr r1
    add r30,r24
    adc r31,r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* The caster lets go: its link stays. */
.Laf_letgo:
    tst r14
    breq 1f
    mov r24,r17
    rcall .Lfo_fighter
    ldi r24,ART_LINKED
    std Z+F_AIR,r24
1:  ret
Ss4ArtFollow:
    ldi r26,AF_IMPACT-1+IMP_SIZE
    clr r27
    ldi r30,lo8(pm(1f))
    ldi r31,hi8(pm(1f))
    jmp __prologue_saves__+(18-16)*2
1:  mov r17,r24
    mov r15,r24
    ldi r25,1
    eor r15,r25             /* victim */
    mov r24,r15
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lfo_game
    ld r24,Z
    ldi r25,ART_SIZE
    mul r24,r25
    movw r12,r0
    clr r1
    ldi r24,lo8(ARTS)
    ldi r25,hi8(ARTS)
    add r12,r24
    adc r13,r25             /* record */
    clr r14                 /* holding */
    mov r24,r17
    rcall .Lfo_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_ART
    brne 2f
    ldd r24,Z+F_AIR
    sbrs r24,1
    rjmp 2f
    inc r14
    ld r20,Z                /* the anchor: the caster's half pixels */
    ldd r21,Z+1
    lsl r20
    rol r21
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_FRACTION))
    sbci r31,hi8(-(ss4+P_FRACTION))
    ld r24,Z
    add r20,r24
    adc r21,r1
    ldi r24,G_AIR_VX
    rcall .Laf_air
    st Z+,r20
    st Z,r21
2:  ldi r24,G_AIR_VY
    rcall .Laf_air
    ld r10,Z                /* index */
    ldd r11,Z+1
    movw r24,r10
    adiw r24,1
    st Z+,r24
    st Z,r25
    ldi r24,ART_TRACK_LENGTH
    rcall .Laf_word
    cp r10,r24
    cpc r11,r25
    brlo 4f
    /* The end: the victim falls, or stands. */
    rcall .Laf_letgo
    mov r24,r15
    rcall .Lfo_fighter
    ldd r24,Z+F_AIR
    tst r24
    breq 3f
    movw r24,r30
    ldi r22,S_FALL
    call State
    ldi r24,2
    rcall .Laf_held
    ldi r25,P_SIZE
    mul r15,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ss4))
    sbci r25,hi8(-(ss4))
    ldi r22,CLIP_KNOCKDOWN
    call Ss4StartIndex
    rjmp 0f
3:  mov r24,r15
    ldi r22,S_IDLE
    ldi r20,CLIP_IDLE
    call Ss4State
0:  ldi r25,P_SIZE
    mul r15,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_HEIGHT))
    sbci r31,hi8(-(ss4+P_HEIGHT))
    ld r22,Z
    mov r24,r15
    ldi r20,0
    call Ss4Apply
    rjmp .Laf_done
4:  ldi r24,ART_TRACK
    rcall .Laf_word
    movw r22,r10
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r24
    adc r23,r25
    mov r24,r17
    movw r20,r28
    subi r20,lo8(-(AF_POINT))
    sbci r21,hi8(-(AF_POINT))
    ldi r18,4
    call Ss4ArtRead
    ldd r9,Y+AF_POINT+3     /* code */
    mov r8,r9
    swap r8
    lsr r8
    ldi r24,7
    and r8,r24              /* kind */
    ldi r25,P_SIZE
    mul r15,r25
    movw r6,r0              /* p (low byte offset) */
    clr r1
    ldi r24,lo8(ss4)
    ldi r25,hi8(ss4)
    add r6,r24
    adc r7,r25
    mov r24,r15
    rcall .Lfo_fighter
    ldd r24,Z+F_AIR
    cp r24,r8
    breq 6f
    std Z+F_AIR,r8
    tst r8
    breq 5f
    mov r24,r8
    dec r24
    rcall .Laf_held
    movw r24,r6
    ldi r22,CLIP_KNOCKDOWN
    call Ss4StartIndex
    rjmp 7f
5:  movw r24,r28
    adiw r24,AF_IMPACT
    mov r22,r15
    ldi r20,2
    ldi r18,0
    call Ss4ImpactAt
    movw r24,r6
    ldd r22,Y+AF_IMPACT+IMP_HIT
    call Ss4Start
    rjmp 7f
6:  tst r8
    brne 7f
    movw r30,r6
    ldd r24,Z+P_LEFT
    tst r24
    breq 7f
    movw r24,r6
    call Ss4Advance
7:  movw r30,r6
    ldd r24,Y+AF_POINT+2
    std Z+P_HEIGHT,r24
    std Z+P_DX,r1
    ldi r25,15
    mul r24,r25
    movw r24,r0
    clr r1
    adiw r24,14
    ldi r22,28
    ldi r23,0
    call __udivmodhi4
    mov r24,r15
    rcall .Lfo_fighter
    std Z+F_LIFT,r22
    ldd r22,Y+AF_POINT
    ldd r23,Y+AF_POINT+1
    rcall .Lfo_forced
    ld r24,Z
    tst r24
    brne 8f
    com r22
    com r23
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
8:  ldi r24,G_AIR_VX
    rcall .Laf_air
    ld r24,Z+
    ld r25,Z
    add r22,r24
    adc r23,r25
    mov r24,r15
    call Ss4ArtPlace
    mov r24,r9
    andi r24,31             /* the path's blow */
    brne 0f
    rjmp .Laf_done
0:  mov r8,r24
    ldi r24,ART_BLOW
    rcall .Laf_word
    add r24,r8
    adc r25,r1
    sbiw r24,1
    ldi r18,BLOW_SIZE
    mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    movw r24,r22
    subi r24,lo8(-(BLOWS+BLOW_RAW))
    sbci r25,hi8(-(BLOWS+BLOW_RAW))
    call ss4_meta_byte
    mov r8,r24              /* raw */
    ldi r24,ART_FLAGS
    mov r25,r13
    add r24,r12
    adc r25,r1
    call ss4_meta_byte
    mov r18,r24
    mov r24,r15
    rcall .Lfo_fighter
    ldd r20,Z+F_HP
    mov r22,r8
    mov r24,r17
    call Ss4ArtDamage
    mov r8,r24
    mov r22,r24
    mov r24,r15
    call Ss4RageGain
    mov r24,r15
    rcall .Lfo_fighter
    ldd r24,Z+F_HP
    sub r24,r8
    brsh 1f
    ldi r24,0
1:  std Z+F_HP,r24
    mov r8,r24              /* life */
    ld r20,Z
    ldd r21,Z+1
    ldi r18,46
    ldd r24,Z+F_LIFT
    sub r18,r24
    mov r24,r17
    rcall .Lfo_fighter
    ldd r16,Z+F_FACE
    mov r24,r15
    ldi r22,FX_HIT
    call Ss4Visual
    ldi r24,SOUND_KO
    tst r8
    breq 2f
    mov r24,r17
    call FighterIdentity
    ldi r25,HIT_F
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(HIT_SFX+2*HIT_M))
    sbci r25,hi8(-(HIT_SFX+2*HIT_M))
    call ss4_meta_byte
2:  rcall .Lfo_sfx
    tst r8
    brne .Laf_done
    rcall .Laf_letgo
    mov r24,r15
    ldi r22,0
    call Ss4Knockout
.Laf_done:
    adiw r28,AF_IMPACT-1+IMP_SIZE
    ldi r30,16
    jmp __epilogue_restores__+(18-16)*2
.size Ss4ArtFollow,.-Ss4ArtFollow

/* Ss4ArtBranch(i r24): a grab art catches; the victim is held, facing the
 * caster, and follows the art's path from its first field. */
.global Ss4ArtBranch
.type Ss4ArtBranch,@function
Ss4ArtBranch:
    push r15
    push r17
    mov r17,r24
    mov r15,r24
    ldi r25,1
    eor r15,r25
    rcall .Lfo_fighter      /* the caster */
    ldd r24,Z+F_FACE
    ldi r25,1
    eor r24,r25             /* !face */
    ldi r25,ART_HOLDING
    std Z+F_AIR,r25
    mov r23,r24
    rcall .Lfo_forced
    st Z,r23
    push r23
    mov r24,r15
    rcall .Lfo_fighter
    movw r24,r30
    ldi r22,S_HELD
    call State
    pop r23
    mov r24,r15
    rcall .Lfo_fighter
    ldi r24,255
    std Z+F_AIR,r24
    std Z+F_FACE,r23
    ldi r30,lo8(ss4+P_FREEZE)
    ldi r31,hi8(ss4+P_FREEZE)
    st Z,r1
    std Z+P_SIZE,r1
    mov r24,r17
    ldi r22,7               /* a missed throw keeps its flames */
    call Ss4FlameSpend
    mov r24,r17
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lfo_game
    ld r23,Z
    mov r24,r15
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lfo_game
    st Z,r23
    mov r24,r15
    ldi r25,AIR_STRIDE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_AIR_VY))
    sbci r31,hi8(-(game+G_AIR_VY))
    st Z+,r1
    st Z,r1
    ldi r25,ART_SIZE
    mul r23,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ARTS+ART_CONTACT))
    sbci r25,hi8(-(ARTS+ART_CONTACT))
    ldi r18,2
    call ss4_meta_read
    mov r20,r24
    lds r21,walk_cache+241
    ldi r25,P_SIZE
    mul r17,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ss4))
    sbci r25,hi8(-(ss4))
    ldi r22,CLIP_ART
    call Ss4StartIndex
    mov r24,r17
    pop r17
    pop r15
    rjmp Ss4ArtFollow
.size Ss4ArtBranch,.-Ss4ArtBranch

/* Ss4ArtHold(i r24, guardable r22): a held victim follows the path; else a
 * grab art catches at its grab field, within its range: anti-air grabs
 * only the jumping, the others only who could guard (bit 1 >> i). */
.global Ss4ArtHold
.type Ss4ArtHold,@function
Ss4ArtHold:
    push r15
    push r16
    push r17
    mov r17,r24
    mov r16,r22
    mov r15,r24
    ldi r25,1
    eor r15,r25
    mov r24,r15
    rcall .Lfo_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_HELD
    brne 1f
    mov r24,r17
    pop r17
    pop r16
    pop r15
    rjmp Ss4ArtFollow
1:  mov r24,r17
    rcall .Lfo_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_ART
    brne 0f
    ldd r24,Z+F_AIR
    tst r24
    breq 7f
0:  rjmp .Lah2_done
7:
    mov r24,r17
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lfo_game
    ld r24,Z
    ldi r25,ART_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ARTS))
    sbci r25,hi8(-(ARTS))
    movw r22,r24
    adiw r24,ART_GRAB_AT
    ldi r18,ART_RANGE-ART_GRAB_AT+1
    call ss4_meta_read      /* grab_at, range */
    lds r25,walk_cache+241
    push r25
    push r24
    mov r24,r17
    rcall .Lfo_fighter
    ldd r25,Z+F_AGE
    pop r24
    cp r25,r24
    pop r24
    breq 8f
    rjmp .Lah2_done
8:
    push r24                /* range */
    mov r24,r17
    ldi r30,G_SPECIAL_STRENGTH
    rcall .Lfo_game
    ld r24,Z
    ldi r25,ART_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(ARTS+ART_FLAGS))
    sbci r25,hi8(-(ARTS+ART_FLAGS))
    call ss4_meta_byte
    pop r22                 /* range */
    sbrs r24,3              /* AF_GRAB */
    rjmp .Lah2_done
    sbrs r24,6              /* AF_ANTIAIR: the jumping only */
    rjmp 2f
    mov r24,r15
    rcall .Lfo_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_JUMP
    brne .Lah2_done
    rjmp 3f
2:  ldi r24,2
    sbrc r17,0
    lsr r24
    and r24,r16
    breq .Lah2_done
3:  mov r24,r17
    rcall .Lfo_fighter
    ld r18,Z
    ldd r19,Z+1
    ldd r16,Z+F_FACE
    mov r24,r15
    rcall .Lfo_fighter
    ld r24,Z
    ldd r25,Z+1
    sub r24,r18
    sbc r25,r19
    lsl r24
    rol r25
    ldi r30,lo8(ss4+P_FRACTION)
    ldi r31,hi8(ss4+P_FRACTION)
    ld r18,Z
    ldd r19,Z+P_SIZE
    sbrc r17,0
    rjmp 4f
    sub r24,r18
    sbc r25,r1
    add r24,r19
    adc r25,r1
    rjmp 5f
4:  add r24,r18
    adc r25,r1
    sub r24,r19
    sbc r25,r1
5:  tst r16
    breq 6f
    com r24
    com r25
    adiw r24,1
6:  tst r25
    brmi .Lah2_done
    cp r22,r24
    cpc r1,r25
    brlo .Lah2_done
    mov r24,r17
    pop r17
    pop r16
    pop r15
    rjmp Ss4ArtBranch
.Lah2_done:
    pop r17
    pop r16
    pop r15
    ret
.size Ss4ArtHold,.-Ss4ArtHold

/* Ss4DownedTick(i r24, input r23:r22, edge r21:r20) -> r24 1 when the
 * fighter rose. Queued healing lands (the HP delta of 485e6); a downed
 * fighter rises by the recovery chosen last field, or reads one: forward,
 * back or up after the ROM's early field, down to roll and heal (a button
 * on top heals with the effect). hit_age holds the fields used and the
 * lock/healed flags, air_guard the release timer and queued HP/effect. */
#if DOWNED_SHAPES != 26 || PAD_UP != 16 || PAD_DOWN != 32 || PAD_LEFT != 64 || PAD_RIGHT != 128
#error Ss4DownedTick assumes the recovery tables and the pad bits
#endif
.section .text.Ss4DownedTick,"ax",@progbits
.global Ss4DownedTick
.type Ss4DownedTick,@function
/* Z = &game + r30 + r17 */
.Ldt_game:
    add r30,r17
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
Ss4DownedTick:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r17,r24
    mov r13,r22             /* the directions */
    mov r12,r20             /* edge: B, Y in the low byte */
    or r12,r21              /* A, X in the high byte (bits 0, 1) */
    ldi r25,F_SIZE
    mul r24,r25
    movw r28,r0
    clr r1
    subi r28,lo8(-(game))
    sbci r29,hi8(-(game))   /* Y: the fighter */
    ldd r16,Y+F_STATE
    ldi r30,G_AIR_GUARD
    rcall .Ldt_game
    ld r24,Z
    sbrs r24,7
    rjmp 2f
    cpi r16,S_DOWNED
    breq 1f
    cpi r16,S_FALL
    brne 2f
    ldd r25,Y+F_AIR
    sbrs r25,7
    rjmp 2f
1:  /* Healing queued on this field. */
    ldd r25,Y+F_HP
    cpi r25,MAX_HP
    brsh 0f
    inc r25
    std Y+F_HP,r25
0:  mov r18,r24
    andi r24,3
    st Z,r24
    sbrs r18,6
    rjmp 2f
    ldi r25,VISUAL_STRIDE   /* the healing effect */
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_VISUAL))
    sbci r31,hi8(-(game+G_VISUAL))
    ld r24,Y
    ldd r25,Y+1
    std Z+VIS_X,r24
    std Z+VIS_X+1,r25
    std Z+VIS_TOP,r1
    ldi r24,HEAL_TAG
    std Z+VIS_FRAME,r24
    ldi r24,HEAL_FIELDS
    std Z+VIS_LIFE,r24
2:  cpi r16,S_DOWNED
    breq 0f
    rjmp .Ldt_no
0:  ldi r25,P_SIZE
    mul r17,r25
    movw r14,r0
    clr r1
    ldi r24,lo8(ss4)
    ldi r25,hi8(ss4)
    add r14,r24
    adc r15,r25             /* p */
    ldi r30,G_PENDING_NORMAL
    rcall .Ldt_game
    ld r24,Z
    tst r24
    brne 0f
    rjmp .Ldt_read
0:  /* Rise by the recovery chosen. */
    st Z,r1
    mov r16,r24             /* choice */
    ldd r24,Y+F_FACE
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    st Z,r24
    mov r24,r17
    call FighterIdentity
    movw r30,r14
    ldd r18,Z+P_COUNT
    ldi r25,0
    sbrc r18,4
    ldi r25,1               /* side */
    ldi r30,G_HIT_AGE
    rcall .Ldt_game
    ld r18,Z
    sbrs r18,6
    rjmp 1f
    lsl r24                 /* heal_lookup[id][side] */
    add r24,r25
    ldi r25,0
    subi r24,lo8(-(HEAL_LOOKUP))
    sbci r25,hi8(-(HEAL_LOOKUP))
    rjmp 2f
1:  mov r18,r24             /* recovery_lookup[id][side][choice - 1] */
    lsl r24
    add r24,r18
    lsl r24
    ldi r18,3
    sbrc r25,0
    add r24,r18
    add r24,r16
    dec r24
    ldi r25,0
    subi r24,lo8(-(RECOVERY_LOOKUP))
    sbci r25,hi8(-(RECOVERY_LOOKUP))
2:  call ss4_meta_byte
    mov r20,r24
    mov r24,r17
    ldi r22,S_RISE
    call Ss4State
    movw r30,r14
    ldd r22,Z+P_HEIGHT
    ldd r20,Z+P_DX
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    ld r24,Z
    tst r24
    breq 3f
    neg r20
3:  mov r24,r17
    call Ss4Apply
    ldi r24,1
    rjmp .Ldt_done
.Ldt_read:
    ldd r24,Y+F_AGE
    cpi r24,255
    breq 0f
    inc r24
    std Y+F_AGE,r24
0:  mov r24,r17
    call Ss4RecoveryEarly
    mov r16,r24             /* early */
    ldi r30,G_AIR_GUARD
    rcall .Ldt_game
    ld r24,Z
    mov r25,r24
    andi r25,3
    breq 1f
    dec r25                 /* the release timer */
    andi r24,~3
    or r24,r25
    st Z,r24
    cpi r25,1
    brne 1f
    ldi r30,G_PENDING_NORMAL
    rcall .Ldt_game
    ldi r24,1
    st Z,r24
1:  ldi r30,G_PENDING_NORMAL
    rcall .Ldt_game
    ld r24,Z
    tst r24
    breq 0f
    rjmp .Ldt_lock
0:  ldd r24,Y+F_AGE
    ldi r30,G_HIT_AGE
    rcall .Ldt_game
    ld r18,Z                /* used */
    cp r24,r16
    breq 3f
    sbrc r18,7
    rjmp 3f
    sub r24,r16
    brsh 0f
    rjmp .Ldt_lock
0:  subi r24,2
    cpi r24,60
    brlo 3f
    rjmp .Ldt_lock
3:  ldi r19,0               /* choice */
    mov r24,r13
    andi r24,0xf0           /* direction */
    ldi r25,PAD_RIGHT
    ldd r20,Y+F_FACE
    tst r20
    breq 0f
    ldi r25,PAD_LEFT        /* toward */
0:  ldd r20,Y+F_AGE
    cpi r24,PAD_DOWN
    brne 4f
    cp r20,r16
    breq 4f
    /* Down: one more field of rolling, healing with a button. */
    mov r20,r18
    andi r20,31
    cpi r20,28
    brsh .Ldt_pick
    mov r20,r18
    inc r20
    ori r20,128
    mov r18,r20
    ldi r30,G_AIR_GUARD
    rcall .Ldt_game
    ld r20,Z
    ori r20,3
    mov r21,r12
    andi r21,PAD_B|PAD_Y|((PAD_X|PAD_A)>>8)
    breq 5f
    ori r20,128
    sbrs r18,6
    ori r20,64
    ori r18,64
5:  st Z,r20
    ldi r30,G_HIT_AGE
    rcall .Ldt_game
    st Z,r18
    rjmp .Ldt_pick
4:  sbrc r18,7
    rjmp 6f
    cp r24,r25
    brne 7f
    ldi r19,2
    rjmp .Ldt_pick
7:  ldi r21,PAD_LEFT|PAD_RIGHT
    eor r21,r25
    cp r24,r21
    brne 6f
    ldi r19,3
    rjmp .Ldt_pick
6:  cp r20,r16
    breq .Ldt_pick
    cpi r24,PAD_UP
    breq 8f
    cpi r24,PAD_UP|PAD_LEFT
    breq 8f
    cpi r24,PAD_UP|PAD_RIGHT
    brne .Ldt_pick
8:  ldi r19,1
.Ldt_pick:
    tst r19
    breq .Ldt_lock
    ldi r30,G_PENDING_NORMAL
    rcall .Ldt_game
    st Z,r19
.Ldt_lock:
    ldi r30,G_HIT_AGE
    rcall .Ldt_game
    ld r24,Z
    sbrs r24,7
    rjmp .Ldt_no
    ldi r24,2               /* locked: the clip holds */
    movw r30,r14
    std Z+P_REMAINING,r24
.Ldt_no:
    ldi r24,0
.Ldt_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size Ss4DownedTick,.-Ss4DownedTick

/* Ss4Motions(i r24, input r23:r22) -> r24 Ss4Motion's half circle (0
 * toward, 1 away, else 255), r25 Ss4QuarterCircle's (2 forward, 3 back,
 * 4 the weapon's, else 255). Both keep a phase and a 13-field timer:
 * the playback's motion byte holds timer<<4|facing|phase, the quarter
 * circle game.motion[i].qcf {step: facing|phase, timer}. */
.section .text.Ss4Motions,"ax",@progbits
.global Ss4Motions
.type Ss4Motions,@function
Ss4Motions:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    subi r30,lo8(-(game+F_FACE))
    sbci r31,hi8(-(game+F_FACE))
    ld r20,Z
    ldi r18,128             /* toward */
    ldi r19,64              /* away */
    ldi r21,0               /* facing */
    tst r20
    breq 1f
    ldi r18,64
    ldi r19,128
    ldi r21,8
1:  ldi r25,G_MOTION_STRIDE
    mul r24,r25
    movw r26,r0
    subi r26,lo8(-(game+G_QCF_STEP))
    sbci r27,hi8(-(game+G_QCF_STEP))
    ldi r25,P_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    andi r22,0xF0           /* dir */
    /* The half circle. */
    ldd r25,Z+P_MOTION
    mov r24,r25
    swap r24
    andi r24,15             /* timer */
    ldi r23,0               /* phase */
    tst r24
    breq 2f
    mov r0,r25
    eor r0,r21
    sbrc r0,3
    rjmp 2f
    mov r23,r25
    andi r23,7
2:  tst r23
    breq 3f
    dec r24
    rjmp 4f
3:  ldi r24,0
4:  cp r22,r18
    brne 5f
    cpi r23,3
    breq .Lmo_end
    cpi r23,1
    breq .Lmo_end
    ldi r23,1
    rjmp .Lmo_13
5:  cp r22,r19
    brne 6f
    cpi r23,6
    breq .Lmo_end
    cpi r23,4
    breq .Lmo_end
    ldi r23,4
    rjmp .Lmo_13
6:  cpi r22,32
    brne 7f
    cpi r23,1
    breq .Lmo_inc
    cpi r23,4
    breq .Lmo_inc
    rjmp .Lmo_end
7:  mov r20,r18             /* the diagonal toward from 2, away from 5 */
    cpi r23,2
    breq 8f
    mov r20,r19
    cpi r23,5
    brne .Lmo_end
8:  ori r20,32
    cp r22,r20
    brne .Lmo_end
    std Z+P_TAP,r1
.Lmo_inc:
    inc r23
.Lmo_13:
    ldi r24,13
.Lmo_end:
    swap r24
    or r24,r21
    or r24,r23
    std Z+P_MOTION,r24
    ldi r20,0
    cpi r23,3
    breq 9f
    ldi r20,1
    cpi r23,6
    breq 9f
    ldi r20,255
9:  /* The quarter circle. */
    ld r25,X+               /* step */
    ld r24,X                /* timer */
    ldi r23,0
    tst r24
    breq 1f
    mov r0,r25
    eor r0,r21
    sbrc r0,3
    rjmp 1f
    mov r23,r25
    andi r23,7
1:  tst r23
    breq 2f
    dec r24
    st X,r24
2:  cpi r22,32
    brne 3f
    tst r23
    brne .Lqc_end
    ldi r23,1
    rjmp .Lqc_13
3:  mov r25,r18
    ori r25,32
    cp r22,r25
    brne 4f
    cpi r23,1
    brne .Lqc_end
    ldi r23,2
    rjmp .Lqc_13
4:  mov r25,r19
    ori r25,32
    cp r22,r25
    brne 5f
    cpi r23,1
    brne .Lqc_end
    ldi r23,4
    rjmp .Lqc_13
5:  cp r22,r18
    brne 6f
    ldi r25,3
    cpi r23,2
    breq .Lqc_tap
#if HAS_WEAPONS
    ldi r25,6
    cpi r23,5
    breq .Lqc_tap
#endif
    rjmp .Lqc_end
6:  cp r22,r19
    brne .Lqc_end
    ldi r25,5
    cpi r23,4
    brne .Lqc_end
.Lqc_tap:
    std Z+P_TAP,r1
    mov r23,r25
.Lqc_13:
    ldi r24,13
    st X,r24
.Lqc_end:
    mov r24,r23
    or r24,r21
    st -X,r24
    ldi r25,2
    cpi r23,3
    breq 7f
    ldi r25,3
    cpi r23,5
    breq 7f
    ldi r25,4
    cpi r23,6
    breq 7f
    ldi r25,255
7:  mov r24,r20
    ret
.size Ss4Motions,.-Ss4Motions

/* Ss4DownTarget(i r24, ranged r22) -> r24: the opponent lies on the ground
 * with a downed hurt box (types 0x40000200), within SS4_DOWN_RANGE half
 * pixels when ranged: the target of a down attack or a leap. */
.section .text.Ss4DownTarget,"ax",@progbits
.global Ss4DownTarget
.type Ss4DownTarget,@function
Ss4DownTarget:
    push r16
    push r17
    push r28
    push r29
    mov r17,r22
    mov r16,r24
    ldi r25,1
    eor r16,r25             /* the target */
    ldi r25,F_SIZE
    mul r16,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ldd r25,Z+F_HP
    tst r25
    breq .Ldn_no
    ldd r20,Z+F_X
    ldd r21,Z+F_X+1
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ldd r22,Z+F_X
    ldd r23,Z+F_X+1
    sub r20,r22
    sbc r21,r23
    lsl r20
    rol r21                 /* gap in half pixels */
    ldi r25,P_SIZE
    mul r16,r25
    movw r28,r0
    mul r24,r25
    movw r30,r0
    clr r1
    subi r28,lo8(-(ss4))
    sbci r29,hi8(-(ss4))
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r25,Y+P_HEIGHT
    tst r25
    brne .Ldn_no
    ldd r25,Y+P_FRACTION
    add r20,r25
    adc r21,r1
    ldd r25,Z+P_FRACTION
    sub r20,r25
    sbc r21,r1
    sbrs r21,7
    rjmp 1f
    com r21
    neg r20
    sbci r21,-1
1:  tst r17
    breq 2f
    cpi r20,lo8(DOWN_RANGE+1)
    ldi r25,hi8(DOWN_RANGE+1)
    cpc r21,r25
    brge .Ldn_no
2:  ldd r17,Y+P_COUNT
    andi r17,7
    subi r28,lo8(-(P_BOX))
    sbci r29,hi8(-(P_BOX))
3:  tst r17
    breq .Ldn_no
    ldd r24,Y+BOX_TYPE
    ldi r22,1
    call Ss4Type
    sbrs r25,6
    rjmp 4f
    sbrc r23,1
    rjmp .Ldn_yes
4:  adiw r28,BOX_SIZE
    dec r17
    rjmp 3b
.Ldn_yes:
    ldi r24,1
    rjmp 5f
.Ldn_no:
    ldi r24,0
5:  pop r29
    pop r28
    pop r17
    pop r16
    ret
.size Ss4DownTarget,.-Ss4DownTarget

/* The leap onto a downed opponent. Its AirMotion holds the trajectory
 * point Ss4Jump caches (height), the starting height (vy), the X speed in
 * 256ths (vx), the fraction, and the landing phase: 0 in the air, 1 down,
 * 2 the landing, 3 a missed leap's recovery, 4 the end. */
#if LEAP_SHAPE != 51
#error The leap routines assume five one-byte leap clips per fighter
#endif
.section .text.Ss4LeapTick,"ax",@progbits
.global Ss4LeapTick
.type Ss4LeapTick,@function
/* Start leap clip r24 of the fighter (identity r16, playback r15:r14). */
.Llt_clip:
    ldi r25,5
    mul r16,r25
    movw r30,r0
    clr r1
    add r30,r24
    adc r31,r1
    movw r24,r30
    subi r24,lo8(-(LEAP_CLIPS))
    sbci r25,hi8(-(LEAP_CLIPS))
    call ss4_meta_byte
    mov r22,r24
    movw r24,r14
    jmp Ss4Start
/* Ss4LeapTick(i r24): one field of the leap. */
Ss4LeapTick:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r17,r24
    ldi r25,AIR_STRIDE
    mul r24,r25
    movw r28,r0
    ldi r25,P_SIZE
    mul r24,r25
    movw r14,r0
    clr r1
    subi r28,lo8(-(game+G_AIR))
    sbci r29,hi8(-(game+G_AIR))   /* Y: the AirMotion */
    ldi r24,lo8(ss4)
    ldi r25,hi8(ss4)
    add r14,r24
    adc r15,r25             /* p */
    mov r24,r17
    call FighterIdentity
    mov r16,r24
    ldd r24,Y+AM_LANDING
    tst r24
    breq 0f
    rjmp .Llt_landed
0:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_HIT_AGE))
    sbci r31,hi8(-(game+G_HIT_AGE))
    ld r24,Z
    inc r24
    st Z,r24
    cpi r24,19
    brne 1f
    ldi r24,1               /* the descent */
    rcall .Llt_clip
    rjmp 2f
1:  tst r24
    breq 2f
    movw r24,r14
    call Ss4Advance
    tst r24
    brne 2f
    movw r30,r14
    ldi r24,1
    std Z+P_REMAINING,r24
2:  mov r24,r17
    call Ss4Jump
    ldd r24,Y+AM_HEIGHT
    ldd r25,Y+AM_HEIGHT+1
    ldd r18,Y+AM_VY
    ldd r19,Y+AM_VY+1
    add r24,r18
    adc r25,r19
    sbrs r25,7
    rjmp 3f
    ldi r24,0               /* touched down */
    ldi r18,1
    std Y+AM_LANDING,r18
3:  movw r30,r14
    std Z+P_HEIGHT,r24
    mov r22,r24
    ldd r18,Y+AM_FRACTION
    ldd r19,Y+AM_FRACTION+1
    ldd r20,Y+AM_VX
    ldd r21,Y+AM_VX+1
    add r18,r20
    adc r19,r21
    std Y+AM_FRACTION,r18
    std Y+AM_FRACTION+1,r1
    mov r20,r19
    rjmp .Llt_apply
.Llt_landed:
    cpi r24,1
    brne 4f
    ldi r24,2
    std Y+AM_LANDING,r24
    rcall .Llt_clip         /* the landing */
    mov r24,r17
    mov r22,r17
    ldi r20,9
    ldi r18,1
    call Ss4SystemSound
    rjmp .Llt_still
4:  movw r24,r14
    call Ss4Advance
    tst r24
    brne .Llt_still
    ldd r24,Y+AM_LANDING
    cpi r24,4
    brne 5f
    mov r24,r17
    ldi r22,S_IDLE
    ldi r20,CLIP_IDLE
    call Ss4State
    rjmp .Llt_still
5:  ldi r25,4               /* the end, or after a miss its recovery */
    cpi r24,2
    brne 6f
    ldi r30,F_SIZE
    mul r17,r30
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ldd r24,Z+F_HIT_DONE
    tst r24
    brne 6f
    ldi r25,3
6:  std Y+AM_LANDING,r25
    mov r24,r25
    rcall .Llt_clip
.Llt_still:
    ldi r22,0
    ldi r20,0
.Llt_apply:
    mov r24,r17
    call Ss4Apply
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size Ss4LeapTick,.-Ss4LeapTick

/* Ss4LeapStart(i r24, height r22): leap at the opponent from the ground
 * (height 0) or a jump, at most 84 half pixels, timed by the path's
 * length; then its first field. */
.section .text.Ss4LeapStart,"ax",@progbits
.global Ss4LeapStart
.type Ss4LeapStart,@function
Ss4LeapStart:
    push r16
    push r17
    push r28
    push r29
    mov r17,r24
    mov r16,r22
    ldi r25,F_SIZE
    mul r24,r25
    movw r28,r0
    clr r1
    subi r28,lo8(-(game))
    sbci r29,hi8(-(game))   /* Y: the fighter */
    movw r30,r28            /* Z: the opponent */
    subi r30,lo8(-(F_SIZE))
    sbci r31,hi8(-(F_SIZE))
    sbrs r17,0
    rjmp 1f
    subi r30,lo8(2*F_SIZE)
    sbci r31,hi8(2*F_SIZE)
1:  ldd r20,Z+F_X
    ldd r21,Z+F_X+1
    ldd r22,Y+F_X
    ldd r23,Y+F_X+1
    sub r20,r22
    sbc r21,r23
    lsl r20
    rol r21
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r24,Z+P_FRACTION
    sub r20,r24
    sbc r21,r1
    movw r26,r30
    subi r26,lo8(-(P_SIZE))
    sbci r27,hi8(-(P_SIZE))
    sbrs r17,0
    rjmp 2f
    subi r26,lo8(2*P_SIZE)
    sbci r27,hi8(2*P_SIZE)
2:  adiw r26,P_FRACTION
    ld r24,X
    add r20,r24
    adc r21,r1
    ldi r29,0               /* face: the opponent to the left */
    sbrs r21,7
    rjmp 3f
    ldi r29,1
    com r21
    neg r20
    sbci r21,-1
3:  ldi r25,F_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    std Z+F_FACE,r29
    mov r28,r20             /* gap, at most 84 */
    cpi r20,85
    cpc r21,r1
    brlt 4f
    ldi r28,84
4:  mov r24,r17
    call FighterIdentity
    ldi r25,5
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(LEAP_CLIPS))
    sbci r25,hi8(-(LEAP_CLIPS))
    call ss4_meta_byte
    mov r20,r24
    mov r24,r17
    ldi r22,S_LEAP
    call Ss4State
    ldi r25,AIR_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_AIR))
    sbci r31,hi8(-(game+G_AIR))
    std Z+AM_VY,r16
    std Z+AM_VY+1,r1
    std Z+AM_FRACTION,r1
    std Z+AM_FRACTION+1,r1
    std Z+AM_LANDING,r1
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_HIT_AGE))
    sbci r31,hi8(-(game+G_HIT_AGE))
    subi r16,-41
    st Z,r16                /* the path from this height */
    mov r24,r17
    call Ss4Jump
    movw r30,r24
    ld r22,Z                /* its length in fields */
    ldi r23,0
    ldi r24,0
    mov r25,r28
    call __udivmodhi4
    tst r29
    breq 5f
    com r23
    neg r22
    sbci r23,-1
5:  ldi r25,AIR_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_AIR))
    sbci r31,hi8(-(game+G_AIR))
    std Z+AM_VX,r22
    std Z+AM_VX+1,r23
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_HIT_AGE))
    sbci r31,hi8(-(game+G_HIT_AGE))
    ldi r24,255
    st Z,r24
    mov r24,r17
    mov r22,r17
    ldi r20,9
    ldi r18,0
    call Ss4SystemSound
    mov r24,r17
    pop r29
    pop r28
    pop r17
    pop r16
    jmp Ss4LeapTick
.size Ss4LeapStart,.-Ss4LeapStart

/* Ss4WeaponParry(i r24) -> r24: fighter i's blade (a 0x80000000 attack
 * box, in a slash not yet landed this phase) meets the opponent's parry
 * box (0x40400000) while the opponent stands in the deflect (kind 0) or
 * catch (kind 3) stance. A catch takes the weapon away; a deflect knocks
 * the striker back by its strength (8 a light one). */
.section .text.Ss4WeaponParry,"ax",@progbits
.global Ss4WeaponParry
.type Ss4WeaponParry,@function
/* Z = &ss4[r24].frame.box */
.Lwp_boxes:
    ldi r25,P_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ret
/* Z: fighter r24 */
.Lwp_fighter:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* r24 state -> Z flag set for a standing or crouching normal (IsNormal) */
.Lwp_normal:
    cpi r24,S_PUNCH
    breq 0f
    cpi r24,S_KICK
    breq 0f
    cpi r24,S_CPUNCH
    breq 0f
    cpi r24,S_CKICK
0:  ret
Ss4WeaponParry:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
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
    mov r17,r24
    mov r16,r24
    ldi r25,1
    eor r16,r25             /* the opponent */
    rcall .Lwp_fighter
    movw r28,r30            /* Y: the striker */
    ldd r24,Y+F_STATE
    rcall .Lwp_normal
    breq 1f
    ldd r25,Y+F_AIR
    tst r25
    brne 1f
    cpi r24,S_UPPERCUT
    breq 1f
    cpi r24,S_COMBO
    breq 1f
    cpi r24,S_DASH
    breq 1f
0:  rjmp .Lwp_no
1:  mov r24,r17
    rcall .Lwp_boxes
    ldd r24,Z+P_COUNT
    mov r25,r24             /* the phase: count bits 3, 4 and 6 */
    lsr r25
    lsr r25
    lsr r25
    andi r25,3
    swap r24
    andi r24,4
    or r25,r24
    ldi r24,1
2:  tst r25
    breq 3f
    lsl r24
    dec r25
    rjmp 2b
3:  ldd r25,Y+F_HIT_DONE
    and r25,r24
    brne 0b
    mov r24,r16
    rcall .Lwp_fighter
    ldd r24,Z+F_STATE
    cpi r24,S_WEAPON
    brne 0b
    ldd r10,Z+F_X
    ldd r11,Z+F_X+1
    ldd r12,Z+F_FACE
    lsl r12
    ldd r24,Y+F_FACE
    or r12,r24              /* faces */
    ldd r24,Y+F_X
    ldd r25,Y+F_X+1
    sub r10,r24
    sbc r11,r25
    lsl r10
    rol r11
    mov r30,r16
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    ld r15,Z                /* the stance */
    tst r15
    breq 4f
    ldi r24,3
    cp r15,r24
    brne 0b
4:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    ld r24,Z
    sbrc r24,0              /* W_UNARMED */
    rjmp 0b
    mov r24,r16
    rcall .Lwp_boxes
    ldd r24,Z+P_FRACTION
    add r10,r24
    adc r11,r1
    mov r24,r17
    rcall .Lwp_boxes
    ldd r24,Z+P_FRACTION
    sub r10,r24
    sbc r11,r1              /* dx */
    ldd r14,Z+P_COUNT
    ldi r24,7
    and r14,r24             /* blades to try */
    subi r30,lo8(-(P_BOX))
    sbci r31,hi8(-(P_BOX))
    movw r6,r30
    mov r24,r16
    call Ss4Height
    mov r8,r24
    clr r9
    mov r24,r17
    call Ss4Height
    sub r8,r24
    sbc r9,r1               /* dy */
.Lwp_blade:
    tst r14
    brne 0f
    rjmp .Lwp_no
0:  movw r30,r6
    ldd r24,Z+BOX_TYPE
    ldi r22,0
    call Ss4Type
    sbrs r25,7
    rjmp .Lwp_next_blade
    movw r2,r22             /* the blade's mask */
    movw r28,r24
    mov r24,r16
    rcall .Lwp_boxes
    ldd r13,Z+P_COUNT
    ldi r24,7
    and r13,r24
    subi r30,lo8(-(P_BOX))
    sbci r31,hi8(-(P_BOX))
    movw r4,r30
.Lwp_parry:
    tst r13
    breq .Lwp_next_blade
    movw r30,r4
    ldd r24,Z+BOX_TYPE
    ldi r22,0
    call Ss4Type
    or r22,r23
    brne .Lwp_next_parry
    cpi r24,0x40
    brne .Lwp_next_parry
    cpi r25,0x40
    brne .Lwp_next_parry
    movw r30,r4
    ldd r24,Z+BOX_TYPE
    ldi r22,1
    call Ss4Type
    and r22,r2
    and r23,r3
    and r24,r28
    and r25,r29
    andi r25,0x0f
    or r22,r23
    or r22,r24
    or r22,r25
    breq .Lwp_next_parry
    movw r24,r6
    movw r22,r4
    movw r20,r10
    movw r18,r8
    push r16
    mov r16,r12
    call Ss4Overlap
    pop r16
    tst r24
    brne .Lwp_hit
.Lwp_next_parry:
    ldi r24,BOX_SIZE
    add r4,r24
    adc r5,r1
    dec r13
    rjmp .Lwp_parry
.Lwp_next_blade:
    ldi r24,BOX_SIZE
    add r6,r24
    adc r7,r1
    dec r14
    rjmp .Lwp_blade
.Lwp_hit:
    mov r24,r17
    rcall .Lwp_fighter
    movw r28,r30
    ldd r24,Y+F_FACE
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    st Z,r24
    tst r15
    breq 5f
    mov r24,r16             /* caught: the catcher takes it */
    ldi r22,4
    call Ss4WeaponBegin
    mov r24,r17
    ldi r22,5
    rjmp 9f
5:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_NMOVE0))
    sbci r31,hi8(-(game+G_NMOVE0))
    ld r22,Z
    andi r22,3              /* level: the normal's strength */
    ldd r24,Y+F_STATE
    rcall .Lwp_normal
    breq 7f
    cpi r24,S_DASH
    breq 7f
    movw r30,r6             /* else the blade's raw damage */
    ldd r24,Z+BOX_TYPE
    ldi r25,BT_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(BOX_TYPES+BT_RAW))
    sbci r25,hi8(-(BOX_TYPES+BT_RAW))
    call ss4_meta_byte
    ldi r22,2
    cpi r24,25
    brsh 7f
    ldi r22,1
    cpi r24,10
    brsh 7f
    ldi r22,0
7:  cpi r22,0
    brne 8f
    ldi r22,8
8:  cpi r22,3               /* (level 3 is not a strength) */
    brne 6f
    ldi r22,1
6:  mov r24,r17
9:  call Ss4WeaponBegin
    ldi r24,1
    rjmp .Lwp_done
.Lwp_no:
    ldi r24,0
.Lwp_done:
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
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.size Ss4WeaponParry,.-Ss4WeaponParry

/* The guard break: a throw that pushes or pulls the opponent out of its
 * guard. Ss4Guardable(i): fighter i can be caught. Ss4GuardRange(i): the
 * opponent stands within i's reach for that pair. Ss4GuardContact(i,
 * input, eligible): on the throw's timing field it catches (pulling when
 * the stick is held back) or whiffs. Ss4GuardSound(i): the caster's or
 * victim's delayed voice. Ss4GuardPlace(i): a pushed victim follows the
 * caster's hold point. */
#if GB_SHAPES != 15 || PAD_LEFT != 64 || PAD_RIGHT != 128
#error The guard break routines assume the guard tables and the pad bits
#endif
.section .text.Ss4Guard,"ax",@progbits
.global Ss4Guardable
.type Ss4Guardable,@function
.global Ss4GuardRange
.type Ss4GuardRange,@function
.global Ss4GuardSound
.type Ss4GuardSound,@function
.global Ss4GuardPlace
.type Ss4GuardPlace,@function
.global Ss4GuardContact
.type Ss4GuardContact,@function
/* Z: fighter r24 */
.Lgb_fz:
    ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
/* Z: playback r24 */
.Lgb_pz:
    ldi r25,P_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ret
/* r23:r22: fighter r24's position in half pixels */
.Lgb_half:
    rcall .Lgb_fz
    ldd r22,Z+F_X
    ldd r23,Z+F_X+1
    lsl r22
    rol r23
    rcall .Lgb_pz
    ldd r25,Z+P_FRACTION
    add r22,r25
    adc r23,r1
    ret
Ss4Guardable:
    push r17
    mov r17,r24
    rcall .Lgb_fz
    ldd r25,Z+F_HP
    tst r25
    breq 1f
    ldd r25,Z+F_LIFT
    tst r25
    brne 1f
    ldd r25,Z+F_STATE
    cpi r25,S_JUMP
    breq 1f
    cpi r25,S_KO
    breq 1f
    cpi r25,S_FALL
    breq 1f
    cpi r25,S_DOWNED
    breq 1f
    cpi r25,S_THROW
    breq 1f
    cpi r25,S_THROWN
    breq 1f
    cpi r25,S_EVADE
    breq 1f
    cpi r25,S_RISE
    brne 2f
    call FighterIdentity    /* rising: only from the heal turn */
    ldi r25,0
    subi r24,lo8(-(HEAL_TURN))
    sbci r25,hi8(-(HEAL_TURN))
    call ss4_meta_byte
    mov r22,r24
    mov r24,r17
    rcall .Lgb_pz
    ldd r25,Z+P_CLIP
    cp r25,r22
    brne 1f
2:  ldi r24,1
    rjmp 3f
1:  ldi r24,0
3:  pop r17
    ret
.size Ss4Guardable,.-Ss4Guardable
Ss4GuardRange:
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    rcall .Lgb_half
    movw r14,r22
    mov r16,r17
    ldi r24,1
    eor r16,r24
    mov r24,r16
    rcall .Lgb_half
    sub r14,r22
    sbc r15,r23
    sbrs r15,7
    rjmp 1f
    com r14
    com r15
    sec
    adc r14,r1
    adc r15,r1
1:  mov r24,r16
    call FighterIdentity
    mov r16,r24
    mov r24,r17
    call FighterIdentity
    ldi r25,FIGHTERS
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r16
    adc r25,r1
    subi r24,lo8(-(GB_RANGE))
    sbci r25,hi8(-(GB_RANGE))
    call ss4_meta_byte
    mov r22,r24
    ldi r23,0
    ldi r24,1
    cp r22,r14
    cpc r23,r15
    brge 2f
    ldi r24,0
2:  pop r17
    pop r16
    pop r15
    pop r14
    ret
.size Ss4GuardRange,.-Ss4GuardRange
Ss4GuardSound:
    push r16
    push r17
    mov r17,r24
    mov r30,r24
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    ld r16,Z                /* kind: 0 a whiff, else 1 + pull */
    call FighterIdentity
    ldi r25,5
    mul r24,r25
    movw r26,r0
    mov r24,r17
    rcall .Lgb_fz
    ldd r25,Z+F_STATE
    ldi r24,4
    tst r16
    breq 1f
    mov r24,r16
    dec r24
    cpi r25,S_THROWN
    brne 1f
    subi r24,-2
1:  add r26,r24
    adc r27,r1
    movw r24,r26
    subi r24,lo8(-(GB_SOUND))
    sbci r25,hi8(-(GB_SOUND))
    call ss4_meta_byte
    cpi r24,255
    breq 3f
    mov r22,r24
    mov r24,r17
    rcall .Lgb_pz
    std Z+P_SOUND_DELAY,r22
    tst r22
    brne 3f
    rcall .Lgb_fz
    ldd r25,Z+F_STATE
    ldi r20,5
    ldi r18,1
    tst r16
    breq 2f
    ldi r20,7
    mov r18,r16
    dec r18
    cpi r25,S_THROWN
    breq 2f
    mov r20,r16
    subi r20,-4
    ldi r18,0
2:  mov r24,r17
    mov r22,r17
    call Ss4SystemSound
3:  pop r17
    pop r16
    ret
.size Ss4GuardSound,.-Ss4GuardSound
Ss4GuardPlace:
    push r16
    push r17
    mov r17,r24
    rcall .Lgb_fz
    ldd r25,Z+F_STATE
    cpi r25,S_THROWN
    brne 3f
    ldd r16,Z+F_FACE
    rcall .Lgb_pz
    ldd r25,Z+P_COUNT
    sbrs r25,6
    rjmp 3f
    ldd r20,Z+P_DX
    clr r21
    sbrc r20,7
    com r21
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    ld r18,Z
    cp r16,r18
    breq 1f
    ldi r22,lo8(-128)       /* back-facing poses pivot on the hold point */
    ldi r23,hi8(-128)
    sub r22,r20
    sbc r23,r21
    movw r20,r22
1:  tst r18
    breq 2f
    com r21
    neg r20
    sbci r21,-1
2:  mov r24,r17
    ldi r25,1
    eor r24,r25
    rcall .Lgb_half
    add r22,r20
    adc r23,r21
    mov r24,r17
    pop r17
    pop r16
    jmp Ss4ArtPlace
3:  pop r17
    pop r16
    ret
.size Ss4GuardPlace,.-Ss4GuardPlace
Ss4GuardContact:
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    movw r14,r22
    mov r16,r20
    rcall .Lgb_fz
    ldd r25,Z+F_STATE
    cpi r25,S_THROW
    breq 0f
    rjmp .Lgc_done
0:
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    ld r25,Z
    tst r25
    breq 0f
    rjmp .Lgc_done
0:
    mov r24,r17
    call FighterIdentity
    ldi r25,0
    subi r24,lo8(-(GB_TIMING))
    sbci r25,hi8(-(GB_TIMING))
    call ss4_meta_byte
    mov r22,r24
    mov r24,r17
    rcall .Lgb_fz
    ldd r25,Z+F_AGE
    cp r25,r22
    breq 0f
    rjmp .Lgc_done
0:
    tst r16
    breq 1f
    mov r24,r17
    rcall Ss4GuardRange
    tst r24
    brne 2f
1:  mov r24,r17             /* out of reach: the whiff */
    rcall Ss4GuardSound
    rjmp .Lgc_done
2:  mov r24,r17
    rcall .Lgb_fz
    ldd r15,Z+F_FACE
    ldi r24,64              /* back: a pull */
    tst r15
    breq 3f
    ldi r24,128
3:  ldi r16,0
    and r24,r14
    breq 4f
    ldi r16,1
4:  mov r24,r16
    inc r24
    sts game+G_SPECIAL_STRENGTH,r24
    sts game+G_SPECIAL_STRENGTH+1,r24
    mov r14,r17
    ldi r24,1
    eor r14,r24             /* the victim */
    mov r24,r17
    ldi r22,1
    rcall .Lgc_state        /* the caster's clip, pull + 1 */
    mov r24,r14
    ldi r22,3
    rcall .Lgc_state        /* the victim's, pull + 3 */
    ldi r25,G_REACTION_STRIDE
    mul r14,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_FORCED))
    sbci r31,hi8(-(game+G_FORCED))
    ldi r24,1
    eor r24,r15
    st Z,r24
    tst r16
    breq 5f
    mov r24,r17             /* a pull turns both round */
    rcall .Lgb_fz
    ldd r25,Z+F_FACE
    ldi r24,1
    eor r25,r24
    std Z+F_FACE,r25
    mov r24,r14
    rcall .Lgb_fz
    ldi r24,1
    eor r24,r15
    std Z+F_FACE,r24
5:  mov r24,r17
    rcall Ss4GuardSound
    mov r24,r14
    rcall Ss4GuardSound
    mov r24,r14
    pop r17
    pop r16
    pop r15
    pop r14
    rjmp Ss4GuardPlace
.Lgc_done:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
/* Fighter r24 takes guard clip pull (r16) + r22: G_THROW for the caster
 * (r17), G_THROWN for the victim. */
.Lgc_state:
    push r24
    push r22
    call FighterIdentity
    ldi r25,5
    mul r24,r25
    movw r24,r0
    clr r1
    pop r22
    add r24,r22
    adc r25,r1
    add r24,r16
    adc r25,r1
    subi r24,lo8(-(GB_LOOKUP))
    sbci r25,hi8(-(GB_LOOKUP))
    call ss4_meta_byte
    mov r20,r24
    pop r24
    ldi r22,S_THROWN
    cp r24,r17
    brne 0f
    ldi r22,S_THROW
0:  jmp Ss4State
.size Ss4GuardContact,.-Ss4GuardContact

/* Ss4WeaponBegin(i r24, kind r22): a weapon move (ss4_weapon_clips). The
 * knock-away (2), the catch (5) and the throw-away (6) leave the weapon on
 * the ground where the fighter stands, remembering its side, half pixel
 * and flight path; then its clip, its sound cue, its first frame. */
#if WEAPON_SHAPES != 2082 || G_DIZZY_TIMER < G_DIZZY || G_BARE < G_DIZZY_TIMER || G_BARE-G_DIZZY > 63
#error Ss4WeaponBegin assumes nine weapon clips and sound pairs per fighter
#endif
.section .text.Ss4WeaponBegin,"ax",@progbits
.global Ss4WeaponBegin
.type Ss4WeaponBegin,@function
Ss4WeaponBegin:
    push r16
    push r17
    mov r17,r24
    mov r16,r22
    cpi r22,2
    breq 1f
    cpi r22,5
    breq 1f
    cpi r22,6
    brne 5f
1:  ldi r25,F_SIZE
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ldd r24,Z+F_X
    ldd r25,Z+F_X+1
    ldd r23,Z+F_FACE
    andi r25,1              /* nine bits of ground origin */
    mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_DIZZY))
    sbci r31,hi8(-(game+G_DIZZY))
    st Z,r24
    adiw r30,G_DIZZY_TIMER-G_DIZZY
    st Z,r25
    adiw r30,G_BARE-G_DIZZY_TIMER
    ld r24,Z
    andi r24,~(W_DROPPED|W_DISCARD|W_LEFTF|W_FRACF|W_CATCH)
    cpi r16,6
    brne 2f
    ori r24,W_DISCARD
2:  cpi r16,5
    brne 3f
    ori r24,W_CATCH
3:  tst r23
    breq 4f
    ori r24,W_LEFTF
4:  movw r26,r30
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4))
    sbci r31,hi8(-(ss4))
    ldd r25,Z+P_FRACTION
    tst r25
    breq 6f
    ori r24,W_FRACF
6:  movw r30,r26
    st Z,r24
5:  mov r30,r17
    ldi r31,0
    subi r30,lo8(-(game+G_SPECIAL_STRENGTH))
    sbci r31,hi8(-(game+G_SPECIAL_STRENGTH))
    st Z,r16
    mov r24,r17
    call FighterIdentity
    ldi r25,9
    mul r24,r25
    movw r24,r0
    clr r1
    add r24,r16
    adc r25,r1
    subi r24,lo8(-(WEAPON_CLIPS))
    sbci r25,hi8(-(WEAPON_CLIPS))
    call ss4_meta_byte
    mov r20,r24
    mov r24,r17
    ldi r22,S_WEAPON
    call Ss4State
    mov r24,r17
    call FighterIdentity
    ldi r25,18
    mul r24,r25
    movw r22,r0
    clr r1
    add r22,r16
    adc r23,r1
    add r22,r16
    adc r23,r1
    subi r22,lo8(-(WEAPON_SOUND))
    sbci r23,hi8(-(WEAPON_SOUND))
    mov r24,r17
    call Ss4CueLater
    mov r24,r17
    pop r17
    pop r16
    jmp Ss4ApplyFrame
.size Ss4WeaponBegin,.-Ss4WeaponBegin

/* Ss4Damage(i r24, raw r22, hp r20, rage r18, counter r16) -> r24: raw
 * damage scaled by the striker's offense (plus its Rage bonus while
 * enraged), then the victim's defense with its low-health term, then for
 * a counter by a random 25 of 16: each step through Ss4ScaleDamage. The
 * unarmed use their bare-handed offense, bonus and defense. */
#if DAMAGE_SHAPES != 1556
#error Ss4Damage assumes three-byte bare damage rows and a 256-byte counter table
#endif
.section .text.Ss4Damage,"ax",@progbits
.global Ss4Damage
.type Ss4Damage,@function
/* r24: profile byte r23:r22 (within an Ss4Profile) of fighter r24 */
.Lda_profile:
    push r22
    push r23
    call FighterIdentity
    ldi r25,PROFILE_SIZE
    mul r24,r25
    movw r24,r0
    clr r1
    pop r23
    pop r22
    add r24,r22
    adc r25,r23
    jmp ss4_meta_byte
/* r24: bare damage byte r22 of fighter r24 */
.Lda_bare:
    push r22
    call FighterIdentity
    pop r22
    mov r25,r24
    lsl r24
    add r24,r25
    add r24,r22
    ldi r25,0
    subi r24,lo8(-(BARE_DAMAGE))
    sbci r25,hi8(-(BARE_DAMAGE))
    jmp ss4_meta_byte
Ss4Damage:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    mov r15,r22             /* raw */
    mov r14,r20             /* hp */
    mov r13,r18             /* rage */
    mov r12,r16             /* counter */
    mov r30,r24
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    ld r16,Z
    sbrs r16,0
    rjmp 1f
    ldi r22,0               /* bare-handed */
    rcall .Lda_bare
    mov r16,r24
    mov r24,r17
    ldi r22,2
    rcall .Lda_bare
    rjmp 2f
1:  ldi r22,lo8(PROFILE_OFFENSE)
    ldi r23,hi8(PROFILE_OFFENSE)
    rcall .Lda_profile
    mov r16,r24
    mov r24,r17
    ldi r22,lo8(PROFILE_BONUS)
    ldi r23,hi8(PROFILE_BONUS)
    rcall .Lda_profile
2:  tst r13
    breq 3f
    add r16,r24
3:  mov r24,r15
    mov r22,r16
    call Ss4ScaleDamage
    mov r15,r24
    mov r16,r17
    ldi r24,1
    eor r16,r24             /* the victim */
    mov r30,r16
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    ld r24,Z
    sbrs r24,0
    rjmp 4f
    mov r24,r16
    ldi r22,1
    rcall .Lda_bare
    rjmp 5f
4:  mov r24,r16
    ldi r22,lo8(PROFILE_DEFENSE)
    ldi r23,hi8(PROFILE_DEFENSE)
    rcall .Lda_profile
5:  mov r16,r24
    mov r24,r14
    lsr r24
    lsr r24
    ldi r25,0
    subi r24,lo8(-(LOW_HEALTH))
    sbci r25,hi8(-(LOW_HEALTH))
    call ss4_meta_byte
    add r16,r24             /* defense + a signed term */
    mov r24,r15
    mov r22,r16
    call Ss4ScaleDamage
    tst r12
    breq 6f
    mov r15,r24
    lds r24,game+G_TICK
    andi r24,3
    inc r24
    lds r25,ss4_counter_index
    add r24,r25
    sts ss4_counter_index,r24
    ldi r25,0
    subi r24,lo8(-(COUNTER_RANDOM))
    sbci r25,hi8(-(COUNTER_RANDOM))
    call ss4_meta_byte
    andi r24,15
    subi r24,-COUNTER_BASE
    mov r22,r24
    mov r24,r15
    call Ss4ScaleDamage
6:  pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size Ss4Damage,.-Ss4Damage

/* Ss4ArtInput(i r24, input r23:r22, edge r21:r20, motion r18, setup r16):
 * start the first of the fighter's arts whose setup, button or chord and
 * command (Ss4ArtCommand) match -> r24 1. Bare-handed fighters have none. */
#if AI_ELEMENTS != 142
#error Ss4ArtInput assumes the art input table shapes
#endif
.section .text.Ss4ArtInput,"ax",@progbits
.global Ss4ArtInput
.type Ss4ArtInput,@function
/* r24 = ss4_art_inputs[r10][r24] */
.Lai_row:
    mov r30,r10             /* rows pass 63: sixteen bits */
    ldi r31,0
    lsl r30
    rol r31
    lsl r30
    rol r31
    add r24,r30
    mov r25,r31
    adc r25,r1
    subi r24,lo8(-(AI_INPUTS))
    sbci r25,hi8(-(AI_INPUTS))
    jmp ss4_meta_byte
Ss4ArtInput:
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r17,r24
    movw r14,r22            /* input */
    movw r12,r20            /* edge */
    mov r11,r18             /* motion */
    mov r30,r24
    ldi r31,0
    subi r30,lo8(-(game+G_BARE))
    sbci r31,hi8(-(game+G_BARE))
    ld r24,Z
    sbrc r24,0
    rjmp .Lai_none
    mov r24,r17
    call FighterIdentity
    ldi r25,0
    subi r24,lo8(-(AI_START))
    sbci r25,hi8(-(AI_START))
    ldi r18,2
    call ss4_meta_read
    mov r10,r24             /* n */
    lds r9,walk_cache+241   /* end */
.Lai_next:
    cp r10,r9
    brlo 0f
    rjmp .Lai_none
0:  ldi r24,2
    rcall .Lai_row          /* wanted setup */
    cp r24,r16
    breq 1f
    tst r16
    brne 13f
    cpi r24,4
    brsh 1f
13: rjmp .Lai_skip
1:  cpi r24,9              /* only with a full Rage gauge */
    brne 12f
    mov r30,r17
    lsl r30
    ldi r31,0
    subi r30,lo8(-(ss4_rage_left))
    sbci r31,hi8(-(ss4_rage_left))
    ld r25,Z+
    ld r30,Z
    or r25,r30
    breq 13b
12: cpi r24,6
    breq .Lai_command
    ldi r24,1
    rcall .Lai_row          /* button */
    mov r20,r24
    lsl r24
    ldi r25,0
    subi r24,lo8(-(AI_CHORDS))
    sbci r25,hi8(-(AI_CHORDS))
    push r20
    ldi r18,2
    call ss4_meta_read
    pop r20
    lds r25,walk_cache+241
    mov r18,r24
    or r18,r25
    breq 2f
    /* A chord: all of it held, some of it new. */
    movw r18,r24
    and r18,r14
    and r19,r15
    cp r18,r24
    cpc r19,r25
    brne .Lai_skip
    and r24,r12
    and r25,r13
    or r24,r25
    breq .Lai_skip
    rjmp .Lai_command
2:  ldi r24,2               /* AttackButton(edge) */
    sbrc r13,1
    rjmp 3f
    ldi r24,1
    sbrc r12,1
    rjmp 3f
    ldi r24,0
    sbrc r12,0
    rjmp 3f
    ldi r24,3
    sbrc r13,0
    rjmp 3f
    ldi r24,255
3:  cp r24,r20
    brne .Lai_skip
.Lai_command:
    ldi r24,0
    rcall .Lai_row
    rcall .Lai_art_command
    tst r24
    breq .Lai_skip
    ldi r24,3
    rcall .Lai_row
    mov r22,r24
    mov r24,r17
    call Ss4ArtStart
    tst r24
    brne .Lai_done
.Lai_skip:
    inc r10
    rjmp .Lai_next
.Lai_none:
    ldi r24,0
.Lai_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    ret
/* Ss4ArtCommand(r17, kind r24, motion r11) -> r24: the reaction motion
 * holds the direction history (nibbles up 1, down 2, left 4, right 8), the
 * mash count, the kick hold and the previous direction. */
.Lai_art_command:
    ldi r25,G_REACTION_STRIDE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+G_REACTION))
    sbci r31,hi8(-(game+G_REACTION))
    ldi r25,F_SIZE
    mul r17,r25
    movw r26,r0
    clr r1
    subi r26,lo8(-(game+F_FACE))
    sbci r27,hi8(-(game+F_FACE))
    ld r25,X                /* face */
    ldi r18,0x0f            /* mask high byte: 0xfffff */
    cpi r24,2
    brsh 4f
    eor r24,r25             /* kind 0 toward-first: 0x462A8 unless swapped */
    ldi r19,0x04
    ldi r20,0x62
    ldi r21,0xA8
    tst r24
    breq 6f
    ldi r19,0x08
    ldi r20,0xA2
    ldi r21,0x64
    rjmp 6f
4:  brne 5f
    ldi r18,0               /* kind 2: 0x48A2 / 0x8462, mask 0xffff */
    ldi r19,0
    ldi r20,0x48
    ldi r21,0xA2
    tst r25
    breq 6f
    ldi r20,0x84
    ldi r21,0x62
    rjmp 6f
5:  cpi r24,3
    brne 7f
    ldd r24,Z+RM_HEIGHT     /* kind 3: 0x22 in the last byte */
    cpi r24,0x22
    rjmp .Lai_flag
6:  /* (history & mask) == pattern, with r18:r19:r20:r21 = mask top, then
     * the pattern's bytes from the top */
    ldd r24,Z+RM_HEIGHT+2
    and r24,r18
    cp r24,r19
    brne .Lai_false
    ldd r24,Z+RM_HEIGHT+1
    cp r24,r20
    brne .Lai_false
    ldd r24,Z+RM_HEIGHT
    cp r24,r21
.Lai_flag:
    ldi r24,0
    brne 8f
    ldi r24,1
8:  ret
7:  cpi r24,4
    brne 9f
    ldd r24,Z+RM_VY         /* kind 4: three slashes mashed */
    cpi r24,3
    brlo .Lai_false
    ldd r24,Z+RM_VX+1
    cpi r24,2
    brne .Lai_true
    ldi r25,P_SIZE
    mul r17,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ss4+P_LEFT))
    sbci r31,hi8(-(ss4+P_LEFT))
    ld r24,Z
    cpi r24,3
    brlo .Lai_true
.Lai_false:
    ldi r24,0
    ret
9:  cpi r24,5
    brne 10f
    ldd r24,Z+RM_VX         /* kind 5: the kick released after a hold */
    cpi r24,100
    rjmp .Lai_flag
10: cpi r24,6
    brne 11f
    ldd r24,Z+RM_FRACTION+1 /* kind 6: down held */
    andi r24,2
    rjmp .Lai_flag0
11: cpi r24,7
    breq .Lai_true
    subi r24,8              /* 8 to 11: motion 623, 421, 236, 214 */
    cp r24,r11
    brne .Lai_false
.Lai_true:
    ldi r24,1
    ret
.Lai_flag0:
    tst r24
    brne .Lai_true
    rjmp .Lai_false
.size Ss4ArtInput,.-Ss4ArtInput
