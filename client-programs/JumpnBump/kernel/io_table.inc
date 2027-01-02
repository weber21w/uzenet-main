/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Uzebox initialization register/value pairs, production profile.
 * Flash byte pairs: data-space register address, initial value.
 * The source stays here so the startup assembly has no hidden C-generated
 * constants. Keep its placement in support.s to preserve baseline ordering.
 */
.type io_table,@object
io_table:
    .byte 0x81,0x00 /* TCCR1B: stop sync timer */
    .byte 0x45,0x00 /* TCCR0B: stop color-clock timer */
    .byte 0x5d,0xff /* SPL: stack top 0x0fff, below the sample ring */
    .byte 0x5e,0x0f /* SPH */
    .byte 0x27,0xff /* DDRC: video DAC */
    .byte 0x2a,0xd2 /* DDRD: audio, SD CS, LED, UART TX */
    .byte 0x2b,0x7d /* PORTD: SD CS high, LED on, input pullups */
    .byte 0x21,0x0c /* DDRA: controller latch/clock */
    .byte 0x22,0xfb /* PORTA: controller data pullups */
    .byte 0x85,0x00 /* TCNT1H */
    .byte 0x84,0x00 /* TCNT1L */
    .byte 0x89,0x03 /* OCR1AH */
    .byte 0x88,0x8d /* OCR1AL: double-rate sync period 909 */
    .byte 0x81,0x09 /* TCCR1B: CTC, no prescaler */
    .byte 0x6f,0x02 /* TIMSK1: compare-A interrupt */
    .byte 0x44,0x42 /* TCCR0A: color-clock toggle, CTC */
    .byte 0x47,0x00 /* OCR0A: divide CPU clock by two */
    .byte 0x45,0x01 /* TCCR0B: no prescaler */
    .byte 0xb0,0x83 /* TCCR2A: fast PWM audio */
    .byte 0xb3,0x00 /* OCR2A: initial duty cycle */
    .byte 0xb1,0x01 /* TCCR2B: no prescaler */
    .byte 0x24,0xb9 /* DDRB: sync, clock, video CE and SPI outputs */
    .byte 0x25,0x57 /* PORTB: sync/video CE high, input pullups */
    .byte 0x8a,0x1d /* OCR1BL */
    .byte 0x8b,0x03 /* OCR1BH: vsync compare-B */
io_table_end:
.size io_table,.-io_table
.if (io_table_end-io_table) != 50
.error "Jump'n Bump initialization requires the audited 25 I/O pairs"
.endif
