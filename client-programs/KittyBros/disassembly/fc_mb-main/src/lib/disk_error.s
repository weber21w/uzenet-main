.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"const.i"
.include	"mem.i"
.include	"charmap.err.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; ppu_ctlr0_b_err - CTLR0 backup during error handling
ppu_ctlr0_b_err:	.byte	0
; ----------------
; lib_disk_error - print disk error message and handle
	.export	lib_disk_error
lib_disk_error:
	pha
	lda	ppu_ctlr0_b
	sta	ppu_ctlr0_b_err
	lda	#ppu_ctlr0::int
	sta	ppu_ctlr0_b

	lda	#game_palette_reqs_kt::palette_l
	sta	game_palette_req_kt

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off

	jsr	oam_init_fds

	ldy	#MIRROR_MODE_H
	sty	lib_title_load_req
	jsr	lib_fds_mirror_select

	ldy	#>PPU_VRAM_CHR0
	lda	#>chr_err
	jsr	lib_chr_ram_write

	lda	#>PPU_VRAM_BG1
	ldx	#' '
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill
	pla

	pha
	pha
	lsr	a
	lsr	a
	lsr	a
	lsr	a
	sta	lib_disk_err_no
	pla

	and	#NIBBLE_MASK_LO
	sta	lib_disk_err_no+1
	jsr	fdsbios_ppu_displist_write
	.addr	lib_disk_err_str
	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off
	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off
	pla

	cmp	#fds_errnos::ab_side
	beq	:++
	cmp	#fds_errnos::headererrs
	bcc	:++ ; if (errno >= headererrs && errno != ab_side) {
		: ; for (;;) {
			jmp	:-
		; }
	: ; } else {
		; while (FDS_DISK_SR.drive_filled) {
			lda	FDS_DISK_SR
			lsr	a
			bcc	:-
		; }

		: ; while (FDS_DISK_SR.drive_empty) {
			lda	FDS_DISK_SR
			lsr	a
			bcs	:-
		; }

		lda	ppu_ctlr0_b_err
		sta	ppu_ctlr0_b

		jsr	lib_disp_vblk_on
		jsr	lib_disp_blk_on
		jmp	lib_disp_vblk_off
	; }
; ----------------
	.assert	(MIRROR_MODE_H=1)\
	,error\
	,"MIRROR_MODE_H value assumed"
; ----------------
; kt_disk_err_str - display list to print the error string
lib_disk_err_str:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_8+PPU_BG_COL_13
	.byte	(:++)-(:+)
	: .byte	"ERR."
; kt_disk_err_no - the error number string
lib_disk_err_no:
	.byte	"00"
	:

	.byte	NMI_LIST_END_FDS
