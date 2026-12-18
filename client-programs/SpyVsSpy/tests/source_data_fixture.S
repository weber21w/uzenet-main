/* Exercise every source data address and all RAM mirrors on AVR. The flash
 * PRG copy is an independent expected-byte table for this fixture only. */
#include <avr/io.h>
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.section .bss
.global data_status,data_reason,data_address
data_status: .skip 1
data_reason: .skip 1
data_address: .skip 2
.section .progmem.source_data_fixture,"a",@progbits
data_filename: .ascii "FIXTURE UZE"
data_reference_prg: .incbin "../data/source/prg.bin"
.section .text.main,"ax",@progbits
.global main,data_ready,data_done
main:
    cli
    ldi r24,lo8(data_filename)
    ldi r25,hi8(data_filename)
    call spy_storage_start
    tst r24
    breq data_ready
    ldi r18,1
    rjmp .Lfail
data_ready:
    /* Host supplies the canonical input state here. */
    call spy_state_load
    ldi r24,lo8(spy_oam)
    mov r14,r24
    ldi r24,hi8(spy_oam)
    mov r15,r24
    clr r22
    clr r23
.Lram:
    call spy_data_read
    tst r25
    brne .Lram_read_bad
    mov r18,r22
    ldi r19,37
    mul r18,r19
    mov r18,r0
    clr r1
    subi r18,lo8(-11)
    cp r24,r18
    brne .Lram_read_bad
    subi r22,255
    sbci r23,255
    cpi r23,0x20
    brne .Lram
    rjmp .Lio
.Lram_read_bad:
    ldi r18,2
    rjmp .Lfail
.Lio:
    call spy_data_read
    cpi r25,1
    brne .Lio_bad
    ldi r20,0xa5
    call spy_data_write
    cpi r25,1
    brne .Lio_bad
    subi r22,255
    sbci r23,255
    cpi r23,0x80
    brne .Lio
    ldi r30,lo8(data_reference_prg)
    ldi r31,hi8(data_reference_prg)
.Lrom:
    ldi r20,0xa5
    call spy_data_write           /* NROM ROM writes must leave assets intact */
    tst r25
    brne .Lrom_bad
    call spy_data_read
    tst r25
    brne .Lrom_bad
    lpm r18,Z+
    cp r24,r18
    brne .Lrom_bad
    subi r22,255
    sbci r23,255
    brne .Lrom
    /* Then exercise coherent writes/reads through every RAM mirror. */
.Lram_write:
    ldi r18,17
    mul r22,r18
    mov r20,r0
    ldi r18,13
    mul r23,r18
    add r20,r0
    clr r1
    subi r20,lo8(-99)
    call spy_data_write
    tst r25
    brne .Lram_write_bad
    call spy_data_read
    tst r25
    brne .Lram_write_bad
    cp r24,r20
    brne .Lram_write_bad
    subi r22,255
    sbci r23,255
    cpi r23,0x20
    brne .Lram_write
    call spy_state_commit
    ldi r18,1
    sts data_status,r18
data_done:
    rjmp data_done
.Lio_bad:
    ldi r18,3
    rjmp .Lfail
.Lrom_bad:
    ldi r18,4
    rjmp .Lfail
.Lram_write_bad:
    ldi r18,5
.Lfail:
    sts data_reason,r18
    sts data_address,r22
    sts data_address+1,r23
    ldi r18,255
    sts data_status,r18
    rjmp data_done
