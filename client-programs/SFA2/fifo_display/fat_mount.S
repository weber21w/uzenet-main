/* Hand-written SFA2 AVR assembly derived from Petit FatFs R0.03a.
 * Copyright (C) 2019, ChaN, all right reserved.
 *
 * Petit FatFs module is an open source software. Redistribution and use of
 * Petit FatFs module in source and binary forms, with or without modification,
 * are permitted provided that the following condition is met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this condition and the following disclaimer.
 *
 * This software is provided by the copyright holder and contributors "AS IS"
 * and any warranties related to this software are DISCLAIMED.
 * The copyright owner or contributors be NOT LIABLE for any damages caused
 * by use of this software.
 *
 * Read-only FAT16/32 game profile. No interrupt masks or shared scratch.
 */
#include <avr/io.h>
.section .bss.FatFs,"aw",@nobits
.global FatFs
.type FatFs,@object
FatFs: .space 2
.size FatFs,2
.macro MLD a,b,c,d,off
    ldd \a,Y+\off
    ldd \b,Y+(\off+1)
    ldd \c,Y+(\off+2)
    ldd \d,Y+(\off+3)
.endm
.macro MST a,b,c,d,off
    std Y+\off,\a
    std Y+(\off+1),\b
    std Y+(\off+2),\c
    std Y+(\off+3),\d
.endm
/* Both mount and open reserve36 local bytes with atomic byte pushes. */
.macro MFRAME
    push r28
    push r29
    ldi r18,36
991:push r1
    dec r18
    brne 991b
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
.endm
.macro MUNFRAME
    ldi r18,36
991:pop r0
    dec r18
    brne 991b
    pop r29
    pop r28
.endm

/* Private boot read: Y=frame, r10..13=bsect, r18:19=offset, r16:17=count.
 * Only call-clobbered regs and r16:17 are changed by our helper routines. */
.section .text.FatBootRead,"ax",@progbits
.type FatBootRead,@function
FatBootRead:
    movw r20,r10
    movw r22,r12
    movw r24,r28
    adiw r24,1
    jmp disk_readp
.size FatBootRead,.-FatBootRead
.section .text.FatCheckFs,"ax",@progbits
.type FatCheckFs,@function
FatCheckFs:
    ldi r18,254
    ldi r19,1
    ldi r16,2
    clr r17
    rcall FatBootRead
    or r24,r25
    ldi r24,3
    brne .Lcheck_return
    ldd r18,Y+1
    ldd r19,Y+2
    cpi r18,0x55
    ldi r24,2
    brne .Lcheck_return
    cpi r19,0xaa
    brne .Lcheck_return
    ldi r18,54
    clr r19
    rcall FatBootRead
    or r24,r25
    brne .Lcheck32
    rcall FatIsFA
    breq .Lcheck_return
.Lcheck32:
    ldi r18,82
    clr r19
    rcall FatBootRead
    or r24,r25
    brne .Lcheck_notfat
    rcall FatIsFA
    breq .Lcheck_return
.Lcheck_notfat:
    ldi r24,1
.Lcheck_return:
    ret
.size FatCheckFs,.-FatCheckFs
.section .text.FatIsFA,"ax",@progbits
.type FatIsFA,@function
FatIsFA:
    clr r24
    ldd r18,Y+1
    cpi r18,0x46
    brne 1f
    ldd r18,Y+2
    cpi r18,0x41
1:  ret
.size FatIsFA,.-FatIsFA

.section .text.pf_mount,"ax",@progbits
.global pf_mount
.type pf_mount,@function
pf_mount:
    sts FatFs,r1
    sts FatFs+1,r1
    push r8
    push r9
    movw r8,r24
    call disk_initialize
    sbrs r24,0
    rjmp .Lmount_ready
    ldi r24,2
    rjmp .Lmount_early
.Lmount_ready:
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    MFRAME
    clr r10
    clr r11
    clr r12
    clr r13
    rcall FatCheckFs
    cpi r24,1
    brne .Lmount_format
    ldi r18,190
    ldi r19,1
    ldi r16,16
    rcall FatBootRead
    or r24,r25
    breq 1f
    rjmp .Lmount_disk_error
1:  ldd r18,Y+5
    tst r18
    brne 1f
    rjmp .Lmount_no_fs
1:  MLD r10,r11,r12,r13,9
    rcall FatCheckFs
.Lmount_format:
    cpi r24,3
    brne 1f
    rjmp .Lmount_disk_error
1:  tst r24
    breq 1f
    rjmp .Lmount_no_fs
1:  ldi r18,13
    clr r19
    ldi r16,36
    rcall FatBootRead
    or r24,r25
    breq 1f
    rjmp .Lmount_disk_error
1:  ldd r22,Y+10
    ldd r23,Y+11
    clr r24
    clr r25
    mov r18,r22
    or r18,r23
    brne 1f
    MLD r22,r23,r24,r25,24
1:  ldd r26,Y+4
    /* Multiply FAT sectors by the number of copies, wrapping32. */
    clr r27
    mul r22,r26
    movw r18,r0
    clr r20
    clr r21
    mul r23,r26
    add r19,r0
    adc r20,r1
    adc r21,r27
    mul r24,r26
    add r20,r0
    adc r21,r1
    mul r25,r26
    add r21,r0
    clr r1
    movw r14,r18
    movw r16,r20
    movw r30,r8
    ldd r18,Y+2
    ldd r19,Y+3
    movw r22,r10
    movw r24,r12
    add r22,r18
    adc r23,r19
    adc r24,r1
    adc r25,r1
    std Z+10,r22
    std Z+11,r23
    std Z+12,r24
    std Z+13,r25
    ldd r20,Y+1
    std Z+2,r20
    ldd r22,Y+5
    ldd r23,Y+6
    std Z+4,r22
    std Z+5,r23
    /* Root entries /16, no sector-size rounding (matches Petit FAT). */
    ldi r24,4
1:  lsr r23
    ror r22
    dec r24
    brne 1b
    movw r26,r22
    ldd r22,Y+7
    ldd r23,Y+8
    clr r24
    clr r25
    mov r21,r22
    or r21,r23
    brne 1f
    MLD r22,r23,r24,r25,20
1:  sub r22,r18
    sbc r23,r19
    sbc r24,r1
    sbc r25,r1
    sub r22,r14
    sbc r23,r15
    sbc r24,r16
    sbc r25,r17
    sub r22,r26
    sbc r23,r27
    sbc r24,r1
    sbc r25,r1
    /* Unsigned32 / byte, including the C helper's divide-by-zero result.
     * Numerator becomes quotient; remainder r19:r18 can reach9 bits. */
    clr r18
    clr r19
    ldi r21,32
.Lmount_divide:
    lsl r22
    rol r23
    rol r24
    rol r25
    rol r18
    rol r19
    cp r18,r20
    cpc r19,r1
    brlo 1f
    sub r18,r20
    sbc r19,r1
    ori r22,1
1:  dec r21
    brne .Lmount_divide
    subi r22,254
    sbci r23,255
    sbci r24,255
    sbci r25,255
    std Z+6,r22
    std Z+7,r23
    std Z+8,r24
    std Z+9,r25
    ldi r18,3
    mov r19,r24
    or r19,r25
    brne .Lmount_type
    cpi r22,0xf7
    ldi r19,0xff
    cpc r23,r19
    brsh .Lmount_type
    cpi r22,0xf8
    ldi r19,0x0f
    cpc r23,r19
    brsh 1f
    rjmp .Lmount_no_fs
1:  ldi r18,2
.Lmount_type:
    st Z,r18
    cpi r18,3
    brne .Lmount_root16
    MLD r22,r23,r24,r25,32
    rjmp .Lmount_root_store
.Lmount_root16:
    ldd r22,Z+10
    ldd r23,Z+11
    ldd r24,Z+12
    ldd r25,Z+13
    add r22,r14
    adc r23,r15
    adc r24,r16
    adc r25,r17
.Lmount_root_store:
    std Z+14,r22
    std Z+15,r23
    std Z+16,r24
    std Z+17,r25
    ldd r22,Z+10
    ldd r23,Z+11
    ldd r24,Z+12
    ldd r25,Z+13
    add r22,r14
    adc r23,r15
    adc r24,r16
    adc r25,r17
    add r22,r26
    adc r23,r27
    adc r24,r1
    adc r25,r1
    std Z+18,r22
    std Z+19,r23
    std Z+20,r24
    std Z+21,r25
    std Z+1,r1
    sts FatFs,r8
    sts FatFs+1,r9
    clr r24
    rjmp .Lmount_done
.Lmount_disk_error:
    ldi r24,1
    rjmp .Lmount_done
.Lmount_no_fs:
    ldi r24,6
.Lmount_done:
    MUNFRAME
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
.Lmount_early:
    pop r9
    pop r8
    clr r25
    ret
.size pf_mount,.-pf_mount

.section .progmem.FatName,"a",@progbits
FatName: .ascii "SFA2    UZE"
.section .text.pf_open,"ax",@progbits
.global pf_open
.type pf_open,@function
pf_open:
    ldi r24,lo8(FatName)
    ldi r25,hi8(FatName)
    clr r18
    rjmp FatOpen
.size pf_open,.-pf_open
.section .text.pf_open_root_sfn,"ax",@progbits
.global pf_open_root_sfn
.type pf_open_root_sfn,@function
pf_open_root_sfn:
    ldi r18,1
    rjmp FatOpen
.size pf_open_root_sfn,.-pf_open_root_sfn
.section .text.FatOpen,"ax",@progbits
.type FatOpen,@function
FatOpen:
    lds r30,FatFs
    lds r31,FatFs+1
    mov r19,r30
    or r19,r31
    brne 1f
    ldi r24,5
    clr r25
    ret
1:  std Z+1,r1
    push r4
    push r5
    push r6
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
    mov r6,r18
    movw r8,r30
    movw r10,r24
    MFRAME
    clr r4
    clr r5
    clr r12
    clr r13
    clr r14
    clr r15
    /* dir_rewind checks cluster0 before replacing it with FAT32's root. */
    ldd r18,Z+6
    ldd r19,Z+7
    ldd r20,Z+8
    ldd r21,Z+9
    or r18,r19
    or r18,r20
    or r18,r21
    brne 1f
    rjmp .Lopen_disk_error
1:  ld r18,Z
    cpi r18,3
    breq .Lopen_root32
    ldd r22,Z+14
    ldd r23,Z+15
    ldd r24,Z+16
    ldd r25,Z+17
    rjmp .Lopen_sector_store
.Lopen_root32:
    ldd r22,Z+14
    ldd r23,Z+15
    ldd r24,Z+16
    ldd r25,Z+17
    movw r12,r22
    movw r14,r24
    call SfaFatSector
.Lopen_sector_store:
    MST r22,r23,r24,r25,33
.Lopen_loop:
    MLD r20,r21,r22,r23,33
    mov r18,r4
    andi r18,15
    clr r19
    ldi r24,5
1:  lsl r18
    rol r19
    dec r24
    brne 1b
    ldi r16,32
    clr r17
    movw r24,r28
    adiw r24,1
    call disk_readp
    or r24,r25
    breq 1f
    rjmp .Lopen_disk_error
1:  ldd r18,Y+1
    tst r18
    brne 1f
    rjmp .Lopen_no_file
1:  ldd r18,Y+12
    sbrc r18,3
    rjmp .Lopen_next
    movw r30,r10
    movw r26,r28
    adiw r26,1
    ldi r20,11
.Lopen_compare:
    tst r6
    breq 1f
    ld r18,Z+
    rjmp 2f
1:  lpm r18,Z+
2:  ld r19,X+
    cp r18,r19
    brne .Lopen_next
    dec r20
    brne .Lopen_compare
    ldd r18,Y+12
    sbrc r18,4
    rjmp .Lopen_no_file
    movw r30,r8
    ldd r22,Y+27
    ldd r23,Y+28
    clr r24
    clr r25
    ld r18,Z
    cpi r18,3
    brne 1f
    ldd r24,Y+21
    ldd r25,Y+22
1:  std Z+30,r22
    std Z+31,r23
    std Z+32,r24
    std Z+33,r25
    MLD r22,r23,r24,r25,29
    std Z+26,r22
    std Z+27,r23
    std Z+28,r24
    std Z+29,r25
    std Z+22,r1
    std Z+23,r1
    std Z+24,r1
    std Z+25,r1
    ldi r18,1
    std Z+1,r18
    clr r24
    rjmp .Lopen_done
.Lopen_next:
    ldi r18,1
    add r4,r18
    adc r5,r1
    mov r18,r4
    or r18,r5
    brne 1f
    rjmp .Lopen_no_file
1:  MLD r22,r23,r24,r25,33
    mov r18,r22
    or r18,r23
    or r18,r24
    or r18,r25
    brne 1f
    rjmp .Lopen_no_file
1:  mov r18,r4
    andi r18,15
    breq 1f
    rjmp .Lopen_loop
1:  subi r22,255
    sbci r23,255
    sbci r24,255
    sbci r25,255
    MST r22,r23,r24,r25,33
    movw r30,r8
    mov r18,r12
    or r18,r13
    or r18,r14
    or r18,r15
    brne .Lopen_dynamic
    ldd r18,Z+4
    ldd r19,Z+5
    cp r4,r18
    cpc r5,r19
    brlo 1f
    rjmp .Lopen_no_file
1:  rjmp .Lopen_loop
.Lopen_dynamic:
    ldd r18,Z+2
    tst r18
    brne 1f
    rjmp .Lopen_loop
1:  subi r18,1
    mov r19,r4
    mov r20,r5
    ldi r21,4
1:  lsr r20
    ror r19
    dec r21
    brne 1b
    and r18,r19
    breq 1f
    rjmp .Lopen_loop
1:  movw r22,r12
    movw r24,r14
    call SfaFatGet
    cpi r22,2
    cpc r23,r1
    cpc r24,r1
    cpc r25,r1
    brlo .Lopen_disk_error
    movw r30,r8
    ldd r18,Z+6
    ldd r19,Z+7
    ldd r20,Z+8
    ldd r21,Z+9
    cp r22,r18
    cpc r23,r19
    cpc r24,r20
    cpc r25,r21
    brsh .Lopen_no_file
    movw r12,r22
    movw r14,r24
    call SfaFatSector
    rjmp .Lopen_sector_store
.Lopen_disk_error:
    ldi r24,1
    rjmp .Lopen_done
.Lopen_no_file:
    ldi r24,3
.Lopen_done:
    MUNFRAME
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
    pop r6
    pop r5
    pop r4
    clr r25
    ret
.size FatOpen,.-FatOpen
