/* u8 JnbQueueInput(u8 compact_pad, u8 local_mask, u16 epoch)
 * r24=pad (0..7), r22=local mask (1/2/4/8), r21:20=epoch.
 * Same 0x31/11-byte input record as um_snapshot. Caller has established an
 * active ready stream with no partially encoded frame or control transaction.
 * Foreground is the sole producer; HSync may only consume published bytes.
 * Reserve the exact escaped frame, write behind the unpublished head, then
 * publish once with an atomic byte store. No SPI, IRQ masking, SRAM scratch,
 * packet object or saved registers. JnbCrc8 uses the existing transport table.
 * Return 1 for a complete queued frame, 0 for insufficient space (no writes).
 */
#ifndef UART_TX_BUFFER_SIZE
#define UART_TX_BUFFER_SIZE 64
#endif
#if UART_TX_BUFFER_SIZE<2 || UART_TX_BUFFER_SIZE>256 || (UART_TX_BUFFER_SIZE & (UART_TX_BUFFER_SIZE-1))
#error UART TX buffer must be a power of two in 2..256
#endif
.section .text.JnbQueueInput,"ax",@progbits
.global JnbQueueInput
.type JnbQueueInput,@function
.global JnbAtomicInput
.set JnbAtomicInput,1
JnbQueueInput:
    mov r18,r24
    movw r26,r20
    clr r19
    sbrc r22,1
    ldi r19,1
    sbrc r22,2
    ldi r19,2
    sbrc r22,3
    ldi r19,3
    ldi r24,151             /* CRC-8/ATM of the fixed opcode 0x31 */
    mov r22,r26
    rcall JnbCrc8
    mov r22,r27
    rcall JnbCrc8
    mov r22,r19
    rcall JnbCrc8
    clr r22
    ldi r23,10
.Linput_crc_tail:
    cpi r23,4
    brne .Linput_crc_byte
    mov r22,r18
.Linput_crc_byte:
    rcall JnbCrc8
    clr r22
    dec r23
    brne .Linput_crc_tail
    mov r20,r24
    movw r22,r26
    ldi r30,17
.macro INPUT_ESCAPE_SIZE reg
    mov r31,\reg
    subi r31,0x7d
    cpi r31,2
    adc r30,r1
.endm
    INPUT_ESCAPE_SIZE r22
    INPUT_ESCAPE_SIZE r23
    INPUT_ESCAPE_SIZE r20
    /* Head remains ours and unchanged until the single final publication. */
    lds r25,uart_tx_head
    lds r21,uart_tx_tail
    sub r21,r25
    dec r21
    andi r21,UART_TX_BUFFER_SIZE-1
    cp r21,r30
    brsh .Linput_reserved
    clr r24
    ret
.Linput_reserved:
    ldi r26,lo8(uart_tx_buf)
    ldi r27,hi8(uart_tx_buf)
    add r26,r25
    adc r27,r1
    ldi r24,0x7e
    rcall .Linput_put
    ldi r24,0x31
    rcall .Linput_put
    mov r24,r22
    rcall .Linput_escaped
    mov r24,r23
    rcall .Linput_escaped
    mov r24,r19
    rcall .Linput_put
    ldi r21,6
    rcall .Linput_zeros
    mov r24,r18
    rcall .Linput_put
    ldi r21,3
    rcall .Linput_zeros
    mov r24,r20
    rcall .Linput_escaped
    ldi r24,0x7e
    rcall .Linput_put
    sts uart_tx_head,r25
    ldi r24,1
    ret
.Linput_zeros:
    clr r24
.Linput_zero_next:
    rcall .Linput_put
    dec r21
    brne .Linput_zero_next
    ret
.Linput_escaped:
    mov r30,r24
    subi r30,0x7d
    cpi r30,2
    brsh .Linput_put
    ldi r24,0x7d
    rcall .Linput_put
    mov r24,r30
    subi r24,lo8(-0x5d)
.Linput_put:
    st X+,r24
    inc r25
    andi r25,UART_TX_BUFFER_SIZE-1
    brne .Linput_no_wrap
    subi r26,lo8(UART_TX_BUFFER_SIZE)
    sbci r27,hi8(UART_TX_BUFFER_SIZE)
.Linput_no_wrap:
    ret
.size JnbQueueInput,.-JnbQueueInput
