/* Replacement inline output. PCM comes from foreground-decoded ADPCM2.
 * Sync rises at the stock four-channel mixer's cycle 129; return at 230.
 * Never accesses SPI. r0, r1, Z are scratch, matching the stock ABI. */
update_sound:
    push r18
    push r17
    push r16
    mov r18,ZL
    clr r1
.global barb_pcm_begin,barb_pcm_end
barb_pcm_begin:
    lds r16,barbPcmTail
    lds r17,barbPcmHead
    cp r16,r17
    breq .Lpcm_empty
    ldi ZL,lo8(barbPcmBuffer)
    ldi ZH,hi8(barbPcmBuffer)
    add ZL,r16
    adc ZH,r1
    ld r17,Z
    inc r16
    sts barbPcmTail,r16
    rjmp .Lpcm_output
.Lpcm_empty:
    ldi r17,128
    WAIT r16,7
    rjmp .Lpcm_output
.Lpcm_output:
    sts _SFR_MEM_ADDR(OCR2A),r17
barb_pcm_end:
    WAIT r16,31
    sbrc r18,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    WAIT r16,66
    sbrc r18,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
#if BARB_NET
    /* UART_SLOT */
#else
    WAIT r18,86
#endif
    WAIT r18,5
    pop r16
    pop r17
    pop r18
    ret
