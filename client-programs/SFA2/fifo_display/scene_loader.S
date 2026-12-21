/* GPL-3.0-or-later. Lossless story-page loader. All work is foreground;
 * interrupts remain enabled. FATFS occupies walk_cache[0,42). Input reuses the inactive geometry plane at bounds[1024,1536);
 * output keeps its 64-byte window in the existing transfer scratch. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
#ifdef L_DIALOGUE_DIRECTORY_SLOT
.section .text.CopySceneBank,"ax",@progbits
.global CopySceneBank
.type CopySceneBank,@function
/* entry=r24 (one based), pages=r22. Directory records are three disk u32s:
 * RLE graphics offset, shared music offset, music byte count. */
CopySceneBank:
    tst r24
    breq .Lscene_invalid
    cpi r24,L_DIALOGUE_SCENE_COUNT+1
    brlo 1f
.Lscene_invalid:
    ldi r24,5
    ret
1:  lds r18,walk_error
    cpi r18,254
    breq 2f
    ldi r18,1
    sts menu_idle_dirty,r18
2:  push r8
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    .rept 12
    push r1
    .endr
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    mov r8,r22
    dec r24
    ldi r18,12
    mul r24,r18
    call FrontendShared7
    ADDI32 r22,r23,r24,r25,L_DIALOGUE_DIRECTORY_SLOT
    call FrontendShared1
    LD32 r22,r23,r24,r25,Y,1
    LI32 r18,r19,r20,r21,L_MENU_IDLE_SLOT
    lds r26,game+27
    tst r26
    breq 1f
    LI32 r18,r19,r20,r21,L_SELECT_BG_OFFSET
1:  ldi r26,100
    mul r8,r26
    clr r14
    mov r15,r0
    mov r16,r1
    clr r1
    clr r17
    call CopySceneRLE
    tst r24
    breq 1f
    rjmp .Lscene_done
1:
#ifdef L_DIALOGUE_MUSIC_FIRST_SLOT
    /* Both dialogue and endings use these four segment addresses. The
     * selection track is inactive; its VS track and both fighters stay intact. */
    LD32 r22,r23,r24,r25,Y,5
    LI32 r18,r19,r20,r21,L_DIALOGUE_MUSIC_FIRST_SLOT
    ldi r26,lo8(2*L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    mov r14,r26
    ldi r26,hi8(2*L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    mov r15,r26
    ldi r16,hh8(2*L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    ldi r17,hhi8(2*L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    call CopyDiskBank
    tst r24
    breq 1f
    rjmp .Lscene_done
1:
    LD32 r22,r23,r24,r25,Y,5
    ADDI32 r22,r23,r24,r25,(2*L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    LI32 r18,r19,r20,r21,L_DIALOGUE_MUSIC_SECOND_SLOT
    ldi r26,lo8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    mov r14,r26
    ldi r26,hi8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    mov r15,r26
    ldi r16,hh8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    ldi r17,hhi8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    call CopyDiskBank
    tst r24
    breq 1f
    rjmp .Lscene_done
1:
    LD32 r22,r23,r24,r25,Y,5
    ADDI32 r22,r23,r24,r25,(3*L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    LI32 r18,r19,r20,r21,L_DIALOGUE_MUSIC_THIRD_SLOT
    ldi r26,lo8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    mov r14,r26
    ldi r26,hi8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    mov r15,r26
    ldi r16,hh8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    ldi r17,hhi8(L_DIALOGUE_MUSIC_SEGMENT_BYTES)
    call CopyDiskBank
#else
    lds r18,game+27
    tst r18
    breq .Lscene_done
    LD32 r22,r23,r24,r25,Y,5
    LD32 r14,r15,r16,r17,Y,9
    LI32 r18,r19,r20,r21,(L_SELECT_BG_OFFSET+L_DIALOGUE_AUDIO_BASE)
    call CopyDiskBank
#endif
.Lscene_done:
    .rept 12
    pop r0
    .endr
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r8
    ret
.size CopySceneBank,.-CopySceneBank

.section .text.CopySceneRLE,"ax",@progbits
.global CopySceneRLE
.type CopySceneRLE,@function
/* Same ABI as CopyDiskBank. r2:3=input end,4:5=input count,6=output count,
 * 7=error,8:10=remaining,12:14=SPI address,15=token count,16=mode,17=run. */
CopySceneRLE:
    lds r26,walk_load_bytes
    lds r27,walk_load_bytes+1
    lds r30,walk_load_bytes+2
    lds r31,walk_load_bytes+3
    ADD32 r26,r27,r30,r31,r14,r15,r16,r17
    sts walk_load_bytes,r26
    sts walk_load_bytes+1,r27
    sts walk_load_bytes+2,r30
    sts walk_load_bytes+3,r31
    lds r0,walk_error
    inc r0
    inc r0
    brne 1f
    clr r24
    ret
1:  .irp reg,2,3,4,5,6,7,8,9,10,12,13,14,15,16,17,28,29
    push r\reg
    .endr
    push r1
    push r1
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    mov r8,r14
    mov r9,r15
    mov r10,r16
    mov r12,r18
    mov r13,r19
    mov r14,r20
    clr r4
    clr r5
    clr r6
    clr r7
    clr r15
    ADDI32 r22,r23,r24,r25,61952
    call pf_lseek
    or r24,r25
    breq .Lrle_loop
    ldi r24,6
    rjmp .Lrle_done
.Lrle_loop:
    mov r24,r8
    or r24,r9
    or r24,r10
    brne .Lrle_more
    tst r15
    brne .Lrle_read_error
    tst r6
    breq .Lrle_success
    call .Lrle_flush
.Lrle_success:
    clr r24
    rjmp .Lrle_done
.Lrle_more:
    tst r15
    brne .Lrle_emit
    call .Lrle_get
    tst r7
    brne .Lrle_read_error
    mov r16,r24
    andi r16,128
    andi r24,127
    mov r15,r24
    inc r15
    tst r16
    breq .Lrle_emit
    inc r15
    inc r15
    call .Lrle_get
    tst r7
    brne .Lrle_read_error
    mov r17,r24
.Lrle_emit:
    mov r24,r17
    tst r16
    brne 1f
    call .Lrle_get
    tst r7
    brne .Lrle_read_error
1:  ldi r30,lo8(walk_cache+106)
    ldi r31,hi8(walk_cache+106)
    add r30,r6
    adc r31,r1
    st Z,r24
    inc r6
    dec r15
    ldi r18,1
    sub r8,r18
    sbc r9,r1
    sbc r10,r1
    ldi r18,64
    cp r6,r18
    brne .Lrle_loop
    call .Lrle_flush
    rjmp .Lrle_loop
.Lrle_read_error:
    ldi r24,5
.Lrle_done:
    pop r0
    pop r0
    .irp reg,29,28,17,16,15,14,13,12,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    ret

.Lrle_flush:
    mov r24,r14
    movw r22,r12
    ldi r20,lo8(walk_cache+106)
    ldi r21,hi8(walk_cache+106)
    mov r18,r6
    clr r19
    call SpiRamWriteFrom
    add r12,r6
    adc r13,r1
    adc r14,r1
    mov r24,r6
    call CopyProgress
    clr r6
    ret

.Lrle_get:
    mov r24,r4
    or r24,r5
    brne .Lrle_byte
    lds r18,walk_cache+22
    lds r19,walk_cache+23
    andi r19,1
    clr r22
    ldi r23,2
    sub r22,r18
    sbc r23,r19
    ldi r24,lo8(bounds+1024)
    ldi r25,hi8(bounds+1024)
    movw r20,r28
    subi r20,255
    sbci r21,255
    call pf_read
    or r24,r25
    brne .Lrle_input_error
    ldd r24,Y+1
    ldd r25,Y+2
    mov r18,r24
    or r18,r25
    breq .Lrle_input_error
    ldi r18,0
    ldi r19,2
    cp r18,r24
    cpc r19,r25
    brlo .Lrle_input_error
    movw r4,r24
    subi r24,lo8(-(bounds+1024))
    sbci r25,hi8(-(bounds+1024))
    movw r2,r24
.Lrle_byte:
    movw r30,r2
    sub r30,r4
    sbc r31,r5
    ld r24,Z
    ldi r18,1
    sub r4,r18
    sbc r5,r1
    ret
.Lrle_input_error:
    ldi r24,5
    mov r7,r24
    clr r24
    ret
.size CopySceneRLE,.-CopySceneRLE
#endif
