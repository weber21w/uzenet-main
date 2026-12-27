/* AVR-GCC ABI: channel=r24,frequency=r23:r20,wave=r18,volume=r16.
 * r16 is an ABI-preserved argument: read it, never modify it. Other used
 * registers are call-clobbered. Cache misses tail-call the existing C DDS
 * conversion; cache hits need no frame, stack or SRAM scratch. */
.section .text.NamcoSetVoice,"ax",@progbits
.global NamcoSetVoice
.type NamcoSetVoice,@function
NamcoSetVoice:
    cpi r24,3
    brlo .L_voice_valid
    ret
.L_voice_valid:
    andi r22,15
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(frequency_cache))
    sbci r31,hi8(-(frequency_cache))
    mov r25,r24
    lsl r25
    lsl r25
#ifndef DD_AUDIO_PACKED
    add r25,r24
#endif
    lds r19,namco_build_offset
    add r19,r25
    ldi r26,lo8(namco_controls)
    ldi r27,hi8(namco_controls)
    add r26,r19
    adc r27,r1
    /* Publish only after all voices, as before; metadata is written first. */
    swap r18
    lsl r18
    andi r18,224
#ifdef DD_AUDIO_PACKED
    adiw r26,2
    ld r24,X
    andi r24,31
    or r24,r18
    st X+,r24
    mov r24,r16
    andi r24,15
    st X,r24
    sbiw r26,3
#else
    adiw r26,3
    st X+,r18
    mov r18,r16
    andi r18,15
    st X,r18
    sbiw r26,4
#endif
    ld r18,Z
    cp r18,r20
    brne .L_voice_miss
    ldd r18,Z+1
    cp r18,r21
    brne .L_voice_miss
    ldd r18,Z+2
    cp r18,r22
    brne .L_voice_miss
    lds r18,namco_queue_write
#ifndef DD_AUDIO_PACKED
    swap r18
#endif
    add r18,r25
    ldi r30,lo8(namco_controls)
    ldi r31,hi8(namco_controls)
    add r30,r18
    adc r31,r1
    ld r18,Z+
    st X+,r18
    ld r18,Z+
    st X+,r18
    ld r18,Z
#ifdef DD_AUDIO_PACKED
    andi r18,31
    ld r24,X
    andi r24,224
    or r18,r24
#endif
    st X,r18
    ret
.L_voice_miss:
    st Z+,r20
    st Z+,r21
    st Z,r22
    mov r24,r19
    clr r23
    jmp NamcoWriteFrequency
.size NamcoSetVoice,.-NamcoSetVoice
