/* Contiguous DMA segment used only by the generated banked device adapter.
 * Same register contract as SpiRamWriteFrom. Source r21:r20 is a logical
 * $0200..$02FF address, not an AVR pointer. The dispatcher's validated page2
 * DMA provides one or two contiguous segments to implement OAMADDR rotation.
 * Read-before-write bursts keep all 256 source bytes, with bounded16 scratch.
 * No source RAM, clock state or executable flash writes occur here.
 */
#include "source_abi.h"
#include "banked_devices.h"
#if !SPY_BANKED_STATE
#error Banked DMA requires the canonical SPI source backend
#endif
.section .text.spy_banked_dma_transfer,"ax",@progbits
.global spy_banked_dma_transfer
spy_banked_dma_transfer:
    .irp n,20,21,22,23,24,30,31
    push r\n
    .endr
    SENTER
    movw r12,r20
    movw r14,r22
    movw r16,r18
    mov r28,r24
.Lbanked_dma_chunk:
    ldi r29,SPY_BANKED_DMA_BYTES
    tst r17
    brne .Lbanked_dma_count
    cp r16,r29
    brsh .Lbanked_dma_count
    mov r29,r16
.Lbanked_dma_count:
    movw r22,r12
    ldi r24,hh8(SPY_SPI_STATE)
    subi r22,lo8(-(SPY_SPI_STATE))
    sbci r23,hi8(-(SPY_SPI_STATE))
#ifdef SPY_OAM_PINGPONG
    lds r25,spy_oam_swap
    eor r23,r25
#endif
    ldi r20,lo8(SPY_BANKED_DMA_BUFFER)
    ldi r21,hi8(SPY_BANKED_DMA_BUFFER)
    mov r18,r29
    clr r19
    call SpiRamReadInto
    movw r22,r14
    mov r24,r28
    ldi r20,lo8(SPY_BANKED_DMA_BUFFER)
    ldi r21,hi8(SPY_BANKED_DMA_BUFFER)
    mov r18,r29
    clr r19
    call SpiRamWriteFrom
    add r12,r29
    adc r13,r1
    add r14,r29
    adc r15,r1
    sub r16,r29
    sbc r17,r1
    mov r18,r16
    or r18,r17
    brne .Lbanked_dma_chunk
    .irp n,29,28,17,16,15,14,13,12,31,30,24,23,22,21,20
    pop r\n
    .endr
    ret
