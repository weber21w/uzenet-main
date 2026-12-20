/* Sound for the Base 1 program: the NES sound driver itself, translated by
 * tools/export_sound.py into base_sound.inc, writing to the port's APU layer.
 * Same register use as base_core.s. GPL-3.0-or-later. */
.section .text.base_sound,"ax",@progbits
.macro POINTER name,base,index,lo,hi
ptr_\name\()_k:
    in r19,0x3f
    rcall ptr_\name
    out 0x3f,r19
    ret
ptr_\name:
    mov \lo,\index
    clr \hi
    subi \lo,lo8(-(\base))
    sbci \hi,hi8(-(\base))
    ret
.endm
    POINTER Y_S,nes_sound,r16,r28,r29
    POINTER Y_T,nes_sound+66,r16,r28,r29
    POINTER Z_S,nes_sound,r17,r30,r31
    POINTER Z_T,nes_sound+66,r17,r30,r31
.macro INDEXED name,reg
lpm_\name\()_k:
    in r19,0x3f
    rcall lpm_\name
    out 0x3f,r19
    ret
lpm_\name:
    add r30,\reg
    adc r31,r1
    lpm r0,Z
    ret
.endm
    INDEXED x,r16
    INDEXED y,r17
dispatch_a:
    lsl r24
    add r30,r24
    adc r31,r1
    lpm r0,Z+
    lpm r31,Z
    mov r30,r0
    ijmp
/* Write r18 to sound register r19 (plus X or Y). Only r0, r18, r19 and Z change. */
sound_port_x:
    in r0,0x3f
    push r0
    add r19,r16
    rjmp 1f
sound_port_y:
    in r0,0x3f
    push r0
    add r19,r17
    rjmp 1f
sound_port:
    in r0,0x3f
    push r0
1:  cpi r19,0x10
    brlo 3f
    cpi r19,0x12            /* sample address: $f0 kick, $f3 snare */
    brne 2f
    sts sound_sample,r18
2:  cpi r19,0x15
    brne 4f
    sbrs r18,4
    rjmp 3f
    lds r0,sound_sample
    ldi r31,1
    sbrc r0,0
    ldi r31,2
    sts sample_request,r31
3:  push r20
    push r21
    push r22
    push r23
    push r24
    push r25
    push r26
    push r27
    mov r22,r18
    mov r24,r19
    ldi r25,0x40
    call ApuWrite
    pop r27
    pop r26
    pop r25
    pop r24
    pop r23
    pop r22
    pop r21
    pop r20
4:  pop r0
    out 0x3f,r0
    ret
/* One field of sound: start what the game asked for, then run the driver. */
.global SoundTick,SoundReset
SoundTick:
    rcall sound_enter
1:  lds r30,base_sound_tail
    lds r24,base_sound_head
    cp r30,r24
    breq 2f
    mov r24,r30
    inc r24
    andi r24,7
    sts base_sound_tail,r24
    clr r31
    subi r30,lo8(-(base_sounds))
    sbci r31,hi8(-(base_sounds))
    ld r24,Z
    call S_play_sound
    rjmp 1b
2:  call S_handle_sound_slots
    rjmp sound_leave
SoundReset:                  /* r24=first sound; 1 silences everything */
    rcall sound_enter
    lds r30,base_sound_head
    sts base_sound_tail,r30
    call S_play_sound
sound_leave:
    pop r29
    pop r28
    pop r17
    pop r16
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
sound_enter:
    pop r31
    pop r30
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
    push r16
    push r17
    push r28
    push r29
    ijmp
#include "base_sound.inc"
.section .bss.sound_sample,"aw",@nobits
sound_sample: .space 1
