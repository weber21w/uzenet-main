/*
 * bootstream.s - tiny Bootloader5-only partial-sector front end
 *
 * MegaLemmings needs one read-only file, MEGALEMM.UZE.  Bootloader5 performs
 * SD/FAT initialization and the one-time root lookup using displayBuffer as
 * its temporary 512-byte sector buffer.  After that, DataFile uses only this
 * CMD17 partial reader and its own tiny FAT16/FAT32 cluster walker, avoiding
 * Petit FatFs/diskio and avoiding a permanent 512-byte AVR buffer.
 */
#include <avr/io.h>

.equ BL_Signature,            0xF002
.equ BL_FAT_Init,             0xF01C
.equ BL_FAT_Read_Sector,      0xF020
.equ BL_FAT_Next_Sector,      0xF024
.equ BL_FAT_Select_Root,      0xF028
.equ BL_FAT_Get_File_Cluster, 0xF02C
.equ BL_SD_Wait_FF,           0xF00C
.equ BL_SD_Command,           0xF00E
.equ BL_SD_Release,           0xF010

.equ ML_BOOT_ERR_REQUIRED,    0x80

/* Signature B0 07 10 AD, version >= 5.0.06. */
.section .text.mlboot_hasloader,"ax",@progbits
.type mlboot_hasloader,@function
mlboot_hasloader:
    push  r24
    push  r30
    push  r31
    ldi   r30,lo8(BL_Signature)
    ldi   r31,hi8(BL_Signature)
    lpm   r24,Z+
    cpi   r24,0xB0
    brne  .Lbh_no
    lpm   r24,Z+
    cpi   r24,0x07
    brne  .Lbh_no
    lpm   r24,Z+
    cpi   r24,0x10
    brne  .Lbh_no
    lpm   r24,Z+
    cpi   r24,0xAD
    brne  .Lbh_no
    lpm   r24,Z+
    cpi   r24,0x50
    brcs  .Lbh_no
    brne  .Lbh_yes
    lpm   r24,Z
    cpi   r24,0x06
    brcs  .Lbh_no
.Lbh_yes:
    sec
    rjmp  .Lbh_done
.Lbh_no:
    clc
.Lbh_done:
    pop   r31
    pop   r30
    pop   r24
    ret
.size mlboot_hasloader,.-mlboot_hasloader

.section .text.mlboot_spi_sd,"ax",@progbits
.type mlboot_spi_sd,@function
mlboot_spi_sd:
    /* Timed SPI-RAM routines do not read SPSR, so SPIF can still describe
     * their last completed byte. Writing SPSR or SPDR alone does not clear
     * it. Retire that completion before Bootloader5 starts polling SD bytes.
     * The caller owns the bus and has already finished the RAM transfer. */
    in    r0,_SFR_IO_ADDR(SPSR)
    in    r0,_SFR_IO_ADDR(SPDR)
    ldi   r30,(1 << MSTR) | (1 << SPE) | (1 << SPR0)
    out   _SFR_IO_ADDR(SPCR),r30
    ldi   r30,(1 << SPI2X)
    out   _SFR_IO_ADDR(SPSR),r30
    ret
.size mlboot_spi_sd,.-mlboot_spi_sd

.section .text.mlboot_spi_max,"ax",@progbits
.type mlboot_spi_max,@function
mlboot_spi_max:
    ldi   r30,(1 << MSTR) | (1 << SPE)
    out   _SFR_IO_ADDR(SPCR),r30
    ldi   r30,(1 << SPI2X)
    out   _SFR_IO_ADDR(SPSR),r30
    ret
.size mlboot_spi_max,.-mlboot_spi_max

/* uint8_t MlBoot_Init(MlBootFs *fs) */
.section .text.MlBoot_Init,"ax",@progbits
.global MlBoot_Init
.type MlBoot_Init,@function
MlBoot_Init:
    call  mlboot_hasloader
    brcc  .Lbi_required
    call  mlboot_spi_sd
    call  BL_FAT_Init
    push  r24
    call  mlboot_spi_max
    pop   r24
    clr   r25
    ret
.Lbi_required:
    ldi   r24,ML_BOOT_ERR_REQUIRED
    clr   r25
    ret
.size MlBoot_Init,.-MlBoot_Init

/* Read the current Bootloader5 directory sector and restore fast SPI. */
.section .text.mlboot_dir_read,"ax",@progbits
.type mlboot_dir_read,@function
mlboot_dir_read:
    call  mlboot_spi_sd
    call  BL_FAT_Read_Sector
    push  r24
    call  mlboot_spi_max
    pop   r24
    ret
.size mlboot_dir_read,.-mlboot_dir_read

.section .text.mlboot_dir_next,"ax",@progbits
.type mlboot_dir_next,@function
mlboot_dir_next:
    call  mlboot_spi_sd
    call  BL_FAT_Next_Sector
    push  r24
    call  mlboot_spi_max
    pop   r24
    ret
.size mlboot_dir_next,.-mlboot_dir_next

/* uint32_t MlBoot_FindMega(MlBootFs *fs)
 * Find the exact FAT 8.3 name "MEGALEMMUZE" in the root. */
.section .text.MlBoot_FindMega,"ax",@progbits
.global MlBoot_FindMega
.type MlBoot_FindMega,@function
MlBoot_FindMega:
    push  r10
    push  r11
    movw  r10,r24
    call  BL_FAT_Select_Root
.Lbf_sector:
    movw  r24,r10
    call  mlboot_dir_read
    tst   r24
    brne  .Lbf_zero
    movw  r30,r10
    ldd   r0,Z+1
    ldd   r31,Z+2
    mov   r30,r0                 /* Z = 512-byte sector buffer */
    ldi   r18,16
.Lbf_entry:
    ld    r24,Z
    tst   r24
    breq  .Lbf_zero              /* FAT end-of-directory */
    cpi   r24,0x4D
    brne  .Lbf_advance
    ldd   r24,Z+1
    cpi   r24,0x45
    brne  .Lbf_advance
    ldd   r24,Z+2
    cpi   r24,0x47
    brne  .Lbf_advance
    ldd   r24,Z+3
    cpi   r24,0x41
    brne  .Lbf_advance
    ldd   r24,Z+4
    cpi   r24,0x4C
    brne  .Lbf_advance
    ldd   r24,Z+5
    cpi   r24,0x45
    brne  .Lbf_advance
    ldd   r24,Z+6
    cpi   r24,0x4D
    brne  .Lbf_advance
    ldd   r24,Z+7
    cpi   r24,0x4D
    brne  .Lbf_advance
    ldd   r24,Z+8
    cpi   r24,0x55
    brne  .Lbf_advance
    ldd   r24,Z+9
    cpi   r24,0x5A
    brne  .Lbf_advance
    ldd   r24,Z+10
    cpi   r24,0x45
    brne  .Lbf_advance

    movw  r22,r30                /* directory descriptor */
    movw  r24,r10
    call  BL_FAT_Get_File_Cluster
    rjmp  .Lbf_return

.Lbf_advance:
    adiw  r30,32
    dec   r18
    brne  .Lbf_entry
    movw  r24,r10
    call  mlboot_dir_next
    tst   r24
    brne  .Lbf_zero
    rjmp  .Lbf_sector

.Lbf_zero:
    clr   r22
    clr   r23
    clr   r24
    clr   r25
.Lbf_return:
    pop   r11
    pop   r10
    ret
.size MlBoot_FindMega,.-MlBoot_FindMega

/* Receive one byte while CS is already asserted. r26 must contain 0xff. */
.section .text.mlboot_rx,"ax",@progbits
.type mlboot_rx,@function
mlboot_rx:
    /* Arm clearing of any previous completion on the following SPDR write.
     * Otherwise a stale SPIF can make this wait accept an unfinished byte. */
    in    r0,_SFR_IO_ADDR(SPSR)
    out   _SFR_IO_ADDR(SPDR),r26
.Lbrx_wait:
    in    r0,_SFR_IO_ADDR(SPSR)
    sbrs  r0,SPIF
    rjmp  .Lbrx_wait
    in    r24,_SFR_IO_ADDR(SPDR)
    ret
.size mlboot_rx,.-mlboot_rx

/* uint8_t MlBoot_ReadPart(const MlBootFs *fs, uint32_t sector,
 *                         uint16_t offset, void *dst, uint16_t bytes)
 * Returns 1 on success, 0 on failure (ordinary C boolean semantics).
 * ABI: fs=r25:r24, sector=r23:r20, offset=r19:r18, dst=r17:r16,
 *      bytes=r15:r14.  Caller guarantees offset+bytes <= 512 and bytes > 0. */
.section .text.MlBoot_ReadPart,"ax",@progbits
.global MlBoot_ReadPart
.type MlBoot_ReadPart,@function
MlBoot_ReadPart:
    push  r7
    push  r8
    push  r9
    push  r10
    push  r11
    push  r12
    push  r13
    movw  r12,r18                /* offset survives bootloader calls */

    movw  r30,r24
    ld    r25,Z                  /* flags */
    sbrc  r25,1                  /* SDHC: sector address as-is */
    rjmp  .Lbr_addr_ready
    /* SDSC: 512-byte sector -> byte address (<< 9). */
    mov   r23,r22
    mov   r22,r21
    mov   r21,r20
    clr   r20
    lsl   r21
    rol   r22
    rol   r23
.Lbr_addr_ready:
    /* Preserve the card address across Bootloader5 calls.  The resident sector
     * reader retries transient command/data-token faults; match that robustness
     * here because selector construction performs many partial-sector reads. */
    mov   r8,r20
    mov   r9,r21
    mov   r10,r22
    mov   r11,r23
    ldi   r24,3                  /* at most three complete CMD17 attempts */
    mov   r7,r24
.Lbr_retry:
    mov   r20,r8
    mov   r21,r9
    mov   r22,r10
    mov   r23,r11
    call  mlboot_spi_sd
    ldi   r24,17                 /* CMD17 READ_SINGLE_BLOCK */
    call  BL_SD_Command
    tst   r24
    brne  .Lbr_retry_fail
    call  BL_SD_Wait_FF
    cpi   r24,0xFE
    breq  .Lbr_token_ok
.Lbr_retry_fail:
    call  BL_SD_Release
    dec   r7
    brne  .Lbr_retry
    rjmp  .Lbr_fail_released
.Lbr_token_ok:
    /* Keep the complete CMD17 transaction at Bootloader5's proven SD clock.
     * Pass 76-78 switched the payload to F_CPU/2 after the token; that was
     * emulator-friendly but unnecessarily aggressive for real Uzebox SD wiring. */

    movw  r18,r12                /* leading byte count */
    ldi   r24,lo8(514)
    ldi   r25,hi8(514)
    movw  r12,r24                /* 512 data + 2 CRC bytes */
    ldi   r26,0xFF
    ldi   r27,1

.Lbr_skip_lead:
    mov   r25,r18
    or    r25,r19
    breq  .Lbr_copy_setup
    rcall mlboot_rx
    subi  r18,1
    sbci  r19,0
    sub   r12,r27
    sbc   r13,r1
    rjmp  .Lbr_skip_lead

.Lbr_copy_setup:
    movw  r22,r14                /* byte count */
    movw  r30,r16                /* destination */
.Lbr_copy:
    mov   r25,r22
    or    r25,r23
    breq  .Lbr_skip_tail
    rcall mlboot_rx
    st    Z+,r24
    subi  r22,1
    sbci  r23,0
    sub   r12,r27
    sbc   r13,r1
    rjmp  .Lbr_copy

.Lbr_skip_tail:
    mov   r25,r12
    or    r25,r13
    breq  .Lbr_ok
    rcall mlboot_rx
    sub   r12,r27
    sbc   r13,r1
    rjmp  .Lbr_skip_tail

.Lbr_ok:
    call  BL_SD_Release
    call  mlboot_spi_max
    ldi   r24,1
    clr   r25
    pop   r13
    pop   r12
    pop   r11
    pop   r10
    pop   r9
    pop   r8
    pop   r7
    ret

.Lbr_fail:
    call  BL_SD_Release
.Lbr_fail_released:
    call  mlboot_spi_max
    clr   r24
    clr   r25
    pop   r13
    pop   r12
    pop   r11
    pop   r10
    pop   r9
    pop   r8
    pop   r7
    ret
.size MlBoot_ReadPart,.-MlBoot_ReadPart
