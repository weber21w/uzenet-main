/* Four cycles, exactly matching the former LDS/INC/NOP sequence. Called
 * after ST Z,byte, with Z still pointing into link_rx. The Uzenet producer
 * releases open-drain PA7 on EVERY byte; foreground explicitly resumes it.
 * Even when foreground is interrupted by active scanout, the firmware's
 * bounded tail fits in the RX ring. No C call is added to the scanline. */
.macro GAUNTLET_UART_ADVANCE reg
#if GAUNTLET_UZENET
    subi \reg,lo8(link_rx-1)
    andi \reg,31
    cbi _SFR_IO_ADDR(DDRA),7
#else
    lds \reg,link_rx_head
    inc \reg
    nop
#endif
.endm
