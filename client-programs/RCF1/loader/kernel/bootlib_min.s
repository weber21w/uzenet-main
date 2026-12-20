/*
 * MegaBomber minimal Bootloader 5.0.06+ interface.
 *
 * Only resident bootloader entry points used by this game are wrapped here.
 * Unlike the full kernel bootlib.s this deliberately carries no fallback SD
 * or FAT implementation: MegaBomber needs Bootld_Request() to launch another
 * .UZE anyway, so a compatible resident bootloader is a project requirement.
 */
#include <avr/io.h>

.equ BL_Signature,            0xF002
.equ BL_SD_Command,           0xF00E
.equ BL_SD_Release,           0xF010
.equ BL_SD_Read_Sector,       0xF014
.equ BL_SD_Read_Sector_Rt,    0xF016
.equ BL_FAT_Init,             0xF01C
.equ BL_FAT_Read_Sector,      0xF020
.equ BL_FAT_Next_Sector,      0xF024
.equ BL_FAT_Select_Root,      0xF028
.equ BL_FAT_Select_Cluster,   0xF02A
.equ BL_FAT_Get_File_Cluster, 0xF02C
.equ BL_Bootld_Request,       0xF030

/* Match kernel BootLib: sector reads / FAT traversal enter at the SD-safe
 * rate, then return at maximum SPI speed for the shared SPI RAM. */
MB_SPI_Set_SD:
    ldi r30, (1 << MSTR) | (1 << SPE) | (1 << SPR0)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

MB_SPI_Set_Max:
    ldi r30, (1 << MSTR) | (1 << SPE)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

#ifdef MEGABOMBER_INTRO
/* Low-level resident SD wrappers used only by the dedicated BASE cold-loader.
 * Both MIDI and ADPCM gameplay ROMs are attach-only, including MAP0.
 * These routines include FAT_Init/signature/recovery support and are omitted
 * from every gameplay ROM.
 *
 * Low-level resident SD wrappers used only by the ACMD41-timeout recovery.
 * Their C ABI matches Bootloader5: command in r24, 32-bit argument in r20:r23;
 * SD structure in r24:r25 and absolute sector in r20:r23. */
.global MBSD_Command
.section .text.MBSD_Command,"ax",@progbits
MBSD_Command:
    jmp BL_SD_Command

.global MBSD_Release
.section .text.MBSD_Release,"ax",@progbits
MBSD_Release:
    jmp BL_SD_Release

.global MBSD_ReadSector
.section .text.MBSD_ReadSector,"ax",@progbits
MBSD_ReadSector:
    call MB_SPI_Set_SD
    call BL_SD_Read_Sector_Rt
    jmp MB_SPI_Set_Max

/* Return 1 only for the Bootloader5 signature and version >= 5.0.06. */
.global MBFS_HasLoader
.section .text.MBFS_HasLoader,"ax",@progbits
MBFS_HasLoader:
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
    lpm r24, Z+              /* version high */
    cpi r24, 0x50
    brcs 9f
    brne 8f
    lpm r24, Z+              /* version low */
    cpi r24, 0x06
    brcs 9f
8:
    ldi r24, 1
    clr r25
    ret
9:
    clr r24
    clr r25
    ret

.global MBFS_Init
.section .text.MBFS_Init,"ax",@progbits
MBFS_Init:
    call BL_FAT_Init
    jmp MB_SPI_Set_Max

#endif

.global MBFS_Read_Sector
.section .text.MBFS_Read_Sector,"ax",@progbits
MBFS_Read_Sector:
    call MB_SPI_Set_SD
    call BL_FAT_Read_Sector
    jmp MB_SPI_Set_Max

.global MBFS_Next_Sector
.section .text.MBFS_Next_Sector,"ax",@progbits
MBFS_Next_Sector:
    call MB_SPI_Set_SD
    call BL_FAT_Next_Sector
    jmp MB_SPI_Set_Max

#ifdef MEGABOMBER_INTRO
/* Cold-loader optimistic path: after card/FAT initialization, try sector and
 * FAT traversal at the AVR hardware-SPI maximum (F_CPU/2).  The loader verifies
 * all cache regions and restarts through the ordinary F_CPU/8 wrappers if this
 * proves unreliable on a card/bootloader combination. */
.global MBFS_Read_Sector_Fast
.section .text.MBFS_Read_Sector_Fast,"ax",@progbits
MBFS_Read_Sector_Fast:
    call MB_SPI_Set_Max
    call BL_FAT_Read_Sector
    jmp MB_SPI_Set_Max

.global MBFS_Next_Sector_Fast
.section .text.MBFS_Next_Sector_Fast,"ax",@progbits
MBFS_Next_Sector_Fast:
    call MB_SPI_Set_Max
    call BL_FAT_Next_Sector
    jmp MB_SPI_Set_Max
#endif

.global MBFS_Select_Root
.section .text.MBFS_Select_Root,"ax",@progbits
MBFS_Select_Root:
    jmp BL_FAT_Select_Root

.global MBFS_Select_Cluster
.section .text.MBFS_Select_Cluster,"ax",@progbits
MBFS_Select_Cluster:
    jmp BL_FAT_Select_Cluster

.global MBFS_Get_File_Cluster
.section .text.MBFS_Get_File_Cluster,"ax",@progbits
MBFS_Get_File_Cluster:
    jmp BL_FAT_Get_File_Cluster

.global MBBootld_Request
.section .text.MBBootld_Request,"ax",@progbits
MBBootld_Request:
    jmp BL_Bootld_Request
