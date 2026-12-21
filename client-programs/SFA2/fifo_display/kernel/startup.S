/* SFA2 minimal AVR kernel. GPL-3.0-or-later.
 * Hardware setup follows Alec Bourque's Uzebox initialization values.
 * Only video, controllers, timer clock and audio PWM are initialized.
 * .init sections fall through: Timer1 starts immediately before SEI.
 */
#include <avr/io.h>
#include "hardware.inc"

/* Own SRAM initialization explicitly. No C definition is required to pull
 * a library startup fragment into the image. .init4 falls through once,
 * with Timer1 stopped and the CRT's zero register/initial SP established. */
.section .init4,"ax",@progbits
.balign 2
.global SfaDataInit,__do_copy_data,__do_clear_bss,sfa_memory_initialized
.type SfaDataInit,@function
.type __do_copy_data,@function
.type __do_clear_bss,@function
SfaDataInit:
__do_copy_data:
    ldi r26,lo8(__data_start)
    ldi r27,hi8(__data_start)
    ldi r30,lo8(__data_load_start)
    ldi r31,hi8(__data_load_start)
    ldi r18,hi8(__data_end)
    rjmp 2f
1:  lpm r0,Z+
    st X+,r0
2:  cpi r26,lo8(__data_end)
    cpc r27,r18
    brne 1b
__do_clear_bss:
    ldi r26,lo8(__bss_start)
    ldi r27,hi8(__bss_start)
    ldi r18,hi8(__bss_end)
    rjmp 2f
1:  st X+,r1
2:  cpi r26,lo8(__bss_end)
    cpc r27,r18
    brne 1b
sfa_memory_initialized:

.section .init7,"ax",@progbits
.global wdt_init
wdt_init:
    sts _SFR_MEM_ADDR(MCUSR),r1
    ldi r24,(1<<WDCE)|(1<<WDE)
    wdr
    sts _SFR_MEM_ADDR(WDTCSR),r24
    sts _SFR_MEM_ADDR(WDTCSR),r1

.section .init8,"ax",@progbits
.global Initialize
Initialize:
    ldi r30,lo8(sfa_io_table)
    ldi r31,hi8(sfa_io_table)
    ldi r18,(sfa_io_end-sfa_io_table)/2
    clr r27
1:  lpm r26,Z+
    lpm r24,Z+
    st X,r24
    dec r18
    brne 1b
    sts sync_phase,r1
    sts sync_flags,r1
    ldi r24,SYNC_PRE_EQ_PULSES+SYNC_EQ_PULSES+SYNC_POST_EQ_PULSES
    sts sync_pulse,r24
    ldi r24,FRAME_LINES
    sts render_lines_count,r24
    ldi r24,FIRST_RENDER_LINE
    sts first_render_line,r24
    ldi r24,1
    sts sound_enabled,r24
    ldi r24,(1<<OCF1A)|(1<<OCF1B)
    out _SFR_IO_ADDR(TIFR1),r24
    ldi r24,(1<<OCIE1A)
    sts _SFR_MEM_ADDR(TIMSK1),r24
    ldi r24,(1<<WGM12)|(1<<CS10)
    sts _SFR_MEM_ADDR(TCCR1B),r24
    sei

.section .progmem.sfa_io,"a",@progbits
.macro IO address,value
    .byte lo8(\address),lo8(\value)
.endm
sfa_io_table:
    IO _SFR_MEM_ADDR(TCCR1B),0
    IO _SFR_MEM_ADDR(TCCR0B),0
    /* CRT establishes SP once, before data initialization. No second commit. */
    IO _SFR_MEM_ADDR(DDRC),255
    IO _SFR_MEM_ADDR(DDRD),(1<<PD7)|(1<<PD6)|(1<<PD4)|(1<<PD1)
    IO _SFR_MEM_ADDR(PORTD),(1<<PD6)|(1<<PD4)|(1<<PD5)|(1<<PD3)|(1<<PD2)|(1<<PD0)
    IO _SFR_MEM_ADDR(DDRA),12
    IO _SFR_MEM_ADDR(PORTA),251
    IO _SFR_MEM_ADDR(TCNT1H),0
    IO _SFR_MEM_ADDR(TCNT1L),0
    IO _SFR_MEM_ADDR(OCR1AH),HDRIVE_CL_TWICE>>8
    IO _SFR_MEM_ADDR(OCR1AL),HDRIVE_CL_TWICE
    IO _SFR_MEM_ADDR(TIMSK1),0
    IO _SFR_MEM_ADDR(TCCR0A),(1<<COM0A0)|(1<<WGM01)
    IO _SFR_MEM_ADDR(OCR0A),0
    IO _SFR_MEM_ADDR(TCCR0B),(1<<CS00)
    IO _SFR_MEM_ADDR(TCCR2A),(1<<COM2A1)|(1<<WGM21)|(1<<WGM20)
    IO _SFR_MEM_ADDR(OCR2A),0
    IO _SFR_MEM_ADDR(TCCR2B),(1<<CS20)
    IO _SFR_MEM_ADDR(DDRB),(1<<SYNC_PIN)|(1<<VIDEOCE_PIN)|(1<<PB3)|(1<<PB7)|(1<<PB5)
    IO _SFR_MEM_ADDR(PORTB),(1<<SYNC_PIN)|(1<<VIDEOCE_PIN)|(1<<PB6)|(1<<PB2)|(1<<PB1)
    IO _SFR_MEM_ADDR(OCR1BL),29
    IO _SFR_MEM_ADDR(OCR1BH),3
sfa_io_end:

.section .text.SetRenderingParameters,"ax",@progbits
.global SetRenderingParameters
SetRenderingParameters:
    sts render_lines_count,r22
    sts first_render_line,r24
    ret

/* Poll the existing video flag with interrupts enabled. Preserve the signed
 * C API: zero/negative counts return immediately. No per-field call frame. */
.section .text.WaitVsync,"ax",@progbits
.global WaitVsync
WaitVsync:
    cp r1,r24
    cpc r1,r25
    brge 3f
1:  lds r18,sync_flags
    sbrs r18,0
    rjmp 1b
    andi r18,lo8(~SYNC_FLAG_VSYNC)
    sts sync_flags,r18
    sbiw r24,1
    brne 1b
3:  ret
