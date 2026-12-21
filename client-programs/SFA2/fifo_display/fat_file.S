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
.macro FLD a,b,c,d,off
    ldd \a,Y+\off
    ldd \b,Y+(\off+1)
    ldd \c,Y+(\off+2)
    ldd \d,Y+(\off+3)
.endm
.macro FST a,b,c,d,off
    std Y+\off,\a
    std Y+(\off+1),\b
    std Y+(\off+2),\c
    std Y+(\off+3),\d
.endm
.macro FSZ
    lds r30,FatFs
    lds r31,FatFs+1
.endm
.macro FZERO
    clr r22
    clr r23
    clr r24
    clr r25
.endm
.macro FONE
    ldi r22,1
    clr r23
    clr r24
    clr r25
.endm

/* CLUST/DWORD ABI r22..r25. Leaf, no saved registers. */
.section .text.SfaFatSector,"ax",@progbits
.global SfaFatSector
.type SfaFatSector,@function
SfaFatSector:
    FSZ
    subi r22,2
    sbci r23,0
    sbci r24,0
    sbci r25,0
    ldd r18,Z+6
    ldd r19,Z+7
    ldd r20,Z+8
    ldd r21,Z+9
    subi r18,2
    sbci r19,0
    sbci r20,0
    sbci r21,0
    cp r22,r18
    cpc r23,r19
    cpc r24,r20
    cpc r25,r21
    brlo 1f
    FZERO
    ret
1:  ldd r26,Z+2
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
    ldd r22,Z+18
    ldd r23,Z+19
    ldd r24,Z+20
    ldd r25,Z+21
    add r22,r18
    adc r23,r19
    adc r24,r20
    adc r25,r21
    ret
.size SfaFatSector,.-SfaFatSector

.section .text.SfaFatGet,"ax",@progbits
.global SfaFatGet
.type SfaFatGet,@function
SfaFatGet:
    FSZ
    cpi r22,2
    cpc r23,r1
    cpc r24,r1
    cpc r25,r1
    brlo .Lfat_invalid
    ldd r18,Z+6
    ldd r19,Z+7
    ldd r20,Z+8
    ldd r21,Z+9
    cp r22,r18
    cpc r23,r19
    cpc r24,r20
    cpc r25,r21
    brlo 1f
.Lfat_invalid:
    FONE
    ret
1:  push r16
    push r17
    push r28
    push r29
    push r1
    push r1
    push r1
    push r1
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ld r18,Z
    cpi r18,2
    breq .Lfat16
    cpi r18,3
    breq .Lfat32
    rjmp .Lfat_error
.Lfat16:
    mov r18,r22
    clr r19
    lsl r18
    rol r19
    mov r20,r23
    mov r21,r24
    mov r22,r25
    clr r23
    ldi r16,2
    rjmp .Lfat_read
.Lfat32:
    mov r18,r22
    andi r18,127
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    movw r20,r22
    movw r22,r24
    ldi r24,7
1:  lsr r23
    ror r22
    ror r21
    ror r20
    dec r24
    brne 1b
    ldi r16,4
.Lfat_read:
    ldd r24,Z+10
    ldd r25,Z+11
    ldd r26,Z+12
    ldd r27,Z+13
    add r20,r24
    adc r21,r25
    adc r22,r26
    adc r23,r27
    clr r17
    movw r24,r28
    adiw r24,1
    call disk_readp
    or r24,r25
    brne .Lfat_error
    ldd r22,Y+1
    ldd r23,Y+2
    clr r24
    clr r25
    cpi r16,2
    breq .Lfat_done
    ldd r24,Y+3
    ldd r25,Y+4
    andi r25,15
    rjmp .Lfat_done
.Lfat_error:
    FONE
.Lfat_done:
    pop r0
    pop r0
    pop r0
    pop r0
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size SfaFatGet,.-SfaFatGet

/* Open-file preflight, shared without adding a nested call frame. */
.macro FILE_CHECK fail
    FSZ
    mov r18,r30
    or r18,r31
    ldi r24,5
    brne 991f
    rjmp \fail
991:
    ldd r18,Z+1
    ldi r24,4
    sbrs r18,0
    rjmp \fail
.endm

.section .text.pf_read,"ax",@progbits
.global pf_read
.type pf_read,@function
pf_read:
    /* Preserve buffer before FILE_CHECK uses the return pair. */
    movw r26,r24
    movw r30,r20
    st Z+,r1
    st Z,r1
    FILE_CHECK .Lread_return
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
    movw r28,r30
    movw r8,r26
    movw r10,r22
    movw r12,r20
    FLD r18,r19,r20,r21,26
    FLD r22,r23,r24,r25,22
    sub r18,r22
    sbc r19,r23
    sbc r20,r24
    sbc r21,r25
    cp r18,r10
    cpc r19,r11
    cpc r20,r1
    cpc r21,r1
    brsh .Lfile_read_loop
    movw r10,r18
.Lfile_read_loop:
    mov r18,r10
    or r18,r11
    brne 1f
    clr r24
    rjmp .Lfile_read_done
1:  FLD r18,r19,r20,r21,22
    tst r18
    brne .Lfile_partial
    sbrc r19,0
    rjmp .Lfile_partial
    ldd r16,Y+2
    subi r16,1
    lsr r19
    bst r20,0
    bld r19,7
    and r16,r19
    brne .Lfile_sector
    /* fptr == 0 distinguishes the first cluster from following links. */
    FLD r18,r19,r20,r21,22
    or r18,r19
    or r18,r20
    or r18,r21
    breq .Lfile_first
    FLD r22,r23,r24,r25,34
    call SfaFatGet
    rjmp .Lfile_cluster
.Lfile_first:
    FLD r22,r23,r24,r25,30
.Lfile_cluster:
    cpi r22,2
    cpc r23,r1
    cpc r24,r1
    cpc r25,r1
    brsh 1f
    rjmp .Lfile_read_abort
1:  FST r22,r23,r24,r25,34
.Lfile_sector:
    FLD r22,r23,r24,r25,34
    call SfaFatSector
    mov r18,r22
    or r18,r23
    or r18,r24
    or r18,r25
    brne 1f
    rjmp .Lfile_read_abort
1:  add r22,r16
    adc r23,r1
    adc r24,r1
    adc r25,r1
    FST r22,r23,r24,r25,38
.Lfile_partial:
    ldd r18,Y+22
    ldd r19,Y+23
    andi r19,1
    ldi r24,0
    ldi r25,2
    sub r24,r18
    sbc r25,r19
    cp r10,r24
    cpc r11,r25
    brsh 1f
    movw r24,r10
1:  movw r14,r24
    movw r16,r24
    FLD r20,r21,r22,r23,38
    movw r24,r8
    call disk_readp
    or r24,r25
    brne .Lfile_read_abort
    FLD r18,r19,r20,r21,22
    add r18,r14
    adc r19,r15
    adc r20,r1
    adc r21,r1
    FST r18,r19,r20,r21,22
    sub r10,r14
    sbc r11,r15
    movw r26,r12
    ld r24,X+
    ld r25,X
    add r24,r14
    adc r25,r15
    st X,r25
    st -X,r24
    mov r18,r8
    or r18,r9
    breq 1f
    add r8,r14
    adc r9,r15
1:  rjmp .Lfile_read_loop
.Lfile_read_abort:
    std Y+1,r1
    ldi r24,1
.Lfile_read_done:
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
.Lread_return:
    clr r25
    ret
.size pf_read,.-pf_read

.section .text.pf_lseek,"ax",@progbits
.global pf_lseek
.type pf_lseek,@function
pf_lseek:
    /* FILE_CHECK clobbers r24; preserve the upper offset bytes first. */
    movw r26,r24
    FILE_CHECK .Lseek_return
    movw r24,r26
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r28
    push r29
    movw r28,r30
    FLD r18,r19,r20,r21,26
    cp r18,r22
    cpc r19,r23
    cpc r20,r24
    cpc r21,r25
    brsh 1f
    movw r22,r18
    movw r24,r20
1:  movw r8,r22
    movw r10,r24
    FLD r18,r19,r20,r21,22
    FST r1,r1,r1,r1,22
    or r22,r23
    or r22,r24
    or r22,r25
    brne 1f
    rjmp .Lseek_ok
1:  clr r12
    ldd r22,Y+2
    clr r14
    clr r15
    lsl r22
    adc r14,r1
    mov r13,r22
    mov r26,r18
    or r26,r19
    or r26,r20
    or r26,r21
    breq .Lseek_from_start
    subi r18,1
    sbci r19,0
    sbci r20,0
    sbci r21,0
    movw r22,r12
    movw r24,r14
    subi r22,1
    sbci r23,0
    sbci r24,0
    sbci r25,0
    com r22
    com r23
    com r24
    com r25
    and r18,r22
    and r19,r23
    and r20,r24
    and r21,r25
    cp r18,r8
    cpc r19,r9
    cpc r20,r10
    cpc r21,r11
    brsh .Lseek_from_start
    FST r18,r19,r20,r21,22
    sub r8,r18
    sbc r9,r19
    sbc r10,r20
    sbc r11,r21
    rjmp .Lseek_follow
.Lseek_from_start:
    FLD r22,r23,r24,r25,30
    FST r22,r23,r24,r25,34
.Lseek_follow:
    cp r12,r8
    cpc r13,r9
    cpc r14,r10
    cpc r15,r11
    brlo 1f
    rjmp .Lseek_last
1:  FLD r22,r23,r24,r25,34
    call SfaFatGet
    cpi r22,2
    cpc r23,r1
    cpc r24,r1
    cpc r25,r1
    brsh 1f
    rjmp .Lseek_abort
1:  FLD r18,r19,r20,r21,6
    cp r22,r18
    cpc r23,r19
    cpc r24,r20
    cpc r25,r21
    brlo 1f
    rjmp .Lseek_abort
1:  FST r22,r23,r24,r25,34
    FLD r18,r19,r20,r21,22
    add r18,r12
    adc r19,r13
    adc r20,r14
    adc r21,r15
    FST r18,r19,r20,r21,22
    sub r8,r12
    sbc r9,r13
    sbc r10,r14
    sbc r11,r15
    rjmp .Lseek_follow
.Lseek_last:
    FLD r18,r19,r20,r21,22
    add r18,r8
    adc r19,r9
    adc r20,r10
    adc r21,r11
    FST r18,r19,r20,r21,22
    FLD r22,r23,r24,r25,34
    call SfaFatSector
    mov r18,r22
    or r18,r23
    or r18,r24
    or r18,r25
    breq .Lseek_abort
    ldd r18,Y+23
    ldd r19,Y+24
    lsr r18
    bst r19,0
    bld r18,7
    ldd r19,Y+2
    subi r19,1
    and r18,r19
    add r22,r18
    adc r23,r1
    adc r24,r1
    adc r25,r1
    FST r22,r23,r24,r25,38
.Lseek_ok:
    clr r24
    rjmp .Lseek_done
.Lseek_abort:
    std Y+1,r1
    ldi r24,1
.Lseek_done:
    pop r29
    pop r28
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
.Lseek_return:
    clr r25
    ret
.size pf_lseek,.-pf_lseek
