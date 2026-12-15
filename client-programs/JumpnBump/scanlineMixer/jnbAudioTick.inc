/* Full-rate PCM output. The 256-byte SRAM ring holds 255 published samples.
 * ADPCM decoding happens once at boot into the larger SPI RAM cache.
 * The 12-clock pre-sync prefetch supplies r0=PCM sample,
 * and Z=(read byte == published write byte). No SPI runs in the interrupt. */
.macro JNB_AUDIO_PAD CLOCKS
    .if (\CLOCKS)>=3
        ldi ZH,((\CLOCKS)/3)
1:      dec ZH
        brne 1b
    .endif
    .rept ((\CLOCKS)%3)
        nop
    .endr
.endm
.global jnb_audio_tick
.global jnb_audio_tick_end
jnb_audio_tick:
    breq .Ljnb_audio_empty
    push r16
    out _SFR_IO_ADDR(GPIOR1),r0
    in r16,_SFR_IO_ADDR(GPIOR0)
    inc r16
    out _SFR_IO_ADDR(GPIOR0),r16
    pop r16
    clr r1
    JNB_AUDIO_PAD 48
    rjmp jnb_audio_tick_end
.Ljnb_audio_empty:
    push r16
    lds r16,jnb_audio_underruns
    inc r16
    sts jnb_audio_underruns,r16
    pop r16
    clr r1
    JNB_AUDIO_PAD 46
    rjmp jnb_audio_tick_end
jnb_audio_tick_end:
