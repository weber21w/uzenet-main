/* Minimal Bootloader 5.0.06+ FAT interface used by the Mode 18 audio loader. */
#include <avr/io.h>

.equ BL_Signature,            0xF002
.equ BL_SD_Command,           0xF00E
.equ BL_SD_Release,           0xF010
.equ BL_SD_Read_Sector_Rt,    0xF016
.equ BL_FAT_Init,             0xF01C
.equ BL_FAT_Read_Sector,      0xF020
.equ BL_FAT_Next_Sector,      0xF024
.equ BL_FAT_Select_Root,      0xF028
.equ BL_FAT_Select_Cluster,   0xF02A
.equ BL_FAT_Get_File_Cluster, 0xF02C

M18_SPI_Set_SD:
    ldi r30, (1 << MSTR) | (1 << SPE) | (1 << SPR0)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

M18_SPI_Set_Max:
    ldi r30, (1 << MSTR) | (1 << SPE)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

.global M18SDCommand
.section .text.M18SDCommand,"ax",@progbits
M18SDCommand:
    jmp BL_SD_Command

.global M18SDRelease
.section .text.M18SDRelease,"ax",@progbits
M18SDRelease:
    jmp BL_SD_Release

.global M18SDReadSector
.section .text.M18SDReadSector,"ax",@progbits
M18SDReadSector:
    call M18_SPI_Set_SD
    call BL_SD_Read_Sector_Rt
    jmp M18_SPI_Set_Max

.global M18FSHasLoader
.section .text.M18FSHasLoader,"ax",@progbits
M18FSHasLoader:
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
8:  ldi r24,1
    clr r25
    ret
9:  clr r24
    clr r25
    ret

.global M18FSInit
.section .text.M18FSInit,"ax",@progbits
M18FSInit:
    call BL_FAT_Init
    jmp M18_SPI_Set_Max

.global M18FSReadSector
.section .text.M18FSReadSector,"ax",@progbits
M18FSReadSector:
    call M18_SPI_Set_SD
    call BL_FAT_Read_Sector
    jmp M18_SPI_Set_Max

.global M18FSNextSector
.section .text.M18FSNextSector,"ax",@progbits
M18FSNextSector:
    call M18_SPI_Set_SD
    call BL_FAT_Next_Sector
    jmp M18_SPI_Set_Max

/* MegaBomber INTRO-style optimistic bulk-copy path.  FAT geometry is already
 * established before these are used, so try resident FAT traversal at the
 * SPI hardware maximum.  The C loader verifies the image and restarts from
 * the beginning through the conservative F_CPU/8 wrappers if this path fails. */
.global M18FSReadSectorFast
.section .text.M18FSReadSectorFast,"ax",@progbits
M18FSReadSectorFast:
    call M18_SPI_Set_Max
    call BL_FAT_Read_Sector
    jmp M18_SPI_Set_Max

.global M18FSNextSectorFast
.section .text.M18FSNextSectorFast,"ax",@progbits
M18FSNextSectorFast:
    call M18_SPI_Set_Max
    call BL_FAT_Next_Sector
    jmp M18_SPI_Set_Max

.global M18FSSelectRoot
.section .text.M18FSSelectRoot,"ax",@progbits
M18FSSelectRoot:
    jmp BL_FAT_Select_Root

.global M18FSSelectCluster
.section .text.M18FSSelectCluster,"ax",@progbits
M18FSSelectCluster:
    jmp BL_FAT_Select_Cluster

.global M18FSGetFileCluster
.section .text.M18FSGetFileCluster,"ax",@progbits
M18FSGetFileCluster:
    jmp BL_FAT_Get_File_Cluster
