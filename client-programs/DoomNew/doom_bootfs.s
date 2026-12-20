


#include <avr/io.h>

.equ BL_SIGNATURE,             0xF002
.equ BL_FAT_INIT,              0xF01C
.equ BL_FAT_READ_SECTOR,       0xF020
.equ BL_FAT_NEXT_SECTOR,       0xF024
.equ BL_FAT_SELECT_ROOT,       0xF028
.equ BL_FAT_SELECT_CLUSTER,    0xF02A
.equ BL_FAT_GET_FILE_CLUSTER,  0xF02C
.equ BL_SD_RELEASE,            0xF010
.equ BL_BOOT_REQUEST,          0xF030

.section .text.doom_bootfs,"ax",@progbits

/* Return 1 only for the bootlib signature and version >= 5.0.06. */
.global DoomBootHasV5
.type DoomBootHasV5,@function
DoomBootHasV5:
    ldi  r30, lo8(BL_SIGNATURE)
    ldi  r31, hi8(BL_SIGNATURE)
    lpm  r18, Z+
    cpi  r18, 0xB0
    brne 1f
    lpm  r18, Z+
    cpi  r18, 0x07
    brne 1f
    lpm  r18, Z+
    cpi  r18, 0x10
    brne 1f
    lpm  r18, Z+
    cpi  r18, 0xAD
    brne 1f
    lpm  r18, Z+               /* version high */
    cpi  r18, 0x50
    brlo 1f
    brne 2f
    lpm  r18, Z                /* version low */
    cpi  r18, 0x06
    brlo 1f
2:
    ldi  r24, 1
    ret
1:
    clr  r24
    ret
.size DoomBootHasV5, .-DoomBootHasV5

/* Match the stock bootlib.s bus discipline exactly: FAT sector operations
 * first select the slower SD-card SPI clock, then restore maximum SPI speed
 * before returning so SPI RAM can be accessed immediately.  r18 is call-
 * clobbered by the AVR C ABI; r24 is deliberately preserved for return codes. */
.type doom_boot_spi_sd,@function
doom_boot_spi_sd:
    ldi  r18, (1 << MSTR) | (1 << SPE) | (1 << SPR0)
    out  _SFR_IO_ADDR(SPCR), r18
    ldi  r18, (1 << SPI2X)
    out  _SFR_IO_ADDR(SPSR), r18
    ret
.size doom_boot_spi_sd, .-doom_boot_spi_sd

.type doom_boot_spi_max,@function
doom_boot_spi_max:
    ldi  r18, (1 << MSTR) | (1 << SPE)
    out  _SFR_IO_ADDR(SPCR), r18
    ldi  r18, (1 << SPI2X)
    out  _SFR_IO_ADDR(SPSR), r18
    ret
.size doom_boot_spi_max, .-doom_boot_spi_max

.global DoomBootFSInit
.type DoomBootFSInit,@function
DoomBootFSInit:
    call BL_FAT_INIT
    rjmp doom_boot_spi_max
.size DoomBootFSInit, .-DoomBootFSInit

.global DoomBootFSReadSector
.type DoomBootFSReadSector,@function
DoomBootFSReadSector:
    rcall doom_boot_spi_sd
    call BL_FAT_READ_SECTOR
    rjmp doom_boot_spi_max
.size DoomBootFSReadSector, .-DoomBootFSReadSector

.global DoomBootFSNextSector
.type DoomBootFSNextSector,@function
DoomBootFSNextSector:
    rcall doom_boot_spi_sd
    call BL_FAT_NEXT_SECTOR
    rjmp doom_boot_spi_max
.size DoomBootFSNextSector, .-DoomBootFSNextSector

/* These operations do not perform an SD transfer in the V5 bootloader. */
.global DoomBootFSSelectRoot
.type DoomBootFSSelectRoot,@function
DoomBootFSSelectRoot:
    jmp BL_FAT_SELECT_ROOT
.size DoomBootFSSelectRoot, .-DoomBootFSSelectRoot

.global DoomBootFSSelectCluster
.type DoomBootFSSelectCluster,@function
DoomBootFSSelectCluster:
    jmp BL_FAT_SELECT_CLUSTER
.size DoomBootFSSelectCluster, .-DoomBootFSSelectCluster

.global DoomBootFSGetFileCluster
.type DoomBootFSGetFileCluster,@function
DoomBootFSGetFileCluster:
    jmp BL_FAT_GET_FILE_CLUSTER
.size DoomBootFSGetFileCluster, .-DoomBootFSGetFileCluster

.global DoomBootSDRelease
.type DoomBootSDRelease,@function
DoomBootSDRelease:
    jmp BL_SD_RELEASE
.size DoomBootSDRelease, .-DoomBootSDRelease

.global DoomBootRequest
.type DoomBootRequest,@function
DoomBootRequest:
    jmp BL_BOOT_REQUEST
.size DoomBootRequest, .-DoomBootRequest
