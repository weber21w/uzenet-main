/* Foreground actor removal/passability. Retained C serves reference builds. */
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.Remove,"ax",@progbits
.global Remove
.type Remove,@function
/* Slot r24, Monster *r23:r22. The SPI word writer preserves r20:r24;
 * advance its address between the same four zero-pair writes as C. */
Remove:
    push r17
    push r28
    push r29
    mov r17,r24
    movw r28,r22
    ldd r18,Y+2
    cpi r18,27
    brne 1f
    call DragonRemove
1:  mov r24,r17
    ld r22,Y
    call ObjectFree
    ld r24,Y
    ldd r22,Y+1
    clr r20
    call Occupy
    ldd r18,Y+2
    cpi r18,28
    brlo .Lretire_restore
    ldd r18,Y+1
    ldi r24,64
    mul r18,r24
    movw r22,r0
    clr r1
    ld r18,Y
    add r22,r18
    adc r23,r1
    subi r22,lo8(-(80704-65536))
    sbci r23,hi8(-(80704-65536))
    ldi r24,1
    clr r20
    clr r21
    call SpiRamWriteU16
    subi r22,lo8(-(84544-80704))
    sbci r23,hi8(-(84544-80704))
    call SpiRamWriteU16
    subi r22,lo8(-(80704-84544+64))
    sbci r23,hi8(-(80704-84544+64))
    call SpiRamWriteU16
    subi r22,lo8(-(84544-80704))
    sbci r23,hi8(-(84544-80704))
    call SpiRamWriteU16
.Lretire_restore:
    ld r24,Y
    ldd r22,Y+1
    call LevelRestore
    std Y+2,r1
    mov r24,r17
    movw r22,r28
    call Put
    lds r24,monster_active
    dec r24
    sts monster_active,r24
    pop r29
    pop r28
    pop r17
    ret
.size Remove,.-Remove

.section .text.Walkover,"ax",@progbits
.global Walkover
.type Walkover,@function
Walkover:
    cpi r24,80
    brsh .Lwalk_solid
    mov r18,r24
    subi r18,13
    cpi r18,2
    brsh .Lwalk_table
    lds r24,player_keys
    ret
.Lwalk_table:
    mov r18,r24
    andi r18,7
    lsr r24
    lsr r24
    lsr r24
    ldi r30,lo8(.Lwalk_pass)
    ldi r31,hi8(.Lwalk_pass)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    rjmp 2f
1:  lsl r24
2:  dec r18
    brpl 1b
    andi r24,128
    ret
.Lwalk_solid:
    clr r24
    ret
.size Walkover,.-Walkover
.section .progmem.walk_pass,"a",@progbits
.Lwalk_pass: .byte 64,56,192,32,0,2,255,243,254,48
#endif
