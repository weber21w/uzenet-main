/* Unified UART/TCP service: ESC entry byte, CRC-protected SD/flash frames.
 * GPL-3.0-or-later. No per-sector acknowledgments. CRC before SD writes/SPM.
 */
#include <avr/io.h>
#include "uart.h"
.section .bss.uart_prefix,"aw",@nobits
.global unfs_ready, unfs_poll_ticks
unfs_ready: .space 1
unfs_poll_ticks: .space 1
.section .text
.global Uart_Poll
.global upload_wait, upload_crc
upload_poll_ret:
#ifdef PAGE_STATUS
	rcall Status_Poll
	; The complete query precedes discovery; both use the shared TX wait.
#endif
	; Once per idle foreground poll (normally once per frame). No attempt
	; limit; idle traffic does not postpone another discovery probe.
	lds   r18, unfs_poll_ticks
	subi  r18, 1
	brcc  1f
	ldi   r18, 59
	out   _SFR_IO_ADDR(OCR0B), r1 ; Ring has just been drained; start a fresh probe
#ifdef PAGE_STATUS
	clr r4                  ; Expire a truncated background reply as well
#endif
#ifdef GRANT_RX
	ldi   r24, 0x1e         ; Local boot-mode discovery; ESP forwards L
#else
	ldi   r24, 'L'
#endif
#ifdef PAGE_STATUS
	rcall upload_send        ; A complete query may just have filled BL_UDR
#else
	rcall upload_send_nowait ; Isolated idle probe: TX has been quiet for frames
#endif
1:
	sts   unfs_poll_ticks, r18
2:
	ret
; Normal return: r18 is the updated discovery counter (also stored above).
; The selector uses it after WaitVsync_One to schedule slow SD/theme retries.
Uart_Poll:
	rcall Uart_Read
	brcc upload_poll_ret
#ifdef PAGE_STATUS
	rcall Status_Byte
	brcs Uart_Poll
#endif
	cpi   r24, 0x1b
	brne  Uart_Poll
	; A recognized service prefix falls through to the shared entry.
.global upload_begin
upload_begin:
	rcall Graphics_Loading
	pop   r0
	pop   r0
	rcall Res_FAT_Init
	lds   r17, res_sd_struct
	breq  1f
	clr   r17             ; No usable FAT card; direct flash remains available
1:
	rcall SpiRam_Probe
	sbrs  r24, 0
	rjmp  SpiRam_Error
#ifndef FAST_RX
	; Both devices can stay at the SD clock, fCPU/8, throughout the session.
	ldi   r24, (1 << SPE) | (1 << MSTR) | (1 << SPR0)
	out   _SFR_IO_ADDR(SPCR), r24
#endif
	lds   r24, uart_rx_head
	out   _SFR_IO_ADDR(GPIOR1), r24
	out   _SFR_IO_ADDR(OCR0B), r1
	sts   res_sd_sector, r17
	ldi   YL, 1
	clr   YH
	rcall upload_block_reply
#ifdef GRANT_RX
upload_fast_start:
	clr r24
	ldi r25, (1 << BL_U2X)
	rcall Uart_Baud
	rcall upload_sync
#endif
upload_command:
#ifdef FAST_RX
	; Payload staging and its CRC readback use the RAM clock. Restore the
	; SD clock only after the complete command has passed CRC validation.
	ldi r24, (1 << SPE) | (1 << MSTR)
	out _SFR_IO_ADDR(SPCR), r24
#endif
	clr   r2
	clr   r3
	; Receive directly into length r15:r14 and compare-capable opcode r16.
	; r17 retains the card flags; r14 can become the write count after dispatch.
	ldi   XL, 14
	clr   XH
#ifdef GRANT_RX
	rcall upload_grant
#endif
upload_header:
	rcall upload_wait
	rcall upload_crc
	st    X+, r24
	cpi   XL, 17
	brne  upload_header
	movw  YL, r14
	ldi   r24, 2
	rcall SpiRam_Start_Zero
	sbiw  YL, 0
	breq  upload_check
#ifdef FAST_RX
	; Y is the live count in both drain and direct modes. r15:r14 retains
	; the original length while the interrupt helper decrements Y.
#ifndef GRANT_RX
	; Drain bytes already queued while parsing the header before giving
	; the interrupt helper ownership of SPI. The bulk bypasses the ring.
upload_fast_drain:
	rcall Uart_Lock
	rcall Uart_Read_Buffered
	brcc upload_fast_arm
	sei
	rcall SpiRam_Transfer
	sbiw YL, 1
	brne upload_fast_drain
	rjmp upload_fast_crc
#endif
upload_fast_arm:
	sbi _SFR_IO_ADDR(GPIOR0), 5
#ifdef GRANT_RX
	; No payload can arrive until this grant. SPI is already armed.
	rcall upload_grant
#else
	sei
#endif
upload_fast_active:
	mov r19, YL
	ldi XL, 0
	ldi XH, 0
	ldi r21, 16
upload_fast_poll:
	rcall Uart_Lock
	rcall Uart_Service
	sei
	sbis _SFR_IO_ADDR(GPIOR0), 5
	rjmp upload_fast_crc
	cp YL, r19
	brne upload_fast_active
	sbiw XL, 1
	sbci r21, 0
	brne upload_fast_poll
	rjmp upload_failed
upload_fast_crc:
	; The 16-cycle SPI byte has finished before Uart_Service returns.
	; Buffered handoff bytes used the synchronous SPI primitive instead.
	; Observe the last write's sticky SPIF. The next SPDR write (READ
	; opcode) clears it, so its wait cannot consume that stale completion.
	in r0, _SFR_IO_ADDR(SPSR)
	rcall SpiRam_End
	rcall SpiRam_Read_Zero
	rcall SpiRam_Transfer ; Prime the first byte before the CRC/read pipeline
	movw YL, r14
upload_payload:
	; Clock the next byte while checking this one. BL5's CRC16 takes longer
	; than the 16-cycle RAM transfer, even without an intervening interrupt.
	; The last iteration reads one harmless extra byte from sequential RAM.
	out _SFR_IO_ADDR(SPDR), r24
	rcall upload_crc
	in r0, _SFR_IO_ADDR(SPSR)
	in r24, _SFR_IO_ADDR(SPDR) ; Read status/data in order to clear SPIF
	sbiw YL, 1
	brne upload_payload
#else
upload_payload:
	rcall upload_wait
	rcall upload_crc
	rcall SpiRam_Transfer
	sbiw  YL, 1
	brne  upload_payload
#endif
upload_check:
	rcall SpiRam_End
upload_check_crc:
#ifdef GRANT_RX
	rcall upload_grant
#endif
	; Only two CRC bytes: direct registers are smaller than an indexed loop.
	rcall upload_wait
	cp    r2, r24
	brne  upload_failed
	rcall upload_wait
	cp    r3, r24
	brne  upload_failed
#ifdef FAST_RX
	ldi r24, (1 << SPE) | (1 << MSTR) | (1 << SPR0)
	out _SFR_IO_ADDR(SPCR), r24
#endif
	movw  YL, r14
	; Normalize after CRC validation: progress 1..39 becomes width 0..38.
	; Invalid zero wraps to 255 and cannot match any supported opcode.
	subi  r16, 1
	; Progress and X both require an empty payload. Check once before
	; dispatch; every remaining command needs data, including F.
	sbiw  YL, 0
	brne  upload_with_payload
	cpi   r16, 39
	brlo  upload_progress
	cpi   r16, 'X' - 1
	brne  upload_failed
upload_exit:
#ifdef GRANT_RX
	rcall upload_finish
#else
	rcall upload_complete
#endif
	rjmp  Game_Selector
#ifdef GRANT_RX
.global upload_finish
; Keep the baud-handoff check near the shared failure path for a short branch.
upload_finish:
	rcall upload_complete
	rcall Uart_Slow
upload_sync:
	rcall upload_wait
	cpi r24, 0x11
	brne upload_failed
	ret
#endif
upload_with_payload:
	cpi   r16, 'F' - 1
	breq  upload_flash
	tst   r17
	breq  upload_failed
	cpi   r16, 'W' - 1
	breq  upload_write
	sbiw  YL, 4
	brne  upload_failed
	rcall SpiRam_Read_Zero
	rcall upload_argument
	rcall SpiRam_End
	cpi   r16, 'P' - 1
	breq  upload_program
	cpi   r16, 'R' - 1
	brne  upload_failed
	ldi   ZL, lo8(res_sd_sector)
	ldi   ZH, hi8(res_sd_sector)
	rcall SD_Read_Data
	brne  upload_failed
	; The four-byte argument check left Y=0; SPI and SD reads preserve it.
	ldi   YH, 2
	rcall upload_block_reply
	rjmp  upload_command

; Raw byte or C clear on timeout, ignoring sticky errors while draining.
; 0x100000 empty foreground polls allow seconds of tunnel jitter. The test-only
; catalog receiver also uses this primitive for its recoverable error return.
.global upload_wait_raw
upload_wait_raw:
	ldi   r18, 0
	ldi   r19, 0
	ldi   r21, 16
upload_wait_loop:
	rcall Uart_Read
	brcs  upload_wait_byte
	subi  r18, 1
	sbci  r19, 0
	sbci  r21, 0
	brne  upload_wait_loop
	; The final decrement reaches zero without borrowing: C is already clear.
upload_wait_byte:
	ret

; Required byte: return r24/C set, or enter the common transfer failure path.
; All production callers abort on timeout or sticky UART errors. Drop this
; helper's return address before aborting, just as a normal return would.
; Clobbers r18:r19, r21, r25, Z (also r0 in FAST_RX), as before.
upload_wait:
	rcall upload_wait_raw
	brcc  upload_wait_failed
	in    r25, _SFR_IO_ADDR(OCR0B)
	tst   r25
	breq  upload_wait_byte
upload_wait_failed:
	pop   r0
	pop   r0
.global upload_failed
upload_failed:
#ifdef FAST_RX
	cbi _SFR_IO_ADDR(GPIOR0), 5
#endif
	rcall SpiRam_End
	ldi   r24, 0x15
	rcall upload_send
#ifdef GRANT_RX
	rcall upload_tx_complete
	rcall Uart_Slow
#endif
	; Drain until inactivity before accepting another service prefix.
upload_drain:
	rcall upload_wait_raw
	brcs  upload_drain
	rjmp  Prog_Uze_fail
upload_progress:
	; Commands 1..39 encode the completed width without a payload.
#ifdef TEXTURED_BAR
	rcall Bar_Request
#endif
	mov   r24, r16
	ldi   r22, 38
	rcall Graphics_Progress
	rjmp  upload_write_complete
upload_program:
	rcall Res_FAT_Select_Cluster
#ifdef GRANT_RX
	rcall upload_finish
#else
	rcall upload_complete
#endif
	rjmp  Res_Prog_Uze_Nw
upload_flash:
	tst   YL
	brne  upload_failed
	lsr   YH
	brcs  upload_failed
	; The shared dispatch rejected zero. A nonzero even high byte remains
	; nonzero after division by two, so no second zero check is needed.
	cpi   YH, 121
	brsh  upload_failed
#ifdef TEXTURED_BAR
	rcall Bar_Request     ; Consume mailbox before opening the executable stream
#endif
	rcall SpiRam_Read_Zero
	mov r12, YH
	set
	rjmp Prog_Uze_start
upload_write:
	; Validate the entire length before any SD write. 1..126 records.
	; Each record: address[4], run flags[1], data[512], SD CRC[2].
	clr   r14
1:
	inc   r14
	subi  YL, lo8(519)
	sbci  YH, hi8(519)
	brcs  upload_failed
	brne  1b
upload_write_record:
	; The card is deselected between whole blocks. Fetch RAM at its fast
	; clock, then restore the conservative SD clock before selecting SD.
	ldi   r24, (1 << SPE) | (1 << MSTR)
	out   _SFR_IO_ADDR(SPCR), r24
	clr   r20
	movw  r22, YL
	ldi   r24, 3
	rcall SpiRam_Start
	rcall upload_argument
	rcall SpiRam_Transfer
	mov   r15, r24        ; Server marks run start/end; no AVR LBA arithmetic
	ldi   ZL, lo8(res_sd_sector - 2)
	ldi   ZH, hi8(res_sd_sector - 2)
	movw  XL, ZL         ; RAM copy preserves the SD writer's starting pointer
	rcall upload_copy
	rcall SpiRam_End
	ldi   r24, (1 << SPE) | (1 << MSTR) | (1 << SPR0)
	out   _SFR_IO_ADDR(SPCR), r24
	rcall SD_Write_Packet
	breq  2f
	rjmp  upload_failed
2:
	subi  YL, lo8(-519)
	sbci  YH, hi8(-519)
	dec   r14
	brne  upload_write_record
upload_write_complete:
	rcall upload_complete
	rjmp  upload_command
.global upload_copy, upload_copy_to
; Header, executable and SD packets reuse the same sector buffer.
upload_copy:
upload_copy_to:
	rcall SpiRam_Transfer
	st    X+, r24
	cpi   XH, hi8(res_sd_sector + 512)
	brne  upload_copy_to
	ret
upload_argument:
	ldi   XL, 20
	clr   XH
1:
	rcall SpiRam_Transfer
	st    X+, r24
	cpi   XL, 24
	brne  1b
	ret
.global SpiRam_Error, upload_no_ram
; Missing-RAM action error shares the NAK/wait tail directly.
SpiRam_Error:
	ldi   r21, lo8(res_text_noram)
	rcall Graphics_Message
upload_no_ram:
	ldi   r24, 0x15
	rcall upload_send
	rjmp  Prog_Uze_wait

; Reply ACK + RAM data[Y] + CRC16(data), quoted on device TX.
upload_block_reply:
	; Greeting and SD reads both start a fresh data checksum here.
	clr   r2
	clr   r3
	ldi   r24, 6
	rcall upload_send
	ldi   XL, lo8(res_sd_sector)
	ldi   XH, hi8(res_sd_sector)
1:
	ld    r24, X+
	rcall upload_crc
	rcall upload_send
	sbiw  YL, 1
	brne  1b
	rjmp  upload_send_crc
.global upload_complete
upload_complete:
	ldi   r24, 6
	rcall upload_send
upload_send_crc:
	mov   r24, r2
	rcall upload_send
	mov   r24, r3
	rcall upload_send
.global upload_tx_complete
upload_tx_complete:
#ifdef FAST_RX
	; TXC was cleared atomically with the last UDR write. A frame wait can
	; hold the command parser long after the sender starts its next frame.
	lds r25, _SFR_MEM_ADDR(BL_UCSRA)
	sbrs r25, BL_TXC
	rjmp upload_tx_complete
	ret
#else
	; At least one whole frame lets the final UART byte leave the shifter.
	; Two waits cover an already-set VSYNC flag; <34 ms fits the RX ring.
	ldi   r24, 2
	rjmp  WaitVsync
#endif
#ifdef GRANT_RX
.global Uart_Slow
; Only local UART controls: no server round trip or wire version.
Uart_Slow:
	ldi r24, 185
	clr r25
Uart_Baud:
	sts _SFR_MEM_ADDR(BL_UBRRL), r24
	sts _SFR_MEM_ADDR(BL_UCSRA), r25
	ret
upload_grant:
	ldi r24, 0x11
	; Fall through to the common transmitter.
#endif
.global upload_send
upload_send:
#ifndef GRANT_RX
	cpi   r24, '+'
	brne  1f
	rcall upload_send_raw
	clr   r24
1:
#endif
upload_send_raw:
	lds   r25, _SFR_MEM_ADDR(BL_UCSRA)
	sbrs  r25, BL_UDRE
	rjmp  upload_send_raw
.global upload_send_nowait
upload_send_nowait:
#ifdef FAST_RX
	; Queue first, then clear TXC before this byte can finish. The previous
	; byte may complete even between adjacent instructions. No VSYNC may
	; intervene here and let the new byte finish before its flag is cleared.
	rcall Uart_Lock
	lds r25, _SFR_MEM_ADDR(BL_UCSRA)
	andi r25, (1 << BL_U2X) | (1 << BL_MPCM)
	ori r25, (1 << BL_TXC)
#endif
	sts   _SFR_MEM_ADDR(BL_UDR), r24
#ifdef FAST_RX
	sts _SFR_MEM_ADDR(BL_UCSRA), r25
	sei
#endif
	ret

; Reuse BL5's SD CRC16: polynomial 0x1021, initial zero, no final XOR.
; r2:r3 little endian, r24 unchanged. Clobbers r18, r22:r23, r25 and flags.
upload_crc:
	mov   r18, r24
	mov   r22, r24
	movw  r24, r2
	rcall SD_CRC16_Byte
	movw  r2, r24
	mov   r24, r18
	ret
