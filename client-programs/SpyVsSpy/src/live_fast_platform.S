/* AVR-only Uzebox startup/controller/frame helpers.
 * Register setup and SNES protocol based on Uzebox kernel uzeboxCore.c,
 * Copyright (C) 2008-2009 Alec Bourque, GPL-3.0-or-later.
 * No Bootlib entry points or runtime flash operations are used.
 */
#include <avr/io.h>
#include <defines.h>

.macro IO_PAIR reg,value
    .byte _SFR_MEM_ADDR(\reg),\value
.endm
.section .progmem.spy_io,"a",@progbits
spy_io_table:
    IO_PAIR TCCR1B,0
    IO_PAIR TCCR0B,0
    IO_PAIR SPL,0xff
    IO_PAIR SPH,0x10
    IO_PAIR DDRC,0xff
    IO_PAIR DDRD,(1<<PD7)|(1<<PD6)|(1<<PD4)|(1<<PD1)
    IO_PAIR PORTD,(1<<PD6)|(1<<PD4)|(1<<PD5)|(1<<PD3)|(1<<PD2)|(1<<PD0)
    IO_PAIR DDRA,0x0c
    IO_PAIR PORTA,0xfb
    IO_PAIR TCNT1H,0
    IO_PAIR TCNT1L,0
    IO_PAIR OCR1AH,(HDRIVE_CL_TWICE>>8)
    IO_PAIR OCR1AL,(HDRIVE_CL_TWICE&255)
    IO_PAIR TCCR1B,(1<<WGM12)|(1<<CS10)
    IO_PAIR TIMSK1,(1<<OCIE1A)
    IO_PAIR TCCR0A,(1<<COM0A0)|(1<<WGM01)
    IO_PAIR OCR0A,0
    IO_PAIR TCCR0B,(1<<CS00)
    IO_PAIR TCCR2A,(1<<COM2A1)|(1<<WGM21)|(1<<WGM20)
    IO_PAIR OCR2A,0
    IO_PAIR TCCR2B,(1<<CS20)
    IO_PAIR DDRB,(1<<SYNC_PIN)|(1<<VIDEOCE_PIN)|(1<<PB3)|(1<<PB7)|(1<<PB5)
    IO_PAIR PORTB,(1<<SYNC_PIN)|(1<<VIDEOCE_PIN)|(1<<PB6)|(1<<PB2)|(1<<PB1)
    IO_PAIR OCR1BL,0x1d
    IO_PAIR OCR1BH,0x03
spy_io_table_end:

.section .init7,"ax",@progbits
    cli
    sts _SFR_MEM_ADDR(MCUSR),r1
    wdr
    ldi r24,(1<<WDCE)|(1<<WDE)
    sts _SFR_MEM_ADDR(WDTCSR),r24
    sts _SFR_MEM_ADDR(WDTCSR),r1

.section .init8,"ax",@progbits
    ldi r30,lo8(spy_io_table)
    ldi r31,hi8(spy_io_table)
    ldi r18,(spy_io_table_end-spy_io_table)/2
    clr r27
.Linit_io:
    lpm r26,Z+
    lpm r19,Z+
    st X,r19
    dec r18
    brne .Linit_io
    sts sync_phase,r1
    sts sync_flags,r1
    ldi r18,SYNC_PRE_EQ_PULSES+SYNC_EQ_PULSES+SYNC_POST_EQ_PULSES
    sts sync_pulse,r18
    ldi r18,FRAME_LINES
    sts render_lines_count,r18
    ldi r18,FIRST_RENDER_LINE
    sts first_render_line,r18
    ldi r18,1
    sts sound_enabled,r18
    call InitializeVideoMode
    sei

.section .text.ReadControllers,"ax",@progbits
.global ReadControllers
ReadControllers:
    clr r24
    clr r25
    clr r22
    clr r23
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
    .rept 4
    lpm
    .endr
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_LATCH_PIN
    ldi r18,16
.Lpad_bit:
    lsr r25
    ror r24
    lsr r23
    ror r22
    .rept 4
    lpm
    .endr
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
    in r19,_SFR_IO_ADDR(JOYPAD_IN_PORT)
    sbrs r19,JOYPAD_DATA1_PIN
    ori r25,128
    sbrs r19,JOYPAD_DATA2_PIN
    ori r23,128
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT),JOYPAD_CLOCK_PIN
    .rept 4
    lpm
    .endr
    dec r18
    brne .Lpad_bit
    sts joypad1_status_lo,r24
    sts joypad1_status_lo+1,r25
    sts joypad2_status_lo,r22
    sts joypad2_status_lo+1,r23
    ret

.section .text.WaitVsync,"ax",@progbits
.global WaitVsync
WaitVsync:
    mov r18,r24
    or r18,r25
    breq .Lwait_done
.Lwait_flag:
    lds r18,sync_flags
    sbrs r18,0                  /* SYNC_FLAG_VSYNC */
    rjmp .Lwait_flag
    andi r18,~SYNC_FLAG_VSYNC
    sts sync_flags,r18
    sbiw r24,1
    brne .Lwait_flag
.Lwait_done:
    ret
