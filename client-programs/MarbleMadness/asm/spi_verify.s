
































.macro MM_SPI_WAIT17
    rcall mm_spi_wait17
.endm
.section .text.MmSpiVerify
.global MmSpiVerify
MmSpiVerify:
    mov r25,r18
    or r25,r19
    breq mm_verify_empty
mm_verify_begin:
    call MmSpiReadStart
    ldi r25,255
    out ((((0x2E) + 0x20)) - 0x20),r25
    movw r26,r20
    clr r0
    rjmp .
    rjmp .
    nop
mm_verify_loop:
    subi r18,1
    sbci r19,0
    breq mm_verify_last
    rjmp .
    rjmp .
    rjmp .
    nop
    in r24,((((0x2E) + 0x20)) - 0x20)
    out ((((0x2E) + 0x20)) - 0x20),r25
    ld r22,X+
    eor r24,r22
    or r0,r24
    rjmp mm_verify_loop
mm_verify_last:
    rjmp .
    rjmp .
    rjmp .
    in r24,((((0x2E) + 0x20)) - 0x20)
    ld r22,X+
    eor r24,r22
    or r0,r24
    mov r24,r0
mm_spi_checked_return:
    sbi ((((0X02) + 0x20)) - 0x20),4
    clr r1
    neg r24
    sbc r24,r24
    inc r24
mm_verify_return:
    ret
mm_verify_empty:
    ldi r24,1
    ret
.section .text.MmSpiReadStart
.global MmSpiWriteStart
MmSpiWriteStart:
    ldi r25,2
    rjmp mm_spi_start
.global MmSpiReadStart
MmSpiReadStart:
    ldi r25,3
mm_spi_start:
    cbi ((((0X02) + 0x20)) - 0x20),4
    andi r24,1
    out ((((0x2E) + 0x20)) - 0x20),r25
    MM_SPI_WAIT17
    out ((((0x2E) + 0x20)) - 0x20),r24
    MM_SPI_WAIT17
    out ((((0x2E) + 0x20)) - 0x20),r23
    MM_SPI_WAIT17
    out ((((0x2E) + 0x20)) - 0x20),r22
    rjmp mm_spi_wait17
.section .text.mm_spi_wait17
mm_spi_wait17:
    rcall .Lspi_wait_return
    nop
    rjmp .
.Lspi_wait_return:
    ret
.section .text.MmSpiRecordCrc
.macro MM_RECORD_SPLIT_UPDATE
    rcall mm_record_shared_update
.endm
mm_record_shared_update:
    eor r25,r18
    mov r19,r25
    swap r19
    andi r19,15
    eor r25,r19
    mov r19,r25
    swap r19
    andi r19,240
    eor r19,r24
    mul r25,r22
    eor r19,r1
    eor r0,r25
    mov r24,r0
    mov r25,r19
    ret
.global MmSpiRecordSave
MmSpiRecordSave:
    mov r21,r22
    movw r26,r24
    clr r24
    call MmSpiWriteStart
    ldi r24,255
    ldi r25,255
    ldi r20,134
    ldi r22,32
mm_split_write_loop:
    ld r18,X+
    out ((((0x2E) + 0x20)) - 0x20),r18
    MM_RECORD_SPLIT_UPDATE
    dec r20
    brne mm_split_write_loop
    st X+,r24
    out ((((0x2E) + 0x20)) - 0x20),r24
    MM_SPI_WAIT17
    st X+,r25
    out ((((0x2E) + 0x20)) - 0x20),r25
    MM_SPI_WAIT17
    sbi ((((0X02) + 0x20)) - 0x20),4
    mov r22,r21
    movw r20,r26
    subi r20,136
    sbci r21,0
    ldi r18,136
    clr r19
    clr r24
    rjmp MmSpiVerify
.global MmSpiRecordCheck
MmSpiRecordCheck:
    movw r26,r24
    clr r24
    call MmSpiReadStart
    ldi r24,255
    ldi r25,255
    ldi r20,134
    ldi r22,32
    out ((((0x2E) + 0x20)) - 0x20),r25
    MM_SPI_WAIT17
mm_split_read_loop:
    in r18,((((0x2E) + 0x20)) - 0x20)
    out ((((0x2E) + 0x20)) - 0x20),r18
    st X+,r18
    eor r25,r18
    mov r19,r25
    swap r19
    andi r19,15
    eor r25,r19
    mov r19,r25
    swap r19
    andi r19,240
    eor r19,r24
    mul r25,r22
    eor r19,r1
    eor r0,r25
    mov r24,r0
    mov r25,r19
    dec r20
    brne mm_split_read_loop
    in r18,((((0x2E) + 0x20)) - 0x20)
    out ((((0x2E) + 0x20)) - 0x20),r18
    st X+,r18
    eor r24,r18
    MM_SPI_WAIT17
    in r18,((((0x2E) + 0x20)) - 0x20)
    st X+,r18
    eor r25,r18
    or r24,r25
mm_split_record_return:
    rjmp mm_spi_checked_return
.section .text.MmAudioDataReadWord
.global MmAudioDataReadWord
MmAudioDataReadWord:
    movw r22,r24
mm_audio_word_begin:
    clr r24
    call MmSpiReadStart
    ldi r25,255
    out ((((0x2E) + 0x20)) - 0x20),r25
    MM_SPI_WAIT17
    in r24,((((0x2E) + 0x20)) - 0x20)
    out ((((0x2E) + 0x20)) - 0x20),r25
    MM_SPI_WAIT17
    in r25,((((0x2E) + 0x20)) - 0x20)
    sbi ((((0X02) + 0x20)) - 0x20),4
    ret
.section .text.MmAudioDataRead
.global MmAudioDataRead
MmAudioDataRead:
    movw r22,r24
    cpi r25,0xb8
    brlo mm_audio_word_begin
    movw r26,r24
    lds r18,mm_audio_cache_tag
    lds r19,mm_audio_cache_tag+1
    sub r26,r18
    sbc r27,r19
    cpi r26,4
    cpc r27,r1
    brsh mm_audio_cache_miss
    subi r26,lo8(-(mm_audio_cache))
    sbci r27,hi8(-(mm_audio_cache))
    ld r24,X
    ret
mm_audio_cache_miss:
    sts mm_audio_cache_tag,r24
    sts mm_audio_cache_tag+1,r25
    clr r24
    call MmSpiReadStart
    ldi r26,lo8(mm_audio_cache)
    ldi r27,hi8(mm_audio_cache)
    ldi r18,4
    out ((((0x2E) + 0x20)) - 0x20),r25
mm_audio_cache_fill:
    MM_SPI_WAIT17
    in r24,((((0x2E) + 0x20)) - 0x20)
    st X+,r24
    dec r18
    breq mm_audio_cache_done
    out ((((0x2E) + 0x20)) - 0x20),r25
    rjmp mm_audio_cache_fill
mm_audio_cache_done:
    sbi ((((0X02) + 0x20)) - 0x20),4
    lds r24,mm_audio_cache
    ret
