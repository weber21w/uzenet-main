/* Hand-written half of the Base 1 game core: structure pointers, table reads,
 * enemy dispatch and the few NES routines that only fed the PPU. The rest is
 * base_logic.inc, translated from the disassembly by tools/export_base.py.
 *
 * r24=A r16=X r17=Y(6502), r2-r15 and r20-r23 zero page, r28:r29 structure for
 * X, r30:r31 scratch or structure for Y, r18 r19 r25 r0 scratch, r1=0.
 * GPL-3.0-or-later. */
.macro POINTER name,base,stride,index,lo,hi
ptr_\name\()_k:
    in r19,0x3f
    rcall ptr_\name
    out 0x3f,r19
    ret
ptr_\name:
    ldi r18,\stride
    mul \index,r18
    movw \lo,r0
    clr r1
    subi \lo,lo8(-(\base))
    sbci \hi,hi8(-(\base))
    ret
.endm
.section .text.base_logic,"ax",@progbits
    POINTER Y_P,nes_P,P_STRIDE,r16,r28,r29
    POINTER Y_E,nes_E,E_STRIDE,r16,r28,r29
    POINTER Y_B,nes_B,B_STRIDE,r16,r28,r29
    POINTER Z_P,nes_P,P_STRIDE,r17,r30,r31
    POINTER Z_E,nes_E,E_STRIDE,r17,r30,r31
    POINTER Z_B,nes_B,B_STRIDE,r17,r30,r31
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
add_\name\()_k:
    in r19,0x3f
    rcall add_\name
    out 0x3f,r19
    ret
add_\name:
    add r30,\reg
    adc r31,r1
    ret
.endm
    INDEXED x,r16
    INDEXED y,r17
dispatch_a:
    lsl r24
    add r30,r24
    adc r31,r1
    rjmp dispatch_z
/* x=slot: run this enemy's current routine */
N_exe_enemy_routine:
    rcall ptr_Y_E
    ldd r30,Y+E_TYPE
    lsl r30
    clr r31
    subi r30,lo8(-(enemy_tables))
    sbci r31,hi8(-(enemy_tables))
    lpm r24,Z+
    lpm r25,Z
    ldd r30,Y+E_ROUTINE
    lsl r30
    clr r31
    sbiw r30,2
    add r30,r24
    adc r31,r25
dispatch_z:
    lpm r0,Z+
    lpm r31,Z
    mov r30,r0
    ijmp
/* A=sound code; base_sound.s starts it before the next field. */
N_init_APU_channels:    /* sound 1 silences everything */
    ldi r24,1
N_play_sound:
    lds r30,base_sound_head
    mov r31,r30
    inc r31
    andi r31,7
    sts base_sound_head,r31
    clr r31
    subi r30,lo8(-(base_sounds))
    sbci r31,hi8(-(base_sounds))
    st Z,r24
    ret
N_load_alternate_graphics:
N_load_A_offset_graphic_data:
N_load_supertiles_screen_indexes:
N_load_column_of_tiles_to_cpu_buffer:
N_write_col_attribute_to_cpu_memory:
    ret
/* The electric fence shares the NES's one picture-update buffer with the wall
 * enemies, which must wait a field when it is too full. Keep its fill level. */
N_animate_indoor_fence:
    lds r24,nes_040
    sbrc r24,7
    ret
    lds r24,nes_037
    tst r24
    breq 1f
    ldi r24,128
    sts nes_037,r24
    rjmp 2f
1:  lds r24,nes_01a
    mov r25,r24
    andi r25,3
    brne 3f
    andi r24,0x7f
2:  bst r24,7           /* 0-3 flicker step, 4 switched off */
    lsr r24
    lsr r24
    andi r24,3
    brtc 4f
    ldi r24,4
4:  sts base_fence,r24
    ldi r24,69
    sts base_buffer,r24
3:  ret
/* A=x, Y=y, $10=picture (bit 7: keep colours). Carry set: buffer full. */
N_load_bank_3_update_nametable_supertile:
    lds r18,base_buffer
    cpi r18,0x40
    brsh patch_full
    rcall patch_put
    subi r18,-27
    sbrc r8,7
    rjmp patch_done
    subi r18,-6
    sbrc r24,4
    subi r18,-1
    sbrc r25,4
    subi r18,-3
    mov r0,r24
    and r0,r25
    sbrc r0,4
    subi r18,-1
    rjmp patch_done
N_load_bank_3_update_nametable_tiles:
    lds r18,base_buffer
    cpi r18,0x50
    brsh patch_full
    rcall patch_put
    ori r24,1           /* half-size patch */
    st -Z,r24
    subi r18,-11
    sbrs r8,7
    subi r18,-6
patch_done:
    sts base_buffer,r18
    mov r24,r8
    andi r24,127
    mov r8,r24          /* set_ppu_addresses_in_mem leaves it so */
    clc
    ret
patch_full:
    sec
    ret
/* Queue {picture, y, x} and leave Z after x, r24=x, r25=scrolled y. */
patch_put:
    lds r30,base_patch_head
    mov r31,r30
    inc r31
    andi r31,15
    sts base_patch_head,r31
    mov r31,r30
    lsl r30
    add r30,r31
    clr r31
    subi r30,lo8(-(base_patches))
    sbci r31,hi8(-(base_patches))
    st Z+,r8
    mov r25,r17
    andi r24,0xf8
    lds r19,nes_0fc
    add r25,r19
    brcs 1f
    cpi r25,0xf0
    brlo 2f
    sec
1:  ldi r19,15
    adc r25,r19
2:  andi r25,0xf8
    st Z+,r25
    st Z+,r24
    ret
.global BaseTick
/* r24, r22 = pads in NES order (right=1 ... A=128) */
BaseTick:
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
    ldi r28,lo8(nes_P)
    ldi r29,hi8(nes_P)
    rcall base_pad
    adiw r28,P_STRIDE
    mov r24,r22
    rcall base_pad
    lds r24,nes_01a
    inc r24
    sts nes_01a,r24
    sts base_buffer,r1
    ldi r30,lo8(base_scratch)
    ldi r31,hi8(base_scratch)
    ld r2,Z+
    ld r3,Z+
    ld r4,Z+
    ld r5,Z+
    ld r6,Z+
    ld r7,Z+
    ld r8,Z+
    ld r9,Z+
    ld r10,Z+
    ld r11,Z+
    ld r12,Z+
    ld r13,Z+
    ld r14,Z+
    ld r15,Z+
    ld r20,Z+
    ld r21,Z+
    ld r22,Z+
    ld r23,Z+
    lds r24,nes_02c
    cpi r24,4
    brne 1f
    call R_level_routine_04
    rjmp base_tick_after
1:  cpi r24,8
    brne 1f
    call R_level_routine_08
    rjmp base_tick_after
1:  cpi r24,9
    brne 1f
    call R_level_routine_09
    rjmp base_tick_after
1:  cpi r24,10
    brne base_tick_after
    call R_level_routine_0a
base_tick_after:
    ldi r30,lo8(base_scratch)
    ldi r31,hi8(base_scratch)
    st Z+,r2
    st Z+,r3
    st Z+,r4
    st Z+,r5
    st Z+,r6
    st Z+,r7
    st Z+,r8
    st Z+,r9
    st Z+,r10
    st Z+,r11
    st Z+,r12
    st Z+,r13
    st Z+,r14
    st Z+,r15
    st Z+,r20
    st Z+,r21
    st Z+,r22
    st Z+,r23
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
base_pad:
    ldd r25,Y+P_PAD
    com r25
    and r25,r24
    std Y+P_PRESS,r25
    std Y+P_PAD,r24
    ret
#include "base_logic.inc"
