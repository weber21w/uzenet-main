/* Resident SD/SPI fixture: no kernel C, raster, bootloader or flash writes. */
#include <avr/io.h>
.section .bss
.global spy_sd_buffer,spy_sd_context,storage_status,storage_stage,storage_ram_size
spy_sd_buffer: .skip 512
spy_sd_context: .skip 96
storage_status: .skip 1
storage_stage: .skip 1
storage_ram_size: .skip 1
.global storage_sd_sector
storage_sd_sector: .skip 4
.section .progmem.storage_fixture,"a",@progbits
storage_filename: .ascii "FIXTURE UZE"
.section .text.main,"ax",@progbits
.global main,storage_done,storage_initialized,storage_ram_ready,storage_sector_ready,storage_read_again
main:
    cli
    call spy_sd_init
    tst r24
    brne .Lstorage_fail
    ldi r18,1
    sts storage_stage,r18
storage_initialized:
    call spy_ram_init
    sts storage_ram_size,r24
    cpi r24,2
    brlo .Lstorage_fail
    ldi r18,2
    sts storage_stage,r18
storage_ram_ready:
    call spy_fat_mount
    tst r24
    brne .Lstorage_fail
    ldi r18,3
    sts storage_stage,r18
    ldi r24,lo8(storage_filename)
    ldi r25,hi8(storage_filename)
    call spy_fat_open
    tst r24
    brne .Lstorage_fail
    ldi r18,4
    sts storage_stage,r18
    call spy_storage_cache
    tst r24
    brne .Lstorage_fail
    ldi r18,5
    sts storage_stage,r18
    rjmp storage_sector_ready
storage_read_again:
    lds r20,storage_sd_sector
    lds r21,storage_sd_sector+1
    lds r22,storage_sd_sector+2
    lds r23,storage_sd_sector+3
    ldi r24,lo8(spy_sd_buffer)
    ldi r25,hi8(spy_sd_buffer)
    call spy_sd_read_sector
    tst r24
    brne .Lstorage_fail
storage_sector_ready:
    ldi r18,1
    sts storage_status,r18
storage_done:
    rjmp storage_done
.Lstorage_fail:
    sts storage_status,r24
    ldi r18,255
    sts storage_stage,r18
    rjmp storage_done
