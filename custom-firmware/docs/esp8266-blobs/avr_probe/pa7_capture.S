/* ============================================================================
 * pa7_capture.S — ATmega644 @ 28.636363 MHz Cycle-Tight PA7 (ESP8266 GPIO0)
 *                 Pulse-Width Capture + Simultaneous High-Baud UART0 Stress
 *
 * Electrical safety:
 *   - Forces PA7 to pure high-Z input (DDRA7=0, PORTA7=0) before sampling.
 *     NEVER drives 5 V onto ESP8266 3.3 V GPIO0!
 *
 * Timer1 preservation:
 *   - Uzebox uses Timer1 (OCR1A / TIMER1_COMPA) for NTSC HSYNC video timing.
 *   - Runs inside a bounded cli() burst, saves TCCR1A/TCCR1B/OCR1A/TIMSK1,
 *     runs Timer1 free-running at F_CPU/8 (3.579545 MHz = 0.279365 us/tick,
 *     18.308 ms/wrap), then restores Timer1 in proper AVR 16-bit write order
 *     (HIGH byte first) and restores SREG (re-enabling video cleanly).
 *
 * Signature (AVR-GCC ABI):
 *   void pa7_capture_burst(pa7_stats_t *st [r25:r24],
 *                          uint8_t wraps   [r22],
 *                          uint8_t flags   [r20]);
 * ============================================================================ */

#include <avr/io.h>

/* pa7_stats_t byte offsets (must match pa7_capture.h!) */
.equ OFF_TX_SEQ,       45
.equ OFF_TX_BYTES,     46
.equ OFF_RX_BYTES,     50
.equ OFF_RX_FERR,      54
.equ OFF_RX_DOR,       56
.equ OFF_STUCK_WRAPS,  58

.equ FLAG_ACTIVE_HIGH, 0   /* bit 0 */
.equ FLAG_TX_STRESS,   1   /* bit 1 */
.equ FLAG_RX_DRAIN,    2   /* bit 2 */

.text
.global pa7_capture_burst
.type pa7_capture_burst, @function

pa7_capture_burst:
    /* Save callee-saved registers (r2..r17, r28..r29) used by our hot loop */
    push    r2
    push    r3
    push    r4
    push    r5
    push    r6
    push    r7
    push    r8
    push    r9
    push    r10
    push    r11
    push    r12
    push    r13
    push    r14
    push    r15
    push    r16
    push    r17
    push    r28
    push    r29

    /* Y (r29:r28) = pa7_stats_t *st */
    movw    r28, r24
    mov     r16, r22        /* r16 = remaining wraps */
    mov     r17, r20        /* r17 = flags */

    /* Polarity XOR mask in r14:
     *   active-LOW  (flag bit0 == 0) -> r14 = 0x80 (pin LOW  => bit7 = 1 = active)
     *   active-HIGH (flag bit0 == 1) -> r14 = 0x00 (pin HIGH => bit7 = 1 = active) */
    ldi     r18, 0x80
    sbrc    r17, FLAG_ACTIVE_HIGH
    ldi     r18, 0x00
    mov     r14, r18

    /* Save SREG and mask all interrupts (pause HSYNC during exact burst) */
    in      r2, _SFR_IO_ADDR(SREG)
    cli

    /* Enforce PA7 high-Z input (no internal 5 V pull-up, no output drive!) */
    cbi     _SFR_IO_ADDR(DDRA), 7
    cbi     _SFR_IO_ADDR(PORTA), 7

    /* Save Uzebox Timer1 state */
    lds     r3, _SFR_MEM_ADDR(TIMSK1)
    lds     r4, _SFR_MEM_ADDR(TCCR1A)
    lds     r5, _SFR_MEM_ADDR(TCCR1B)
    lds     r6, _SFR_MEM_ADDR(OCR1AL)
    lds     r7, _SFR_MEM_ADDR(OCR1AH)

    /* Configure Timer1: normal mode (0..65535), prescaler /8 (3.579545 MHz) */
    ldi     r18, 0
    sts     _SFR_MEM_ADDR(TIMSK1), r18
    sts     _SFR_MEM_ADDR(TCCR1B), r18      /* stop timer while zeroing */
    sts     _SFR_MEM_ADDR(TCCR1A), r18
    sts     _SFR_MEM_ADDR(TCNT1H), r18      /* AVR 16-bit write: HIGH first */
    sts     _SFR_MEM_ADDR(TCNT1L), r18
    ldi     r18, (1 << TOV1) | (1 << OCF1A) | (1 << OCF1B)
    out     _SFR_IO_ADDR(TIFR1), r18        /* write-1-to-clear flags */
    ldi     r18, (1 << CS11)                /* clk/8 = 0.279365 us/tick */
    sts     _SFR_MEM_ADDR(TCCR1B), r18

    /* Initial state:
     *   r15 = in_pulse (0 = idle, 1 = actively measuring a pulse, 2 = wait-for-idle)
     *   If PA7 is already active at burst entry, wait for it to return idle first
     *   so we never record a truncated partial pulse!
     *   r12:r13 = t_start (low:high)
     *   r11     = saw_edge_this_wrap (detects stuck-active pin) */
    in      r18, _SFR_IO_ADDR(PINA)
    eor     r18, r14
    ldi     r19, 0
    sbrc    r18, 7
    ldi     r19, 2          /* started mid-pulse -> wait for idle first */
    mov     r15, r19
    clr     r11
    clr     r12
    clr     r13

    /* Early exit if wraps == 0 */
    tst     r16
    brne    .L_loop
    rjmp    .L_done

/* ============================================================================
 * Hot Capture Loop (~7 cycles idle = 0.24 us; ~12 cycles with UART stress = 0.42 us)
 * ============================================================================ */
.L_loop:
    /* 1. Sample PA7 immediately */
    in      r18, _SFR_IO_ADDR(PINA)
    eor     r18, r14        /* bit 7 == 1 iff pulse is currently ACTIVE */

    /* Fast dispatch on r15 (0=idle, 1=in_pulse, 2=wait_for_idle) */
    tst     r15
    brne    .L_not_idle

    /* State 0 (IDLE): check for rising edge of active state (bit 7 == 1) */
    sbrc    r18, 7
    rjmp    .L_pulse_start
    rjmp    .L_check_uart

.L_not_idle:
    /* State 1 (IN_PULSE) or State 2 (WAIT_FOR_IDLE): look for inactive (bit 7 == 0) */
    sbrs    r18, 7
    rjmp    .L_pulse_or_wait_end
    rjmp    .L_check_uart

.L_pulse_start:
    /* Latch 16-bit TCNT1 (AVR 16-bit read: LOW byte first!) */
    lds     r12, _SFR_MEM_ADDR(TCNT1L)
    lds     r13, _SFR_MEM_ADDR(TCNT1H)
    ldi     r18, 1
    mov     r15, r18        /* state = IN_PULSE */
    mov     r11, r18        /* saw_edge_this_wrap = 1 */
    rjmp    .L_check_uart

.L_pulse_or_wait_end:
    /* Latch end timestamp FIRST before checking state 1 vs 2 */
    lds     r22, _SFR_MEM_ADDR(TCNT1L)
    lds     r23, _SFR_MEM_ADDR(TCNT1H)
    mov     r18, r15
    clr     r15             /* next state = IDLE */
    cpi     r18, 1
    brne    .L_check_uart   /* was state 2 (partial pulse at start): discard */

    /* Compute 16-bit wrap-safe duration: dt = t_end - t_start */
    sub     r22, r12
    sbc     r23, r13

    /* Record completed pulse via C helper: pa7_record_pulse(st=Y, ticks=r23:r22) */
    movw    r24, r28
    call    pa7_record_pulse
    ldi     r18, 1
    mov     r11, r18        /* saw_edge_this_wrap = 1 */
    /* Fall through to UART + wrap check */

/* 2. Optional simultaneous high-baud UART0 TX stress & RX error drain */
.L_check_uart:
    mov     r18, r17
    andi    r18, (1 << FLAG_TX_STRESS) | (1 << FLAG_RX_DRAIN)
    brne    .L_uart_active
    rjmp    .L_check_wrap
.L_uart_active:

    lds     r19, _SFR_MEM_ADDR(UCSR0A)

    /* TX stress: if enabled and UDRE0 == 1, send rolling sequence byte */
    sbrs    r17, FLAG_TX_STRESS
    rjmp    .L_check_rx
    sbrs    r19, UDRE0
    rjmp    .L_check_rx
    ldd     r20, Y+OFF_TX_SEQ
    sts     _SFR_MEM_ADDR(UDR0), r20
    inc     r20
    std     Y+OFF_TX_SEQ, r20
    /* Increment 32-bit tx_bytes */
    ldd     r20, Y+OFF_TX_BYTES+0
    ldd     r21, Y+OFF_TX_BYTES+1
    ldd     r22, Y+OFF_TX_BYTES+2
    ldd     r23, Y+OFF_TX_BYTES+3
    subi    r20, lo8(-1)
    sbci    r21, hi8(-1)
    sbci    r22, hlo8(-1)
    sbci    r23, hhi8(-1)
    std     Y+OFF_TX_BYTES+0, r20
    std     Y+OFF_TX_BYTES+1, r21
    std     Y+OFF_TX_BYTES+2, r22
    std     Y+OFF_TX_BYTES+3, r23

.L_check_rx:
    sbrs    r17, FLAG_RX_DRAIN
    rjmp    .L_check_wrap
    sbrs    r19, RXC0
    rjmp    .L_check_wrap
    /* Always read UCSR0A error bits BEFORE reading UDR0 (already in r19) */
    lds     r20, _SFR_MEM_ADDR(UDR0)
    /* Increment 32-bit rx_bytes */
    ldd     r20, Y+OFF_RX_BYTES+0
    ldd     r21, Y+OFF_RX_BYTES+1
    ldd     r22, Y+OFF_RX_BYTES+2
    ldd     r23, Y+OFF_RX_BYTES+3
    subi    r20, lo8(-1)
    sbci    r21, hi8(-1)
    sbci    r22, hlo8(-1)
    sbci    r23, hhi8(-1)
    std     Y+OFF_RX_BYTES+0, r20
    std     Y+OFF_RX_BYTES+1, r21
    std     Y+OFF_RX_BYTES+2, r22
    std     Y+OFF_RX_BYTES+3, r23
    /* Tally framing error (FE0) */
    sbrs    r19, FE0
    rjmp    .L_check_dor
    ldd     r20, Y+OFF_RX_FERR+0
    ldd     r21, Y+OFF_RX_FERR+1
    subi    r20, lo8(-1)
    sbci    r21, hi8(-1)
    std     Y+OFF_RX_FERR+0, r20
    std     Y+OFF_RX_FERR+1, r21
.L_check_dor:
    /* Tally data overrun (DOR0) */
    sbrs    r19, DOR0
    rjmp    .L_check_wrap
    ldd     r20, Y+OFF_RX_DOR+0
    ldd     r21, Y+OFF_RX_DOR+1
    subi    r20, lo8(-1)
    sbci    r21, hi8(-1)
    std     Y+OFF_RX_DOR+0, r20
    std     Y+OFF_RX_DOR+1, r21

/* 3. Check Timer1 16-bit overflow (18.308 ms per wrap) */
.L_check_wrap:
    in      r18, _SFR_IO_ADDR(TIFR1)
    sbrs    r18, TOV1
    rjmp    .L_loop

    /* Clear TOV1 by writing 1 */
    ldi     r18, (1 << TOV1)
    out     _SFR_IO_ADDR(TIFR1), r18

    /* Detect if pin stayed active across the entire 18.3 ms wrap with no edge */
    tst     r15
    breq    .L_wrap_next
    tst     r11
    brne    .L_wrap_next
    ldd     r20, Y+OFF_STUCK_WRAPS+0
    ldd     r21, Y+OFF_STUCK_WRAPS+1
    subi    r20, lo8(-1)
    sbci    r21, hi8(-1)
    std     Y+OFF_STUCK_WRAPS+0, r20
    std     Y+OFF_STUCK_WRAPS+1, r21
    /* Prevent wrapped >18.3 ms pulse from aliasing as a short dt */
    ldi     r18, 2
    mov     r15, r18

.L_wrap_next:
    clr     r11
    dec     r16
    breq    .L_done
    rjmp    .L_loop

/* ============================================================================
 * Restore Uzebox Timer1 (HSYNC) and SREG cleanly
 * ============================================================================ */
.L_done:
    ldi     r18, 0
    sts     _SFR_MEM_ADDR(TCCR1B), r18      /* stop Timer1 */
    sts     _SFR_MEM_ADDR(TCCR1A), r4       /* restore TCCR1A */
    sts     _SFR_MEM_ADDR(OCR1AH), r7       /* restore OCR1A: HIGH byte first! */
    sts     _SFR_MEM_ADDR(OCR1AL), r6
    sts     _SFR_MEM_ADDR(TCNT1H), r18      /* zero TCNT1: HIGH byte first! */
    sts     _SFR_MEM_ADDR(TCNT1L), r18
    ldi     r18, (1 << TOV1) | (1 << OCF1A) | (1 << OCF1B)
    out     _SFR_IO_ADDR(TIFR1), r18        /* clear any stale compare/ovf flags */
    sts     _SFR_MEM_ADDR(TCCR1B), r5       /* restart Timer1 with kernel prescaler */
    sts     _SFR_MEM_ADDR(TIMSK1), r3       /* re-enable HSYNC compare interrupt */

    out     _SFR_IO_ADDR(SREG), r2          /* restore caller interrupt state */

    pop     r29
    pop     r28
    pop     r17
    pop     r16
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     r11
    pop     r10
    pop     r9
    pop     r8
    pop     r7
    pop     r6
    pop     r5
    pop     r4
    pop     r3
    pop     r2
    ret
.size pa7_capture_burst, . - pa7_capture_burst
