/* Mix unsigned PCM from an open SpiRamSeqReadStart transaction into SRAM.
 * void JnbMixSfxSamples(volatile u8 *out, u8 count)
 * r25:24=out, r22=count. Caller closes the transaction. F_CPU/2 SPI.
 * Each sample is out + trunc((sample-128)*3/4), saturated to 0..255.
 * The next SPI read runs during arithmetic (minimum >16 clocks).
 * Only call-clobbered registers change; interrupts remain enabled.
 */
#include <avr/io.h>
.section .data.jnb_sfx_gain,"aw",@progbits
.global jnb_sfx_gain
jnb_sfx_gain:
    .byte 96
.section .text.JnbMixSfxSamples,"ax",@progbits
.global JnbMixSfxSamples
.type JnbMixSfxSamples,@function
JnbMixSfxSamples:
    movw r26,r24
    tst r22
    breq .Lmix_done
    lds r19,jnb_sfx_gain
    /* First read may have only just started; later reads overlap mixing. */
    ldi r23,5
1:  dec r23
    brne 1b
    rjmp .
.Lmix_next:
    in r18,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    /* Signed trunc((sample-128)*gain/128), without a 256-byte table. */
    subi r18,128
    fmuls r18,r19
    sbrs r1,7
    rjmp 2f
    tst r0
    breq 2f
    inc r1                /* negative fractional result: truncate toward zero */
2:  mov r18,r1
    clr r1
    clr r20
    sbrc r18,7
    com r20
    ld r21,X
    add r18,r21
    adc r20,r1
    sbrc r20,7
    rjmp .Lmix_low
    tst r20
    breq .Lmix_store
    ldi r18,255
    rjmp .Lmix_store
.Lmix_low:
    clr r18
.Lmix_store:
    st X+,r18
    dec r22
    brne .Lmix_next
.Lmix_done:
    ret
.global jnb_mix_end
jnb_mix_end:
.size JnbMixSfxSamples,.-JnbMixSfxSamples

