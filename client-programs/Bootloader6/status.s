/* Background page hints and explicit selected-game update requests.
 * Server query: '?' + visible row:u8 + executable CRC32:u32LE (TX quoted).
 * GRANT_RX sends local 0x1f + raw body; the ESP supplies marker and quoting.
 * High row nibble F requests Update & Play, then waits for ESC.
 * Reply: '=' + row:u8 + same CRC32 + five font tiles (raw device RX).
 * Server formats the update/ETA suffix; all blank tiles clear it.
 * The row's cached CRC must still match before a reply can alter it. A late
 * reply for the same ROM on another page is valid; a different CRC is not.
 */
#include <avr/io.h>
.equ status_cache, res_flash_sector
.section .bss.status,"aw",@nobits
status_rx: .space 10
.global status_rx_pos
.equ status_rx_pos, 4 ; r4 is free while browsing; selector entry resets it.
; Nonzero receive positions are low SRAM addresses; zero means no reply in progress.
; check_layout.py enforces the page boundaries after linking.
; r5 is unused while browsing (SD/FAT and directory helpers preserve it).
; The next-row bound check repairs it on entry and after page changes.
; Startup and Game_Selector clear r4 before accepting status bytes again.
.section .text.status,"ax",@progbits
.global Status_Row, Status_Poll, Status_Byte, Status_Send
; Strip the action/status tag from r24, then address its sixteen-byte record
; in X. Returns r24 = visible row (0..15); preserves r20.
; Every caller processes four CRC bytes next. Each record is 16-byte aligned,
; so bit 2 of XL becomes set exactly after its fourth byte; no counter needed.
; Entire cache fits in one RAM page.
status_address:
	andi r24, 15
	mov XL, r24
	swap XL
	ldi XH, hi8(status_cache)
	ret

; Called only when a page is built. Selection within a page retains titles.
; Cache each CRC and the following title-row pointer. Y is already advanced
; by the text copier; the five-tile suffix starts six bytes before it.
Status_Row:
	mov r24, r8
	rcall status_address
	ldi ZL, lo8(res_sd_sector + 0x14e)
	ldi ZH, hi8(res_sd_sector + 0x14e)
status_copy_crc:
1:
	ld r18, Z+
	st X+, r18
	sbrs XL, 2
	rjmp 1b
	st X+, YL
	st X, YH
	ret

; One complete six-byte query per foreground poll. No server wait.
; Only this foreground code changes the page/cache, so the query cannot be
; torn by page navigation and needs no separate snapshot or TX state.
; The local UART wait keeps interrupts enabled, including video and RX.
Status_Poll:
	tst r11
	breq status_poll_idle
	cp r5, r7
	brlo 1f
	clr r5
1:
	mov r24, r5
	inc r5
Status_Send:
	mov r21, r24
	rcall status_address
#ifdef GRANT_RX
	ldi r24, 0x1f          ; Local boot-mode query; ESP forwards ? and quotes CRC
#else
	ldi r24, '?'
#endif
	rcall upload_send
	mov r24, r21
	rcall upload_send
2:
	ld r24, X+
	rcall upload_send
	sbrs XL, 2
	rjmp 2b
status_poll_idle:
	; The packet is complete. Discovery may follow via upload_send, which
	; waits for local TX readiness before putting L after the final CRC byte.
	clc
	ret
; Carry set if byte was consumed, clear to let service-prefix parser see it.
Status_Byte:
	mov ZL, r4
	tst ZL
	brne status_receive
	cpi r24, '='
	brne status_other
	ldi ZL, lo8(status_rx)
	; A new prefix shares the partial-reply state save by falling through.
status_store:
	mov r4, ZL
status_poll_busy:
	sec
status_ret:
	ret
status_receive:
	ldi ZH, hi8(status_rx)
	st Z+, r24
	cpi ZL, lo8(status_rx + 10)
	brne status_store
	clr r4
.set status_other, status_poll_idle

; Complete replies fall through; all exits report that the byte was consumed.
status_apply:
	tst r11
	breq status_poll_busy
	in r18, _SFR_IO_ADDR(OCR0B)
	tst r18
	brne status_poll_busy
	; Z still follows the complete ten-byte reply body. Rewind, then read
	; its tag and CRC in sequence; status_address preserves this pointer.
	sbiw ZL, 10
	ld r24, Z+
	; The visible count is at most sixteen. Check the unmasked tag once:
	; this rejects both out-of-page rows and tags with any high bits set.
	cp r24, r7
	brsh status_poll_busy
	rcall status_address
1:
	ld r18, X+
	ld r19, Z+
	cp r18, r19
	brne status_poll_busy
	sbrs XL, 2
	rjmp 1b
status_draw:
	; X follows the matched CRC, Z addresses the server-formatted suffix.
	; Copy only valid font tiles into columns 33..37, after all 32 title cells.
	ld r18, X+
	ld r19, X
	movw XL, r18
	sbiw XL, 6
1:
	ld r21, Z+
	cpi r21, 95
	brsh status_poll_busy
	st X+, r21
	cpi ZL, lo8(status_rx + 10)
	brne 1b
	rjmp status_poll_busy
