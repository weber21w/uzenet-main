/* Resident read-only SD and SPI-RAM setup. AVR assembly, no Bootlib/flash writes.
 * Uzebox SD CS=PD6, RAM CS=PA4, SCK=PB7, MOSI=PB5, MISO=PB6.
 * SD protocol reference: https://elm-chan.org/docs/mmc/mmc_e.html
 * Transfer-count timeouts operate without interrupts/wall-clock timers. */
#include <avr/io.h>
#include "storage_config.h"
#define CTX SPY_SD_CONTEXT
#define SDCS _SFR_IO_ADDR(PORTD),PD6
#define RAMCS _SFR_IO_ADDR(PORTA),PA4
.macro ENTER
    push r16
    push r17
    push r28
    push r29
.endm
.macro LEAVE
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.endm
/* r24 out -> in. Clobbers r18/r19/r25, flags. Sticky SPI timeout. */
.section .text.spy_spi_xfer,"ax",@progbits
.global spy_spi_xfer
spy_spi_xfer:
    lds r25,CTX+SD_IO_ERROR
    tst r25
    brne .Lspi_failed
    in r25,_SFR_IO_ADDR(SPSR)
    in r25,_SFR_IO_ADDR(SPDR)   /* clear SPIF left by timed RAM primitives */
    out _SFR_IO_ADDR(SPDR),r24
    clr r18
    clr r19
.Lspi_wait:
    in r25,_SFR_IO_ADDR(SPSR)
    sbrc r25,SPIF
    rjmp .Lspi_received
    subi r18,1
    sbci r19,0
    brne .Lspi_wait
    ldi r25,1
    sts CTX+SD_IO_ERROR,r25
.Lspi_failed:
    ldi r24,255
    ret
.Lspi_received:
    in r24,_SFR_IO_ADDR(SPDR)
    ret
.section .text.spy_spi_ff,"ax",@progbits
.global spy_spi_ff
spy_spi_ff:
    ldi r24,255
    jmp spy_spi_xfer
.section .text.spy_sd_deselect,"ax",@progbits
.global spy_sd_deselect
spy_sd_deselect:
    sbi SDCS
    jmp spy_spi_ff              /* force DO high-impedance before RAM */
/* r24 command, r23:r20 LE argument, returns R1. SD remains selected.
 * Args/r16/r17 preserved; X,r18/r19/r24/r25/flags clobbered. */
.section .text.spy_sd_command,"ax",@progbits
.global spy_sd_command
spy_sd_command:
    push r16
    push r17
    mov r17,r24
    ldi r16,1
    cpi r24,0
    brne .Lnot_cmd0
    ldi r16,0x95
.Lnot_cmd0:
    cpi r24,8
    brne .Lcmd_crc_ready
    ldi r16,0x87
.Lcmd_crc_ready:
    sbi RAMCS
    call spy_sd_deselect
    cbi SDCS
    ldi r26,255
    ldi r27,255
.Lcmd_ready:
    call spy_spi_ff
    cpi r24,255
    breq .Lcmd_send
    sbiw r26,1
    brne .Lcmd_ready
    ldi r24,255                 /* busy byte is not a command response */
    rjmp .Lcmd_return
.Lcmd_send:
    mov r24,r17
    ori r24,0x40
    call spy_spi_xfer
    mov r24,r23
    call spy_spi_xfer
    mov r24,r22
    call spy_spi_xfer
    mov r24,r21
    call spy_spi_xfer
    mov r24,r20
    call spy_spi_xfer
    mov r24,r16
    call spy_spi_xfer
    ldi r17,16
.Lcmd_response:
    call spy_spi_ff
    sbrs r24,7
    rjmp .Lcmd_return
    dec r17
    brne .Lcmd_response
.Lcmd_return:
    pop r17
    pop r16
    ret
/* Returns 0 success, 1 timeout/I/O, 2 unsupported response.
 * SDv2: CMD8/HCS/CCS. SDv1/MMC: ACMD41, then CMD1 only if rejected.
 * SCK F_CPU/128 (~224 kHz) during init, F_CPU/2 (~14 MHz) afterward. */
.section .text.spy_sd_init,"ax",@progbits
.global spy_sd_init
spy_sd_init:
    ENTER
    sts CTX+SD_IO_ERROR,r1
    sts CTX+SD_BLOCK_ADDRESSING,r1
    sts CTX+SD_INITIALIZED,r1
    sbi SDCS
    sbi _SFR_IO_ADDR(DDRD),PD6
    sbi RAMCS
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(DDRB),PB7
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB4
    cbi _SFR_IO_ADDR(DDRB),PB6
    sbi _SFR_IO_ADDR(PORTB),PB4
    sbi _SFR_IO_ADDR(PORTB),PB5
    sbi _SFR_IO_ADDR(PORTB),PB6
    cbi _SFR_IO_ADDR(PORTB),PB7
    ldi r24,(1<<SPE)|(1<<MSTR)|(1<<SPR1)|(1<<SPR0)
    out _SFR_IO_ADDR(SPCR),r24
    out _SFR_IO_ADDR(SPSR),r1
    ldi r28,lo8(14318)
    ldi r29,hi8(14318)           /* >=2 ms CS-high power-up interval */
.Lpower_delay:
    sbiw r28,1
    brne .Lpower_delay
    in r18,_SFR_IO_ADDR(SPSR)
    in r18,_SFR_IO_ADDR(SPDR)    /* clear any inherited SPIF after settling */
    ldi r16,10
.Linit_clocks:
    call spy_spi_ff
    dec r16
    brne .Linit_clocks
    ldi r28,128
    clr r29
.Lreset_card:
    clr r20
    clr r21
    clr r22
    clr r23
    clr r24
    call spy_sd_command
    cpi r24,1
    breq .Lcard_idle
    sbiw r28,1
    brne .Lreset_card
    rjmp .Linit_io_error
.Lcard_idle:
    ldi r20,0xaa
    ldi r21,1
    ldi r24,8
    call spy_sd_command
    clr r16
    cpi r24,5
    breq .Linit_poll_setup
    cpi r24,1
    breq .Lread_r7
    rjmp .Linit_bad_response
.Lread_r7:
    call spy_spi_ff
    call spy_spi_ff
    call spy_spi_ff
    cpi r24,1
    breq .Lr7_voltage_ok
    rjmp .Linit_bad_response
.Lr7_voltage_ok:
    call spy_spi_ff
    cpi r24,0xaa
    breq .Lr7_ok
    rjmp .Linit_bad_response
.Lr7_ok:
    ldi r16,1
.Linit_poll_setup:
    ldi r17,41
    ldi r28,lo8(4096)
    ldi r29,hi8(4096)
.Linit_poll:
    clr r20
    clr r21
    clr r22
    clr r23
    cpi r17,1
    breq .Linit_send_condition
    ldi r24,55
    call spy_sd_command
    cpi r24,2
    brlo .Linit_app_ok
    rjmp .Linit_legacy_fallback
.Linit_app_ok:
    tst r16
    breq .Linit_send_condition
    ldi r23,0x40
.Linit_send_condition:
    mov r24,r17
    call spy_sd_command
    tst r24
    breq .Lcard_ready
    cpi r24,1
    breq .Linit_again
.Linit_legacy_fallback:
    tst r16
    breq .Luse_cmd1
    rjmp .Linit_bad_response
.Luse_cmd1:
    ldi r17,1
.Linit_again:
    sbiw r28,1
    brne .Linit_poll
    rjmp .Linit_io_error
.Lcard_ready:
    tst r16
    breq .Lset_block_length
    clr r20
    clr r21
    clr r22
    clr r23
    ldi r24,58
    call spy_sd_command
    tst r24
    breq .Lread_ocr
    rjmp .Linit_bad_response
.Lread_ocr:
    call spy_spi_ff
    sbrs r24,7
    rjmp .Linit_bad_response
    andi r24,0x40
    breq .Locr_sc
    ldi r24,1
.Locr_sc:
    sts CTX+SD_BLOCK_ADDRESSING,r24
    call spy_spi_ff
    call spy_spi_ff
    call spy_spi_ff
    lds r24,CTX+SD_BLOCK_ADDRESSING
    tst r24
    brne .Linit_success
.Lset_block_length:
    clr r20
    ldi r21,2
    clr r22
    clr r23
    ldi r24,16
    call spy_sd_command
    tst r24
    brne .Linit_bad_response
.Linit_success:
    call spy_sd_deselect
    lds r24,CTX+SD_IO_ERROR
    tst r24
    brne .Linit_io_error
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    ldi r24,1
    sts CTX+SD_INITIALIZED,r24
    clr r16
    rjmp .Linit_return
.Linit_bad_response:
    ldi r16,2
    rjmp .Linit_fail_release
.Linit_io_error:
    ldi r16,1
.Linit_fail_release:
    call spy_sd_deselect
.Linit_return:
    mov r24,r16
    LEAVE
/* r23:r20 LBA, r25:r24 destination of 512 bytes. Returns 0/1.
 * r16/r17/Y preserved. Other call-clobbered regs/args may change. */
.section .text.spy_sd_read_sector,"ax",@progbits
.global spy_sd_read_sector
spy_sd_read_sector:
    ENTER
    movw r28,r24
    lds r24,CTX+SD_INITIALIZED
    tst r24
    brne .Lsector_initialized
    rjmp .Lsector_error
.Lsector_initialized:
    lds r24,CTX+SD_BLOCK_ADDRESSING
    tst r24
    brne .Lsector_address_ready
    ldi r16,9
.Lsector_byte_address:
    lsl r20
    rol r21
    rol r22
    rol r23
    brcc .Lsector_no_overflow
    rjmp .Lsector_error
.Lsector_no_overflow:
    dec r16
    brne .Lsector_byte_address
.Lsector_address_ready:
    ldi r24,17
    call spy_sd_command
    tst r24
    breq .Lsector_token_setup
    rjmp .Lsector_error
.Lsector_token_setup:
    ldi r16,255
    ldi r17,255
    ldi r22,3
.Lsector_token:
    call spy_spi_ff
    cpi r24,0xfe
    breq .Lsector_data
    cpi r24,255
    brne .Lsector_error
    subi r16,1
    sbci r17,0
    sbci r22,0
    brne .Lsector_token
    rjmp .Lsector_error
.Lsector_data:
    clr r16
    ldi r17,2
.Lsector_byte:
    call spy_spi_ff
    st Y+,r24
    subi r16,1
    sbci r17,0
    brne .Lsector_byte
    call spy_spi_ff
    call spy_spi_ff
    clr r16
    rjmp .Lsector_release
.Lsector_error:
    ldi r16,1
.Lsector_release:
    call spy_sd_deselect
    lds r24,CTX+SD_IO_ERROR
    tst r24
    breq .Lsector_return
    ldi r16,1
.Lsector_return:
    mov r24,r16
    LEAVE
/* Force sequential mode before the common kernel RAM primitives. Returns
 * detected 64 KiB units (>=2), or zero on mode/probe failure. */
.section .text.spy_ram_init,"ax",@progbits
.global spy_ram_init
spy_ram_init:
    sbi SDCS
    cbi RAMCS
    ldi r24,1
    call spy_spi_xfer
    ldi r24,0x40
    call spy_spi_xfer
    sbi RAMCS
    cbi RAMCS
    ldi r24,5
    call spy_spi_xfer
    call spy_spi_ff
    sbi RAMCS
    cpi r24,0x40
    brne .Lram_init_failed
    jmp SpiRamInitGetSize
.Lram_init_failed:
    clr r24
    clr r25
    ret
