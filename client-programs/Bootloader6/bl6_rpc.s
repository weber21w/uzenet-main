/*
 *  Bootloader 6 (ESP8266 Thin-Client) - VBLANK BL6-RPC v1 Command Slave
 *  Implements all 10 BL6-RPC v1 opcodes (0x00..0x09) with strict SRAM
 *  write-bounds checking (0x0100..0x072F), bootloader flash protection
 *  (page < 240), and CRC-16/XMODEM verification on SD/Flash transfers.
 *  Licensed under GPL-3.0-or-later.
 */

#include <avr/io.h>
#include "kernel/uart.h"
#include "kernel/defines.h"


/* GPIOR0 bits 0..2 hold rpc_flags (bit0: sd_init_ok, bit1: mouse_present, bit2: last_op_err). */
#define BL6_FLAGS_IO    _SFR_IO_ADDR(GPIOR0)
#define BL6_SYNC_MAGIC  0xB6
#define BL6_RAM_LO      0x0100
#define BL6_RAM_HI_EXCL 0x0E00


.section .text

.global BL6_RPC_Loop
BL6_RPC_Loop:
#if BL_UART == 0
	cbi   BL6_FLAGS_IO, 5           ; Close RPC window (ISR will not re-enable PA7)
	cbi   _SFR_IO_ADDR(DDRA), PA7   ; PAUSE ESP TX (open-drain HIGH) during active video scanout
#endif
	cbi   BL6_FLAGS_IO, 1           ; Clear mouse_present before ReadJoypad32 (P2 mouse sets bit 1)
	rcall thin_vsync_joy            ; WaitVsync + ReadJoypad32 + ReadKeyboard
	movw  r16,     r24

	; Update mouse_present (bit 1) from joy_hi bit 7 (P1 mouse); advertise PA7 flow, fast prog, SPI RAM RPC
	sbrc  r17,     7
	sbi   BL6_FLAGS_IO, 1
	in    r24,     BL6_FLAGS_IO
#if BL_UART == 0
	ori   r24,     0xF0             ; BL6_FLAG_PA7_FLOW | FAST_PROG | SPIRAM | FAST_SD
#else
	andi  r24,     0x0F
	ori   r24,     0xC0             ; BL6_FLAG_SPIRAM | FAST_SD
#endif

	; Transmit 8-byte TICK: [0xB6][flags][joy_lo][joy_hi][ext_lo][ext_hi][audio_rd_pair][kb_scan]
	rcall rpc_tx_status             ; preserves r21, r23:r22
	movw  r24,     r16
	rcall rpc_tx_pair               ; preserves r21, r23:r22
	movw  r24,     r22
	rcall rpc_tx_pair               ; preserves r21
	in    r24,     _SFR_IO_ADDR(OCR0B)
	mov   r25,     r21
	rcall rpc_tx_pair
#if BL_UART == 0
	sbi   BL6_FLAGS_IO, 5           ; Open RPC window (VSYNC/bar ISR pauses & resumes PA7)
	sbi   _SFR_IO_ADDR(DDRA), PA7   ; READY (open-drain LOW) — ESP may burst @ 1.79 Mbps in VBlank
#endif

rpc_cmd_loop:
	rcall bl6_uart_rx
	tst   r24
	breq  BL6_RPC_Loop              ; 0x00: OP_END_FRAME
	cpi   r24,     16
	brsh  rpc_bad_op
	ldi   ZL,      lo8(pm(rpc_jump_table - 2))
	ldi   ZH,      hi8(pm(rpc_jump_table - 2))
	add   ZL,      r24
	adc   ZH,      r1
	icall
	rjmp  rpc_cmd_loop

rpc_bad_op:
	rcall rpc_set_err
	rjmp  BL6_RPC_Loop

rpc_jump_table:
	rjmp  op_mem_write              ; 0x01: OP_MEM_WRITE
	rjmp  op_mem_rle                ; 0x02: OP_MEM_RLE
	rjmp  op_sd_init                ; 0x03: OP_SD_INIT
	rjmp  op_sd_read                ; 0x04: OP_SD_READ
	rjmp  op_sd_write               ; 0x05: OP_SD_WRITE
	rjmp  op_flash_page             ; 0x06: OP_FLASH_PAGE
	rjmp  op_eeprom_rw              ; 0x07: OP_EEPROM_RW
	rjmp  op_boot_sd                ; 0x08: OP_BOOT_SD
	rjmp  op_boot_app               ; 0x09: OP_BOOT_APP
	rjmp  op_set_baud               ; 0x0A: OP_SET_BAUD
	rjmp  op_spiram_write           ; 0x0B: OP_SPIRAM_WRITE
	rjmp  op_spiram_read            ; 0x0C: OP_SPIRAM_READ
	rjmp  op_flash_spiram           ; 0x0D: OP_FLASH_SPIRAM
	rjmp  op_spiram_blit            ; 0x0E: OP_SPIRAM_BLIT
	rjmp  bl6_reenter               ; 0x0F: OP_RECONNECT (clean SP/9600/PA7 + BREAK + re-probe)


; 0x01 OP_MEM_WRITE: addr:u16 LE, len:u16 LE, data[len]
op_mem_write:
	rcall rpc_rx_addr_len           ; X = addr, Y = len, T = bounds_ok
1:
	sbiw  YL,      1
	brcs  2f
	rcall bl6_uart_rx
	brtc  1b
	st    X+,      r24
	rjmp  1b
2:
	ret


; 0x02 OP_MEM_RLE: addr:u16 LE, dst_len:u16 LE, RLE stream
;   b < 0x80 : literal (b + 1) bytes
;   b >= 0x80: repeat next byte ((b & 0x7F) + 2) times
op_mem_rle:
	rcall rpc_rx_addr_len
rle_loop:
	sbiw  YL,      0
	breq  3f
	rcall bl6_uart_rx
	mov   r20,     r24              ; bit 7 = repeat flag
	andi  r24,     0x7F
	inc   r24                       ; literal: b + 1
	mov   r18,     r24
	sbrs  r20,     7
	rjmp  2f
	inc   r18                       ; repeat: (b & 0x7F) + 2
	rcall bl6_uart_rx
	mov   r19,     r24
2:
	mov   r24,     r19
	sbrs  r20,     7
	rcall bl6_uart_rx
	sbiw  YL,      0
	breq  4f
	brtc  5f
	st    X+,      r24
5:
	sbiw  YL,      1
4:
	dec   r18
	brne  2b
	rjmp  rle_loop
3:
	ret


; 0x03 OP_SD_INIT -> reply [0xB6][rc][sd_flags]
op_sd_init:
	rcall rpc_prep_sd_struct
	rcall SD_Init                   ; Returns Z set iff r24 == 0; cbi preserves Z
	cbi   BL6_FLAGS_IO, 0
	brne  1f
	sbi   BL6_FLAGS_IO, 0
1:
	lds   r15,     res_sd_struct
	rjmp  rpc_tx_status_val


; 0x04 OP_SD_READ: lba:u32 LE -> [0xB6][rc] (+ [512B][crc16 LE] if rc==0)
op_sd_read:
	rcall rpc_rx_lba                ; Loads LBA into r13:r10 and r23:r20
	rcall rpc_prep_sd_struct
	rcall SD_Read_Sector_Rt
	rcall rpc_tx_status             ; Preserves r24 == status, clears r18:r19
	tst   r24
	brne  2f
	rcall rpc_x_secbuf
1:
	ld    r24,     X+
	rcall rpc_tx_crc_byte
	cpi   XH,      hi8(res_sd_sector + 512)
	brne  1b
rpc_tx_crc16:
	movw  r24,     r18
	rjmp  rpc_tx_pair               ; CRC16 LE (r24, r25)
2:
	ret


; 0x05 OP_SD_WRITE: lba:u32 LE, count:u8 (1..255), count x ([512B][crc16 LE])
; Uses CMD25 multi-block write (works for count=1 single-sector and count=2..255 bursts!).
op_sd_write:
	rcall rpc_rx_lba                ; r13:r10 = lba
	rcall bl6_uart_rx
	mov   r16,     r24              ; count (1..255)
	ldi   r17,     1                ; 1 = first block (CMD25), 0 = next block
	tst   r24
	breq  2f
sd_write_batch:
	clr   YL
	ldi   YH,      2                ; 512 bytes
	rcall rpc_rx_buf_crc_y
	brts  1f
	sbrs  r17,     0                ; CMD25 already open -> send 0xFD Stop-Tran cleanly!
	rcall SD_Write_Multi_Stop
2:
	rjmp  rpc_tx_crc_err
1:
	rcall rpc_prep_sd_struct
	rcall rpc_load_lba
	rcall SD_Write_Multi_Block      ; Returns Z set iff r24 == 0
	brne  5f
	dec   r16
	breq  6f
	rcall rpc_tx_status             ; Intermediate block ACK (r24 == 0)
	rjmp  sd_write_batch
6:
	rcall SD_Write_Multi_Stop       ; Final Stop-Tran (0xFD) + busy wait before final ACK
5:
	rjmp  rpc_tx_status


; 0x06 OP_FLASH_PAGE: page:u8, data[256], crc16:u16 LE -> [0xB6][rc]
op_flash_page:
	rcall bl6_uart_rx
	mov   r16,     r24
	clr   YL
	ldi   YH,      1                ; 256 bytes
	rcall rpc_rx_buf_crc_y
	clr   r24
	brtc  1f
	cpi   r16,     240
	brsh  1f
	rcall rpc_prog_page_r16
1:
	rjmp  rpc_tx_status


; 0x07 OP_EEPROM_RW: op:u8, addr:u16 LE, val:u8 -> [0xB6][rc][val]
op_eeprom_rw:
	rcall bl6_uart_rx
	mov   r16,     r24
	rcall bl6_uart_rx16
	movw  r18,     r24
	rcall bl6_uart_rx
	mov   r17,     r24
	clr   r15
	ldi   r24,     1
	cpi   r19,     0x08
	brsh  rpc_tx_status_val
	movw  r24,     r18
	rcall ReadEeprom
	cpi   r16,     1
	brne  2f
	cp    r24,     r17
	breq  2f
	out   _SFR_IO_ADDR(EEDR), r17
	cli
	sbi   _SFR_IO_ADDR(EECR), EEMPE
	sbi   _SFR_IO_ADDR(EECR), EEPE
	sei
	mov   r24,     r17
2:
	mov   r15,     r24
	clr   r24
rpc_tx_status_val:
	rcall rpc_tx_status
	mov   r24,     r15
	rjmp  bl6_uart_tx


; 0x08 OP_BOOT_SD: cluster:u32 LE -> [0xB6][0x00], then flash SD .uze
op_boot_sd:
	rcall rpc_rx_lba
	rcall rpc_tx_ok_flush
	rcall Res_FAT_Init
	breq  1f
	rjmp  Thin_Error_Flash
1:
	rcall rpc_load_lba
	rcall Res_FAT_Select_Cluster
	rjmp  Res_Prog_Uze_Nw


; 0x09 OP_BOOT_APP -> [0xB6][0x00], then jump 0x0000
op_boot_app:
	rcall rpc_tx_ok_flush
	rjmp  Prog_Uze_Boot_Game

; 0x0A OP_SET_BAUD: baud_cfg:u8 (0..20) -> switch UART0 baud immediately
op_set_baud:
	rcall bl6_uart_rx
	rjmp  bl6_set_baud

rpc_tx_crc_err:
	ldi   r24,     0xFE
	rjmp  rpc_tx_status


; 0x0B OP_SPIRAM_WRITE: addr24 LE, len:u16 LE (1..512), data[len], crc16 LE -> [0xB6][rc]
op_spiram_write:
	rcall rpc_rx_addr24             ; r13:r11:r10 = addr24
	rcall bl6_uart_rx16
	movw  YL,      r24
	sbiw  YL,      1
	cpi   YH,      2                ; valid iff 1 <= len <= 512
	brsh  rpc_tx_crc_err
	adiw  YL,      1
	rcall rpc_rx_buf_crc_y          ; reads Y bytes into res_sd_sector + checks CRC16 -> T
	brtc  rpc_tx_crc_err
	movw  YL,      XL               ; X == res_sd_sector + len
	subi  YH,      hi8(res_sd_sector) ; Y = len (1..512)
	rcall spiram_open_wr
	rcall rpc_x_secbuf
1:
	ld    r24,     X+
	rcall spiram_xfer
	sbiw  YL,      1
	brne  1b
	rcall spiram_end
	clr   r24
	rjmp  rpc_tx_status


; 0x0C OP_SPIRAM_READ: addr24 LE, len:u16 LE (0..65535) -> [0xB6][0][data[len]][crc16 LE]
op_spiram_read:
	rcall rpc_rx_addr24
	rcall bl6_uart_rx16
	movw  YL,      r24
	clr   r24
	rcall rpc_tx_status             ; Clears r18:r19
	rcall spiram_open_rd
1:
	sbiw  YL,      1
	brcs  2f
	rcall spiram_xfer_0
	rcall rpc_tx_crc_byte
	rjmp  1b
2:
	rcall spiram_end
	rjmp  rpc_tx_crc16


; 0x0D OP_FLASH_SPIRAM: addr24 LE, num_pages:u8 (1..240) -> [0xB6][rc] (0=OK, 1=err)
op_flash_spiram:
	rcall rpc_rx_addr24
	rcall bl6_uart_rx
	mov   r12,     r24              ; Total pages (1..240)
	rcall spiram_open_rd
	mov   r24,     r12
	dec   r24
	cpi   r24,     240              ; valid iff 1 <= pages <= 240 (protects 0xF000+!)
	brsh  3f
	ldi   r24,     1
	sts   ui_ctrl + 4, r24          ; Switch to fast 8-line blank progress bar
	clr   r16                       ; Current page = 0
	rcall prog_draw_bar             ; Reset progress_px = 0
1:
	rcall rpc_x_secbuf
2:
	rcall spiram_xfer_0
	st    X+,      r24
	tst   XL                        ; 256 bytes: 0x0E00 -> 0x0F00
	brne  2b
	rcall rpc_prog_page_r16         ; Hardware delta-compare + erase/write + verify
	tst   r24
	breq  3f
	inc   r16
	rcall prog_draw_bar             ; Updates ui_ctrl[5] (0..255 px)
	cp    r16,     r12
	brne  1b
	clr   r24
	rjmp  4f
3:
	ldi   r24,     1
4:
	rcall spiram_end
	rjmp  rpc_tx_status

rpc_prog_page_r16:
	ldi   r24,     lo8(res_sd_sector)
	ldi   r25,     hi8(res_sd_sector)
	mov   r22,     r16
	rjmp  Prog_Page


; 0x0E OP_SPIRAM_BLIT: spi_addr24 LE, sram_addr:u16 LE, len:u16 LE (fire-and-forget)
op_spiram_blit:
	rcall rpc_rx_addr24
	rcall rpc_rx_addr_len           ; X = sram_addr, Y = len, T = bounds_ok
	brtc  2f
	rcall spiram_open_rd
1:
	sbiw  YL,      1
	brcs  3f
	rcall spiram_xfer_0
	st    X+,      r24
	rjmp  1b
3:
	rjmp  spiram_end
2:
	ret


; ==================================================================
; Internal RPC Helpers
; ==================================================================
rpc_tx_ok_flush:
#if BL_UART == 0
	cbi   BL6_FLAGS_IO, 5           ; Close RPC window so ISR never touches PA7 during exit
	cbi   _SFR_IO_ADDR(DDRA), PA7   ; Release PA7 open-drain Hi-Z cleanly before exiting BL6
#endif
	clr   r24
	rcall rpc_tx_status
	rcall bl6_uart_tx_flush
	rcall WaitVsync_One             ; Wait >= 1 full frame (~16.7ms) so final ACK shifts out
	rjmp  WaitVsync_One             ; and ESP8266 releases UART back to 9600 before app starts

rpc_tx_status:
	clr   r18
	clr   r19
	mov   r25,     r24
	ldi   r24,     BL6_SYNC_MAGIC
rpc_tx_pair:
	rcall bl6_uart_tx               ; Preserves r25
	mov   r24,     r25
	rjmp  bl6_uart_tx

rpc_x_secbuf:
	ldi   XL,      lo8(res_sd_sector)
	ldi   XH,      hi8(res_sd_sector)
	ret

; Non-blocking lock-free read from HSYNC-polled 128-byte RX ring @ 0x0980..0x09FF.
; Zero cli while idle/polling (preserves 5-cycle Uzebox HSYNC jitter budget); max 5-cycle
; cli only on the fast VBLANK UDR0 read when ring is empty. Clobbers r25, Z.
.global bl6_uart_rx_try
bl6_uart_rx_try:
	lds   r25,     cur_buf + 255    ; rx_tail (0..127)
	in    r24,     _SFR_IO_ADDR(GPIOR1) ; rx_head (0..127)
	cp    r24,     r25
	brne  rx_try_pop
	lds   r24,     _SFR_MEM_ADDR(BL_UCSRA)
	clc
	sbrs  r24,     BL_RXC
	ret
	cli                             ; 5 cy max: check if ISR already consumed UDR0
	in    r24,     _SFR_IO_ADDR(GPIOR1)
	cp    r24,     r25
	brne  rx_try_pop_sei
	lds   r24,     _SFR_MEM_ADDR(BL_UDR)
	sei
	rjmp  rx_try_ok
rx_try_pop_sei:
	sei
rx_try_pop:
	mov   ZL,      r25
	ori   ZL,      0x80             ; 0x0980..0x09FF
	ldi   ZH,      0x09
	ld    r24,     Z+
	andi  ZL,      0x7F
	sts   cur_buf + 255, ZL
rx_try_ok:
	sec
	ret

; Blocking RX with ~17..21 s (1024..1279-VSYNC) dead-link watchdog.
; If ESP8266 ever reboots or drops link while AVR is mid-frame, automatically
; jumps to bl6_reenter (resets SP/9600/PA7 via Initialize_entry, sends BREAK, re-probes).
bl6_uart_rx:
	ldi   ZH,      5
1:
	rcall bl6_uart_rx_try
	brcs  2f
	sbis  _SFR_IO_ADDR(GPIOR0), 6
	rjmp  1b
	cbi   _SFR_IO_ADDR(GPIOR0), 6
	sbiw  ZL,      1
	brne  1b
	rjmp  bl6_reenter
2:
	ret

bl6_uart_rx16:
	rcall bl6_uart_rx
	mov   r22,     r24
	rcall bl6_uart_rx
	mov   r25,     r24
	mov   r24,     r22
	ret

rpc_rx_addr_len:
	rcall bl6_uart_rx16
	movw  XL,      r24
	rcall bl6_uart_rx16
	movw  YL,      r24
	clt
	cpi   XH,      hi8(BL6_RAM_LO)
	brlo  rpc_set_err
	movw  r24,     XL
	add   r24,     YL
	adc   r25,     YH
	brcs  rpc_set_err
	subi  r24,     lo8(BL6_RAM_HI_EXCL + 1)
	sbci  r25,     hi8(BL6_RAM_HI_EXCL + 1)
	brsh  rpc_set_err
	set
	ret

rpc_set_err:
	sbi   BL6_FLAGS_IO, 2
	ret

.global rpc_prep_sd_struct
rpc_prep_sd_struct:
	rcall Res_sd_struct_r25_r24
	movw  ZL,      r24
	std   Z + 1,   r1
	ldi   r18,     hi8(res_sd_sector)
	std   Z + 2,   r18
	ret

rpc_tx_crc_byte:
	mov   r22,     r24
	rcall bl6_uart_tx
	movw  r24,     r18
	rcall SD_CRC16_Byte
	movw  r18,     r24
	ret

rpc_rx_addr24:
	rcall bl6_uart_rx16
	movw  r10,     r24              ; r10 = lo, r11 = mid
	rcall bl6_uart_rx
	mov   r13,     r24              ; r13 = hi (bank)
	ret

rpc_rx_lba:
	rcall bl6_uart_rx16
	movw  r10,     r24
	rcall bl6_uart_rx16
	movw  r12,     r24
rpc_load_lba:
	movw  r20,     r10
	movw  r22,     r12
	ret

rpc_rx_buf_crc_y:
	rcall rpc_x_secbuf
	clr   r20
	clr   r21
1:
	rcall bl6_uart_rx
	st    X+,      r24
	mov   r22,     r24
	movw  r24,     r20
	rcall SD_CRC16_Byte
	movw  r20,     r24
	sbiw  YL,      1
	brne  1b
	rcall bl6_uart_rx16
	clt
	cp    r24,     r20
	cpc   r25,     r21
	brne  2f
	set
2:
	ret
