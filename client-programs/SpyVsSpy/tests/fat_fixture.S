/* Actual resident FAT parser with only the sector device replaced by a
 * debugger-serviced mailbox. The host supplies disk blocks, never FAT state. */
#include <avr/io.h>
.section .bss
.global spy_sd_buffer,spy_sd_context,fat_status,fat_stage,fat_count
.global fat_io_lba,fat_io_dest,fat_io_status
spy_sd_buffer: .skip 512
spy_sd_context: .skip 96
fat_status: .skip 1
fat_stage: .skip 1
fat_count: .skip 2
fat_io_lba: .skip 4
fat_io_dest: .skip 2
fat_io_status: .skip 1
.section .progmem.fat_fixture,"a",@progbits
fat_filename: .ascii "SPYVSSPYUZE"
.section .text.main,"ax",@progbits
.global main,fat_done,fat_data_yield
main:
    cli
    ldi r18,1
    sts fat_stage,r18
    call spy_fat_mount
    tst r24
    brne .Lfat_done
    ldi r18,2
    sts fat_stage,r18
    ldi r24,lo8(fat_filename)
    ldi r25,hi8(fat_filename)
    call spy_fat_open
    tst r24
    brne .Lfat_done
    ldi r18,3
    sts fat_stage,r18
.Lfat_read:
    call spy_fat_read_current
    tst r24
    brne .Lfat_done
fat_data_yield:
    nop
    lds r24,fat_count
    lds r25,fat_count+1
    sbiw r24,1
    sts fat_count,r24
    sts fat_count+1,r25
    breq .Lfat_done
    call spy_fat_advance
    tst r24
    brne .Lfat_done
    rjmp .Lfat_read
.Lfat_done:
    sts fat_status,r24
fat_done:
    rjmp fat_done
.section .text.spy_sd_read_sector,"ax",@progbits
.global spy_sd_read_sector,fat_io_yield
spy_sd_read_sector:
    sts fat_io_lba,r20
    sts fat_io_lba+1,r21
    sts fat_io_lba+2,r22
    sts fat_io_lba+3,r23
    sts fat_io_dest,r24
    sts fat_io_dest+1,r25
fat_io_yield:
    nop
    lds r24,fat_io_status
    ret
