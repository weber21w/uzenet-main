/* GPL-3.0-or-later. Fixed-cycle, single-byte UART service for RomUpdater.
 * Scratch: r0,r1,r18,Z,SREG. Other registers are untouched.
 * Every path: 36 cycles before RET, 40 including RET, 44 with CALL.
 * Flags latch FE/DOR/UPE; software overflow is latched (diagnostic, not loss recovery).
 */
.section .bss
.global ru_uart_flags
.global ru_uart_overflows
ru_compare_kind: .space 1
ru_uart_flags: .space 1
ru_uart_overflows: .space 1
.section .text
.global ru_uart_poll
ru_uart_poll:
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    sbrs r0,RXC0
    rjmp ru_uart_tx
    /* RX path reaches here at cycle 4. */
    lds r18,ru_uart_flags
    or r18,r0
    sts ru_uart_flags,r18
    ldi ZL,lo8(uart_rx_buf)
    ldi ZH,hi8(uart_rx_buf)
    lds r18,uart_rx_head
    clr r1
    add ZL,r18
    adc ZH,r1
    inc r18
    lds r0,uart_rx_tail
    cp r18,r0
    breq ru_uart_full
    lds r0,_SFR_MEM_ADDR(UDR0)
    st Z,r0
    sts uart_rx_head,r18
    /* cycle 27 */
    WAIT r18,7
    rjmp ru_uart_end
ru_uart_full:
    /* Discard one byte rather than wrap the head onto the unread tail. */
    lds r0,_SFR_MEM_ADDR(UDR0)
    lds r18,ru_uart_overflows
    ori r18,1
    sts ru_uart_overflows,r18
    /* cycle 29 */
    WAIT r18,5
    rjmp ru_uart_end
ru_uart_tx:
    /* No RX: cycle 5. Service at most one outgoing byte. */
    lds r18,uart_tx_tail
    mov ZL,r18
    clr ZH
    subi ZL,lo8(-(uart_tx_buf))
    sbci ZH,hi8(-(uart_tx_buf))
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    lds r1,uart_tx_head
    cp r18,r1
    sbrs r0,UDRE0
    rjmp ru_uart_notready
    breq ru_uart_empty
    ld r0,Z
    sts _SFR_MEM_ADDR(UDR0),r0
    inc r18
    andi r18,(UART_TX_BUFFER_SIZE-1)
    sts uart_tx_tail,r18
    WAIT r18,7
    rjmp ru_uart_end
ru_uart_empty:
    WAIT r18,14
    rjmp ru_uart_end
ru_uart_notready:
    WAIT r18,15
    rjmp ru_uart_end
ru_uart_end:
    ret

/* Glyph zero consumes FOUR physical character cells: 4 * 17 = 68 cycles.
 * Its four-word head is JMP (3 cycles), followed by unreachable padding.
 * No stack is left outstanding when the scanline's overflow interrupt fires.
 */
.global ru_uart_gap
ru_uart_gap:
    out PIXOUT,r21
    WAIT r18,6
    call ru_uart_poll
    adiw XL,2
    ld r18,X+
    mul r18,r20
    movw ZL,r0
    add ZH,r19
    ld r18,X+
    mul r18,r20
    ijmp

/* One extra single-byte opportunity midway through each non-rendered line.
 * The caller has saved ZH for its phase dispatch; all other state is saved here.
 */
.global ru_uart_compare_b
ru_uart_compare_b:
    push r0
    in r0,_SFR_IO_ADDR(SREG)
    push r0
    push r1
    push r18
    push ZL
    call ru_uart_poll
    pop ZL
    pop r18
    pop r1
    pop r0
    out _SFR_IO_ADDR(SREG),r0
    pop r0
    pop ZH
    reti
