/* Prototype: cache up to 255 .uze headers in SPI RAM; IDs are list positions.
 * GPL-3.0-or-later. Not linked into production until the complete UI fits.
 * Caller owns SPI RAM and has probed it; discovery alone does not call this.
 */
#include <avr/io.h>
.section .text.catalog,"ax",@progbits
.global NetCatalog_Receive
; Catalog failures return to their caller, unlike required upload bytes.
catalog_wait:
	rcall upload_wait_raw
	in r25, _SFR_IO_ADDR(OCR0B)
	cpse r25, r1
	clc
	ret
; Receive count:u8, then count*header[512], then CRC16:u16LE.
; CRC covers count and headers. Header index is the server snapshot's ROM ID.
; Success C=1, r24=count (including zero); failure C=0. Clobbers r2:r3,
; r14:r25, X, Z, r0 and flags. Caller must discard partial caches on failure.
NetCatalog_Receive:
	clr   r2
	clr   r3
	rcall catalog_wait
	brcc  catalog_fail
	mov   r14, r24
	mov   r15, r24
	rcall upload_crc
	ldi   r24, 2
	rcall SpiRam_Start_Zero
	tst   r15
	breq  catalog_check
catalog_record:
	ldi   XL, 0
	ldi   XH, 2          ; One 512-byte header
catalog_byte:
	rcall catalog_wait
	brcc  catalog_fail
	rcall upload_crc
	rcall SpiRam_Transfer
	sbiw  XL, 1
	brne  catalog_byte
	dec   r15
	brne  catalog_record
catalog_check:
	rcall SpiRam_End
	ldi   r16, 2
catalog_crc:
	rcall catalog_wait
	brcc  catalog_fail
	cp    r2, r24
	brne  catalog_fail
	mov   r2, r3
	dec   r16
	brne  catalog_crc
	mov   r24, r14
	sec
	ret
catalog_fail:
	rcall SpiRam_End
	clc
	ret

.section .text.catalog_read,"ax",@progbits
.global NetCatalog_Read
; Load the cached header at zero-based index r20 into res_sd_sector.
; Caller checks index < accepted count, disables the icon while replacing
; its buffer, and owns the initialized SPI bus/cache. No UART or SD access.
; r24=0, matching Res_FAT_Read_Sector. Preserves r1:r19, Y and Z;
; clobbers r0, r20, r22:r24, X and arithmetic flags.
NetCatalog_Read:
	mov   r23, r20
	clr   r20
	lsl   r23
	rol   r20             ; 17-bit byte address = index * 512
	clr   r22
	ldi   r24, 3
	rcall SpiRam_Start
	ldi   XL, lo8(res_sd_sector)
	ldi   XH, hi8(res_sd_sector)
catalog_read_byte:
	rcall SpiRam_Transfer
	st    X+, r24
	cpi   XH, hi8(res_sd_sector + 512)
	brne  catalog_read_byte
	clr   r24
	rjmp  SpiRam_End
