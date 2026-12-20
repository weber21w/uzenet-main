/* Bind an already eligible source-clock event to the timed native NMI body.
 * The original work callback retains the loaded ZP in r15:r14. The handler
 * preserves that native ABI and computes all bus times, DMA and elapsed work.
 * Eligibility/next PPU edge belongs to the phase scheduler, not VSync or a
 * guessed frame period here. Caller owns SPI at this explicit service point.
 */
.section .text.spy_source_clock_event,"ax",@progbits
.global spy_source_clock_event
spy_source_clock_event:
    movw r24,r14
    jmp spy_timed_nmi_apply_8066
