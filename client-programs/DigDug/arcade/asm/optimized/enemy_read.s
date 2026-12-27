/* Enemy Read(address), merging native-border checks and ArcadeReadTile.
 * Outside native VRAM and the16 unscanned corners return0 (blocked).
 * Valid obsolete top-HUD cells return12; all other probes decode the map.
 * Only call-clobbered registers; no saved frame or nested terrain call. */
.section .text.Read,"ax",@progbits
.global Read
.type Read,@function
Read:
    subi r25,128
    cpi r25,4
    brsh .L_enemy_read_blocked
    mov r18,r24
    swap r18
    lsr r18
    andi r18,7
    swap r25
    lsr r25
    or r18,r25
    andi r24,31
    mov r19,r18
    subi r19,2
    cpi r19,28
    brsh .L_enemy_read_outer
    ldi r19,29
    sub r19,r18
    subi r24,lo8(-2)
    rjmp .L_enemy_read_cell
.L_enemy_read_outer:
    mov r19,r24
    subi r19,2
    cpi r19,28
    brsh .L_enemy_read_blocked
    cpi r18,30
    brsh .L_enemy_read_blank
    ldi r19,29
    sub r19,r24
    ldi r24,34
    add r24,r18
.L_enemy_read_cell:
    ldi r18,28
    mul r24,r18
    add r0,r19
    clr r25
    adc r1,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    ld r24,Z
    andi r24,127
    ldi r30,lo8(arcade_tile_codes)
    ldi r31,hi8(arcade_tile_codes)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    ret
.L_enemy_read_blocked:
    clr r24
    ret
.L_enemy_read_blank:
    ldi r24,12
    ret
.size Read,.-Read
