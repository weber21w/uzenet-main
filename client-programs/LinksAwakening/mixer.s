/* Four GB oscillators; fixed work, no SPI/SD access inside HSYNC.
 * Pulse duty phases are rotated relative to hardware. Noise uses the complete
 * packed LFSR prefixes, allowing >1 LFSR clock/sample without variable loops.
 * Z/r0 are already saved by the kernel; r18..r23 are saved here.
 */
#include <avr/io.h>
#include <defines.h>
#if COMBAT
#include "link_uart.s"
#endif
.global InitSound,update_sound,update_sound_buffer,update_sound_buffer_2
.global update_sound_buffer_fast,process_music,sound_enabled,mixer
.section .bss
sound_enabled: .space 1
mixer: .space 1
.section .text
InitSound:
    jmp GbAudioReset
process_music:
    ret
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    lds r24,GbLastSample
    sts _SFR_MEM_ADDR(OCR2A),r24
    ret
.macro GB_PULSE offset
    lds ZH,GbPulses+\offset
    lds r0,GbPulses+\offset+2
    add ZH,r0
    sts GbPulses+\offset,ZH
    lds ZH,GbPulses+\offset+1
    lds r0,GbPulses+\offset+3
    adc ZH,r0
    sts GbPulses+\offset+1,ZH
    lds r0,GbPulses+\offset+4
    cp ZH,r0
    clr r0
    sbc r0,r0
    lds ZH,GbPulses+\offset+5
    and ZH,r0
    add r18,ZH
.endm
update_sound:
    lds r0,GbLastSample
    sts _SFR_MEM_ADDR(OCR2A),r0
    sbrs ZL,0
    rjmp .Lnormal
#if COMBAT
    push r18
    push r19
    LINK_UART
    pop r19
    pop r18
    .rept 6
#else
    .rept 54
#endif
    nop
    .endr
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    ldi ZL,0
.Lnormal:
    push r18
    push r19
    push r20
    push r21
    push r22
    push r23
    /* EQ and serration lines synthesize too. Bit 1 marks normal HSYNC, the
       only mode that raises its edge below. */
    mov r22,ZL
    lds r18,GbCenter
    GB_PULSE 0
    GB_PULSE 6
    lds ZH,GbWavePhase
    lds r0,GbWaveStep
    add ZH,r0
    sts GbWavePhase,ZH
    lds ZH,GbWavePhase+1
    lds r0,GbWaveStep+1
    adc ZH,r0
    sts GbWavePhase+1,ZH
    lsr ZH
    lsr ZH
    lsr ZH
    mov ZL,ZH
    lds r0,GbWaveOffset
    add ZL,r0
    ldi ZH,0
    subi ZL,lo8(-(GbWaveSamples))
    sbci ZH,hi8(-(GbWaveSamples))
    ld r0,Z
    add r18,r0
    /* Use 14 former padding cycles for the start of noise phase advance.
       NOP/SBI preserve its carry until the remaining high-byte ADC below. */
    lds r21,GbNoisePhase
    lds r0,GbNoiseStep
    add r21,r0
    sts GbNoisePhase,r21
    lds r19,GbNoisePhase+1
    lds r0,GbNoiseStep+1
    adc r19,r0
    lds r20,GbNoisePhase+2
    .rept 17
    nop
    .endr
    sbrc r22,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    /* 24-bit 16.8 phase, modulo 32767 or 127. Max step is <35 bits/sample;
     * either period therefore needs at most one subtraction. */
    lds r0,GbNoiseStep+2
    adc r20,r0
    lds r22,GbNoisePeriod
    lds r23,GbNoisePeriod+1
    cp r19,r22
    cpc r20,r23
    brlo .Lnowrap
    sub r19,r22
    sbc r20,r23
    rjmp .Lwrapped
.Lnowrap:
    nop
    nop
    nop
.Lwrapped:
    sts GbNoisePhase+1,r19
    sts GbNoisePhase+2,r20
    mov ZL,r19
    mov ZH,r20
    lsr ZH
    ror ZL
    lsr ZH
    ror ZL
    lsr ZH
    ror ZL
    /* Bytes >= 2304 are reconstructed from two prefix bytes. The shorter
       path is padded: every phase and both noise widths cost 22 cycles. */
    cpi ZH,9
    brlo .Lnoise_prefix
    subi ZL,lo8(1920)
    sbci ZH,hi8(1920)
    lds r22,GbNoiseBase
    lds r23,GbNoiseBase+1
    add ZL,r22
    adc ZH,r23
    lpm r0,Z
    subi ZL,lo8(-128)
    sbci ZH,hi8(-128)
    lpm r22,Z
    eor r0,r22
    com r0
    rjmp .Lnoise_byte
.Lnoise_prefix:
    lds r22,GbNoiseBase
    lds r23,GbNoiseBase+1
    add ZL,r22
    adc ZH,r23
    lpm r0,Z
    .rept 10
    nop
    .endr
.Lnoise_byte:
    nop /* 14 phase cycles moved before HSYNC; lookup adds 13. */
    andi r19,7
    ldi ZL,lo8(GbBitMasks)
    ldi ZH,hi8(GbBitMasks)
    add ZL,r19
    clr r22
    adc ZH,r22
    lpm r22,Z
    and r0,r22
    lds r22,GbNoiseAmp
    tst r0
    breq .Lsilent
    add r18,r22
    rjmp .Lsample
.Lsilent:
    nop
    nop
.Lsample:
    sts GbLastSample,r18
#if COMBAT
    .global link_uart_begin,link_uart_end
link_uart_begin:
    LINK_UART
link_uart_end:
#endif
    pop r23
    pop r22
    pop r21
    pop r20
    pop r19
    pop r18
    ret
