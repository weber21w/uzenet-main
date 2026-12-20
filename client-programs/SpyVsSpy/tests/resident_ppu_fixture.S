/* Verify every physical address of the approved 128 KiB SPI device against
 * a different live source-RAM image. No video or original opcode execution. */
#include <avr/io.h>
.global spy_sd_context,spy_sd_buffer
.set spy_sd_context,0xf00
.set spy_sd_buffer,0x100
.section .bss
.global adapter_status,adapter_bank,adapter_address
adapter_status: .skip 1
adapter_bank: .skip 1
adapter_address: .skip 2
.section .progmem.resident_ppu_fixture,"a",@progbits
.Lfilename: .ascii "FIXTURE UZE"
.section .text.main,"ax",@progbits
.global main,adapter_ready,adapter_internal_ready,adapter_done,adapter_failed
main:
    cli
    ldi r24,lo8(.Lfilename)
    ldi r25,hi8(.Lfilename)
    call spy_storage_start
    tst r24
    breq adapter_ready
    rjmp adapter_failed
adapter_ready:
    clr r16
    clr r22
    clr r23
.Lread:
    mov r24,r16
    call spy_resident_source_read
    tst r25
    brne adapter_failed
    mov r17,r24
    cpi r16,1
    brne .Lexternal
    cpi r23,8
    brsh .Lexternal
    ldi r18,17
    mul r22,r18
    mov r19,r0
    ldi r18,19
    mul r23,r18
    add r19,r0
    subi r19,lo8(-5)
    rjmp .Lcompare
.Lexternal:
    ldi r18,37
    mul r22,r18
    mov r19,r0
    ldi r18,13
    mul r23,r18
    add r19,r0
    ldi r18,73
    mul r16,r18
    add r19,r0
    subi r19,lo8(-11)
.Lcompare:
    clr r1
    cp r17,r19
    brne adapter_failed
    subi r22,255
    sbci r23,255
    brne .Lread
    inc r16
    cpi r16,2
    breq .Lsuccess
adapter_internal_ready:
    rjmp .Lread
.Lsuccess:
    ldi r24,1
    sts adapter_status,r24
adapter_done:
    rjmp adapter_done
adapter_failed:
    clr r1
    ldi r24,255
    sts adapter_status,r24
    sts adapter_bank,r16
    sts adapter_address,r22
    sts adapter_address+1,r23
    rjmp adapter_done
