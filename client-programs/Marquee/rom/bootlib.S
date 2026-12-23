/*
 * bootlib.S - the resident Bootloader 5.0.06+ SD/FAT entry points Marquee
 * uses to read the data packrom appended to MARQUEE.UZE. Adapted from
 * MegaBomber's kernel/bootlib_min.s: SD calls run at the SD-safe SPI rate and
 * return at full speed for the SPI RAM.
 */
#include <avr/io.h>

.equ BL_Signature,            0xF002
.equ BL_FAT_Init,             0xF01C
.equ BL_FAT_Read_Sector,      0xF020
.equ BL_FAT_Next_Sector,      0xF024
.equ BL_FAT_Select_Root,      0xF028
.equ BL_FAT_Select_Cluster,   0xF02A
.equ BL_FAT_Get_File_Cluster, 0xF02C
.equ BL_SD_Release,           0xF010
.equ BL_SD_Command,           0xF00E
.equ BL_SD_Read_Sector_Rt,    0xF016

.section .text.bootlib,"ax",@progbits

spi_sd:
    ldi r30, (1 << MSTR) | (1 << SPE) | (1 << SPR0)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

spi_max:
    ldi r30, (1 << MSTR) | (1 << SPE)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

/* uint8_t bl_present(void): 1 if a Bootloader 5.0.06+ is resident */
.global bl_present
bl_present:
    ldi r30, lo8(BL_Signature)
    ldi r31, hi8(BL_Signature)
    lpm r24, Z+
    cpi r24, 0xB0
    brne 9f
    lpm r24, Z+
    cpi r24, 0x07
    brne 9f
    lpm r24, Z+
    cpi r24, 0x10
    brne 9f
    lpm r24, Z+
    cpi r24, 0xAD
    brne 9f
    lpm r24, Z+
    cpi r24, 0x50
    brcs 9f
    brne 8f
    lpm r24, Z+
    cpi r24, 0x06
    brcs 9f
8:  ldi r24, 1
    clr r25
    ret
9:  clr r24
    clr r25
    ret

.global bl_sd_command          /* uint8_t (uint8_t cmd, uint32_t arg) */
bl_sd_command:
    jmp BL_SD_Command

.global bl_sd_read_abs         /* uint8_t (sdc_t *s, uint32_t sector) */
bl_sd_read_abs:
    call spi_sd
    call BL_SD_Read_Sector_Rt
    jmp spi_max

.global bl_fat_init
bl_fat_init:
    call BL_FAT_Init
    jmp spi_max

.global bl_read_sector
bl_read_sector:
    call spi_sd
    call BL_FAT_Read_Sector
    jmp spi_max

.global bl_next_sector
bl_next_sector:
    call spi_sd
    call BL_FAT_Next_Sector
    jmp spi_max

.global bl_select_root
bl_select_root:
    jmp BL_FAT_Select_Root

.global bl_select_cluster
bl_select_cluster:
    jmp BL_FAT_Select_Cluster

.global bl_get_file_cluster
bl_get_file_cluster:
    jmp BL_FAT_Get_File_Cluster

.global bl_sd_release
bl_sd_release:
    jmp BL_SD_Release
