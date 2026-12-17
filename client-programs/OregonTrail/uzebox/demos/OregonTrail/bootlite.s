/*
 * bootlite.s - Bootloader5-only filesystem shim
 *
 * Project-local replacement for kernel/bootlib.s when legacy fallback is not
 * wanted.  It requires the brown-interface Bootloader5 ABI, version 5.0.06 or
 * later.  There is deliberately no local SD initialization, sector I/O, FAT
 * traversal, or write implementation.
 *
 * FS_Find remains client-side because Bootloader5 does not expose a direct
 * filename-search entry point.  It searches directory sectors obtained only
 * through Bootloader5 FAT calls; it is not a no-bootloader fallback path.
 *
 * Public routines and reusable helpers live in individual .text.* sections so
 * --gc-sections can discard anything not reachable from the game.
 */

#include <avr/io.h>

/* Bootloader5 fixed interface table. */
.equ BL_Signature,            0xF002
.equ BL_FAT_Init,             0xF01C
.equ BL_FAT_Read_Sector,      0xF020
.equ BL_FAT_Next_Sector,      0xF024
.equ BL_FAT_Select_Root,      0xF028
.equ BL_FAT_Select_Cluster,   0xF02A
.equ BL_FAT_Get_File_Cluster, 0xF02C
.equ BL_Bootld_Request,      0xF030

.equ BOOTLITE_ERR_REQUIRED,   0x80

/* Return C=1 only for signature B0 07 10 AD and version >= 5.0.06. */
.section .text.bootlite_hasloader,"ax",@progbits
.type bootlite_hasloader,@function
bootlite_hasloader:
    push  r24
    push  r30
    push  r31
    ldi   r30,lo8(BL_Signature)
    ldi   r31,hi8(BL_Signature)
    lpm   r24,Z+
    cpi   r24,0xB0
    brne  .Lbl_no
    lpm   r24,Z+
    cpi   r24,0x07
    brne  .Lbl_no
    lpm   r24,Z+
    cpi   r24,0x10
    brne  .Lbl_no
    lpm   r24,Z+
    cpi   r24,0xAD
    brne  .Lbl_no
    lpm   r24,Z+                 /* version high */
    cpi   r24,0x50
    brcs  .Lbl_no
    brne  .Lbl_yes
    lpm   r24,Z                  /* version low */
    cpi   r24,0x06
    brcs  .Lbl_no
.Lbl_yes:
    sec
    rjmp  .Lbl_done
.Lbl_no:
    clc
.Lbl_done:
    pop   r31
    pop   r30
    pop   r24
    ret
.size bootlite_hasloader,.-bootlite_hasloader

/* Bootloader FAT read/next calls expect the SD-rate SPI setting used by stock
 * bootlib; restore F_CPU/2 afterwards for the shared SPI-RAM bus. */
.section .text.bootlite_spi_set_sd,"ax",@progbits
.type bootlite_spi_set_sd,@function
bootlite_spi_set_sd:
    ldi   r30,(1 << MSTR) | (1 << SPE) | (1 << SPR0)
    out   _SFR_IO_ADDR(SPCR),r30
    ldi   r30,(1 << SPI2X)
    out   _SFR_IO_ADDR(SPSR),r30
    ret
.size bootlite_spi_set_sd,.-bootlite_spi_set_sd

.section .text.bootlite_spi_set_max,"ax",@progbits
.type bootlite_spi_set_max,@function
bootlite_spi_set_max:
    ldi   r30,(1 << MSTR) | (1 << SPE)
    out   _SFR_IO_ADDR(SPCR),r30
    ldi   r30,(1 << SPI2X)
    out   _SFR_IO_ADDR(SPSR),r30
    ret
.size bootlite_spi_set_max,.-bootlite_spi_set_max

/* No signature check here: callers have already established Bootloader5. */
.section .text.bootlite_bl_read_sector,"ax",@progbits
.type bootlite_bl_read_sector,@function
bootlite_bl_read_sector:
    call  bootlite_spi_set_sd
    call  BL_FAT_Read_Sector
    jmp   bootlite_spi_set_max
.size bootlite_bl_read_sector,.-bootlite_bl_read_sector

.section .text.bootlite_bl_next_sector,"ax",@progbits
.type bootlite_bl_next_sector,@function
bootlite_bl_next_sector:
    call  bootlite_spi_set_sd
    call  BL_FAT_Next_Sector
    jmp   bootlite_spi_set_max
.size bootlite_bl_next_sector,.-bootlite_bl_next_sector

.section .text.bootlite_get_secbuf,"ax",@progbits
.type bootlite_get_secbuf,@function
bootlite_get_secbuf:
    movw  r30,r10
    ldd   r0,Z+1
    ldd   r31,Z+2
    mov   r30,r0
    ret
.size bootlite_get_secbuf,.-bootlite_get_secbuf

.section .text.FS_Init,"ax",@progbits
.global FS_Init
.type FS_Init,@function
FS_Init:
    call  bootlite_hasloader
    brcc  .Linit_required
    call  BL_FAT_Init
    jmp   bootlite_spi_set_max
.Linit_required:
    ldi   r24,BOOTLITE_ERR_REQUIRED
    clr   r25
    ret
.size FS_Init,.-FS_Init

.section .text.FS_Read_Sector,"ax",@progbits
.global FS_Read_Sector
.type FS_Read_Sector,@function
FS_Read_Sector:
    call  bootlite_hasloader
    brcc  .Lread_required
    jmp   bootlite_bl_read_sector
.Lread_required:
    ldi   r24,BOOTLITE_ERR_REQUIRED
    clr   r25
    ret
.size FS_Read_Sector,.-FS_Read_Sector

.section .text.FS_Next_Sector,"ax",@progbits
.global FS_Next_Sector
.type FS_Next_Sector,@function
FS_Next_Sector:
    call  bootlite_hasloader
    brcc  .Lnext_required
    jmp   bootlite_bl_next_sector
.Lnext_required:
    ldi   r24,BOOTLITE_ERR_REQUIRED
    clr   r25
    ret
.size FS_Next_Sector,.-FS_Next_Sector

.section .text.FS_Select_Cluster,"ax",@progbits
.global FS_Select_Cluster
.type FS_Select_Cluster,@function
FS_Select_Cluster:
    call  bootlite_hasloader
    brcc  .Lselect_required
    jmp   BL_FAT_Select_Cluster
.Lselect_required:
    ret
.size FS_Select_Cluster,.-FS_Select_Cluster

.section .text.Bootld_Request,"ax",@progbits
.global Bootld_Request
.type Bootld_Request,@function
Bootld_Request:
    call  bootlite_hasloader
    brcc  .Lrequest_required
    jmp   BL_Bootld_Request
.Lrequest_required:
    ldi   r24,BOOTLITE_ERR_REQUIRED
    clr   r25
    ret
.size Bootld_Request,.-Bootld_Request

/* Generic 8.3 root-directory lookup compatible with bootlib.h's FS_Find ABI.
 * All FAT positioning/fragment handling comes from Bootloader5. */
.section .text.FS_Find,"ax",@progbits
.global FS_Find
.type FS_Find,@function
FS_Find:
    call  bootlite_hasloader
    brcs  .Lfind_have_loader
    jmp   .Lfind_zero_fast
.Lfind_have_loader:

    /* r2..r17 are call-saved in the AVR GCC ABI.  Preserve the registers we
     * repurpose; the incoming ch67 pair is copied into r2:r3 and restored from
     * there when r16:r17 are used as the directory-entry counter. */
    push  r2
    push  r3
    push  r4
    push  r5
    push  r6
    push  r7
    push  r8
    push  r9
    push  r10
    push  r11
    push  r12

    movw  r8,r22                  /* chars 0,1 => r9,r8 */
    movw  r6,r20                  /* chars 2,3 => r7,r6 */
    movw  r4,r18                  /* chars 4,5 => r5,r4 */
    movw  r2,r16                  /* chars 6,7 => r3,r2 */
    movw  r10,r24                 /* sdc_struct_t* */

    movw  r24,r10
    call  BL_FAT_Select_Root

.Lfind_sector:
    movw  r24,r10
    call  bootlite_bl_read_sector
    tst   r24
    breq  .Lfind_read_ok
    jmp   .Lfind_zero
.Lfind_read_ok:

    call  bootlite_get_secbuf     /* Z = 512-byte directory sector */
    ldi   r16,16                  /* sixteen 32-byte entries */

.Lfind_entry:
    ld    r0,Z
    tst   r0                      /* FAT end-of-directory marker */
    brne  .Lfind_entry_used
    jmp   .Lfind_zero
.Lfind_entry_used:
    /* Match stock FS_Find semantics: cluster 0 is not a valid file entry. */
    movw  r22,r30
    movw  r24,r10
    push  r30
    push  r31
    call  BL_FAT_Get_File_Cluster
    pop   r31
    pop   r30
    cp    r22,r1
    cpc   r23,r1
    cpc   r24,r1
    cpc   r25,r1
    breq  .Lfind_advance

    ld    r0,Z
    cp    r0,r9
    ldd   r0,Z+1
    cpc   r0,r8
    ldd   r0,Z+2
    cpc   r0,r7
    ldd   r0,Z+3
    cpc   r0,r6
    ldd   r0,Z+4
    cpc   r0,r5
    ldd   r0,Z+5
    cpc   r0,r4
    ldd   r0,Z+6
    cpc   r0,r3
    ldd   r0,Z+7
    cpc   r0,r2
    ldd   r0,Z+8
    cpc   r0,r15
    ldd   r0,Z+9
    cpc   r0,r14
    ldd   r0,Z+10
    cpc   r0,r13
    breq  .Lfind_match

.Lfind_advance:
    adiw  r30,32
    dec   r16
    brne  .Lfind_entry

    movw  r24,r10
    call  bootlite_bl_next_sector
    tst   r24
    brne  .Lfind_zero
    jmp   .Lfind_sector

.Lfind_match:
    /* BL_FAT_Get_File_Cluster result from this entry is still in r22:r25. */
    rjmp  .Lfind_return

.Lfind_zero:
    clr   r22
    clr   r23
    clr   r24
    clr   r25

.Lfind_return:
    movw  r16,r2                  /* restore incoming ch67 register pair */
    pop   r12
    pop   r11
    pop   r10
    pop   r9
    pop   r8
    pop   r7
    pop   r6
    pop   r5
    pop   r4
    pop   r3
    pop   r2
    ret

.Lfind_zero_fast:
    clr   r22
    clr   r23
    clr   r24
    clr   r25
    ret
.size FS_Find,.-FS_Find
