/* Joust private ATmega644 startup. I/O configuration follows the Uzebox
 * kernel's GPL-3.0-or-later startup (Copyright 2008–2009 Alec Bourque). */
#include <avr/io.h>
#include "defines.h"

#ifndef UZEBOX_STACK_TOP
#define UZEBOX_STACK_TOP RAMEND
#endif
#if TRUE_RANDOM_GEN || MIDI_IN || SNES_MOUSE || SCROLLING || !NO_EEPROM_FORMAT || !NO_CHANNELS
#error Unsupported options for Joust startup
#endif

/* AVR CRT has already initialized r1 and RAM. These sections fall through
 * into .init9; neither receives a return address. */
.section .init7,"ax",@progbits
.global wdt_init
.type wdt_init,@function
wdt_init:
    out _SFR_IO_ADDR(MCUSR),r1
    in r0,_SFR_IO_ADDR(SREG)
    cli
    wdr
    lds r24,_SFR_MEM_ADDR(WDTCSR)
    ori r24,(1<<WDCE)|(1<<WDE)
    sts _SFR_MEM_ADDR(WDTCSR),r24
    sts _SFR_MEM_ADDR(WDTCSR),r1
    out _SFR_IO_ADDR(SREG),r0
.size wdt_init,.-wdt_init

.section .init8,"ax",@progbits
.global Initialize
.type Initialize,@function
Initialize:
    cli
    ldi r24,lo8(.Lio_init)
    ldi r25,hi8(.Lio_init)
.Lwrite_io:
    movw r30,r24
    lpm r18,Z+
    lpm r19,Z
    mov r30,r18
    clr r31
    st Z,r19
    adiw r24,2
    ldi r18,hi8(.Lio_init_end)
    cpi r24,lo8(.Lio_init_end)
    cpc r25,r18
    brne .Lwrite_io

#if UART > 0
    sts uart_rx_tail,r1
    sts uart_rx_head,r1
    sts uart_tx_tail,r1
    sts uart_tx_head,r1
#endif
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

    /* Disable every sprite by setting its X coordinate offscreen. */
    ldi r30,lo8(sprites)
    ldi r31,hi8(sprites)
    ldi r24,SCREEN_TILES_H*TILE_WIDTH
.Ldisable_sprite:
    st Z,r24
    adiw r30,4
    ldi r25,hi8(sprites+MAX_SPRITES*4)
    cpi r30,lo8(sprites+MAX_SPRITES*4)
    cpc r31,r25
    brne .Ldisable_sprite

    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    ldi r18,lo8(vram+VRAM_SIZE)
    ldi r19,hi8(vram+VRAM_SIZE)
    ldi r24,0x85
.Lfill_vram:
    st Z+,r24
    cp r18,r30
    cpc r19,r31
    brne .Lfill_vram
    sts vram_guard,r24
    sei
.size Initialize,.-Initialize

.section .progmem.data.joust_startup_io,"a",@progbits
.macro init_io addr,value
    .byte \addr,\value
.endm
.Lio_init:
    init_io _SFR_MEM_ADDR(TCCR1B),0
    init_io _SFR_MEM_ADDR(TCCR0B),0
    init_io _SFR_MEM_ADDR(SPL),lo8(UZEBOX_STACK_TOP)
    init_io _SFR_MEM_ADDR(SPH),hi8(UZEBOX_STACK_TOP)
    init_io _SFR_MEM_ADDR(DDRC),0xff
    init_io _SFR_MEM_ADDR(DDRD),(1<<PD7)|(1<<PD6)|(1<<PD4)|(1<<PD1)
    init_io _SFR_MEM_ADDR(PORTD),(1<<PD6)|(1<<PD4)|(1<<PD5)|(1<<PD3)|(1<<PD2)|(1<<PD0)
    init_io _SFR_MEM_ADDR(DDRA),0x0c
    init_io _SFR_MEM_ADDR(PORTA),0xfb
    init_io _SFR_MEM_ADDR(TCNT1H),0
    init_io _SFR_MEM_ADDR(TCNT1L),0
    init_io _SFR_MEM_ADDR(OCR1AH),hi8(HDRIVE_CL_TWICE)
    init_io _SFR_MEM_ADDR(OCR1AL),lo8(HDRIVE_CL_TWICE)
    init_io _SFR_MEM_ADDR(TCCR1B),(1<<WGM12)|(1<<CS10)
    init_io _SFR_MEM_ADDR(TIMSK1),(1<<OCIE1A)
    init_io _SFR_MEM_ADDR(TCCR0A),(1<<COM0A0)|(1<<WGM01)
    init_io _SFR_MEM_ADDR(OCR0A),0
    init_io _SFR_MEM_ADDR(TCCR0B),(1<<CS00)
    init_io _SFR_MEM_ADDR(TCCR2A),(1<<COM2A1)|(1<<WGM21)|(1<<WGM20)
    init_io _SFR_MEM_ADDR(OCR2A),0
    init_io _SFR_MEM_ADDR(TCCR2B),(1<<CS20)
    init_io _SFR_MEM_ADDR(DDRB),(1<<SYNC_PIN)|(1<<VIDEOCE_PIN)|(1<<PB3)|(1<<PB7)|(1<<PB5)
    init_io _SFR_MEM_ADDR(PORTB),(1<<SYNC_PIN)|(1<<VIDEOCE_PIN)|(1<<PB6)|(1<<PB2)|(1<<PB1)
    init_io _SFR_MEM_ADDR(OCR1BL),0x1d
    init_io _SFR_MEM_ADDR(OCR1BH),0x03
.Lio_init_end:

#if UART > 0
/* Keep RX tail before kernel alignment, as in the C layout. */
.section .joust_uart_rx_tail,"aw",@nobits
.global uart_rx_tail
.type uart_rx_tail,@object
uart_rx_tail:
    .zero 1
.size uart_rx_tail,.-uart_rx_tail

.comm uart_rx_head,1,1
.comm uart_rx_buf,UART_RX_BUFFER_SIZE,1
.comm uart_tx_head,1,1
.comm uart_tx_tail,1,1
.comm uart_tx_buf,UART_TX_BUFFER_SIZE,1
#endif

.section .text.SetRenderingParameters,"ax",@progbits
.global SetRenderingParameters
.type SetRenderingParameters,@function
SetRenderingParameters:
    sts render_lines_count,r22
    sts first_render_line,r24
    ret
.size SetRenderingParameters,.-SetRenderingParameters

#if UART > 0
.section .text.UartUnreadCount,"ax",@progbits
.global UartUnreadCount
.type UartUnreadCount,@function
UartUnreadCount:
    lds r24,uart_rx_head
    lds r25,uart_rx_tail
    sub r24,r25
    andi r24,UART_RX_BUFFER_SIZE-1
    ret
.size UartUnreadCount,.-UartUnreadCount

.section .text.InitUartRxBuffer,"ax",@progbits
.global InitUartRxBuffer
.type InitUartRxBuffer,@function
InitUartRxBuffer:
    sts uart_rx_tail,r1
    sts uart_rx_head,r1
    ret
.size InitUartRxBuffer,.-InitUartRxBuffer

.section .text.InitUartTxBuffer,"ax",@progbits
.global InitUartTxBuffer
.type InitUartTxBuffer,@function
InitUartTxBuffer:
    sts uart_tx_tail,r1
    sts uart_tx_head,r1
    ret
.size InitUartTxBuffer,.-InitUartTxBuffer
#endif

/* The checked RAM translator must stop on an invalid logical address.
 * Keep the same AVR CRT exit status and interrupt state as libc abort. */
.section .text.abort,"ax",@progbits
.global abort
.type abort,@function
abort:
    ldi r24,1
    clr r25
    cli
    jmp _exit
.size abort,.-abort
