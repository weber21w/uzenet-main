.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"fileids.i"
.include	"chr.i"
.include	"slot.i"
.include	"sound.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	disk_load_oshirase
disk_load_oshirase:
	jsr	lib_ppu_inc_col

	lda	#kt_fds_music_base::null
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	; if (kt_mode == name_reg_init) {
		lda	#FILE_ID_NULL
	ldy	kt_mode
	cpy	#kt_modes::name_reg_init
	beq	:+ ; } else {
		lda	#FILE_ID_OSHIRASE_B
	: ; }
	sta	disk_load_oshirase_tbl+1

	: ; while () {
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id
		.addr	disk_load_oshirase_tbl
		beq	:+ ; if () {
			jsr	lib_disk_error
			jmp	:-
		; } else break;
	: ; }

	ldy	#MIRROR_MODE_H
	sty	lib_title_load_req
	jsr	lib_fds_mirror_select

	jsr	lib_disp_vblk_on
	jmp	lib_disp_blk_on
; ----------------
disk_load_oshirase_tbl:
	.byte	FILE_ID_OSHIRASE
	.byte	FILE_ID_OSHIRASE_B
	.byte	FILE_ID_NULL
; ----------------
	.assert	(MIRROR_MODE_H=1)\
	,error\
	,"MIRROR_MODE_H value assumed"
; ----------------------------------------------------------------------
	.export	disk_load_title
disk_load_title:
	jsr	lib_ppu_inc_col

	lda	#kt_fds_music_base::null
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	: ; while () {
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id
		.addr	disk_load_title_tbl
		beq	:+ ; if () {
			jsr	lib_disk_error
			jmp	:-
		; } else break;
	: ; }

	ldy	#MIRROR_MODE_H
	jsr	lib_fds_mirror_select
	jsr	lib_disp_vblk_on
	lda	#0
	sta	lib_title_load_req

	lda	#kt_modes::title_menu_render
	sta	kt_mode

	lda	#kt_fds_music_base::title
	sta	kt_apu_music_base_req_b

	jmp	lib_disp_blk_on
; ----------------
disk_load_title_tbl:
	.byte	FILE_ID_TITLE
	.byte	FILE_ID_NULL
; ----------------------------------------------------------------------
	.export	fds_load_mario_wait
fds_load_mario_wait:
	jsr	lib_disp_vblk_on

	: ; while () {
		lda	FDS_DISK_SR
		lsr	a
		bcc	:-
	; }

	: ; while () {
		lda	FDS_DISK_SR
		lsr	a
		bcs	:-
	; }
; ----------------
	.export	disk_load_mario
disk_load_mario:
	lda	#kt_fds_music_base::null
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	: ; while () {
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id_b
		.addr	disk_load_mario_tbl
		beq	:+ ; if () {
			jsr	lib_disk_error
			jmp	:-
		; } else break;
	: ; }

	ldy	#MIRROR_MODE_H
	sty	kt_mario_running
	sty	kt_mario_loaded
	jsr	lib_fds_mirror_select

	lda	kt_player_count
	bne	:+ ; if (player_count == 1) {
		jsr	game_oiwai_code_inc_a
	jmp	:++
	: ; } else {
		jsr	game_oiwai_code_inc_b
	: ; }

	jsr	kt_name_disp_load

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_on
	jsr	lib_disp_vblk_off

	jmp	mario_start
; ----------------
	.assert	(MIRROR_MODE_H=1)\
	,error\
	,"MIRROR_MODE_H value assumed"
; ----------------------------------------------------------------------
game_oiwai_code_inc_a:
	inc	game_oiwai_code_buffer
	lda	game_oiwai_code_buffer
	and	#$E0
	beq	:++ ; if () {
		lda	#0
		sta	game_oiwai_code_buffer
		inc	game_oiwai_code_buffer+1
		lda	game_oiwai_code_buffer+1
		and	#$E0
		beq	:++ ; if () {
			lda	#0
			sta	game_oiwai_code_buffer+1
			lda	game_oiwai_code_buffer+2
			and	#$03
			cmp	#$03
			beq	:+ ; if () {
				inc	game_oiwai_code_buffer+2
			jmp	:++
			: ; } else {
				lda	game_oiwai_code_buffer+3
				and	#$FC
				sta	game_oiwai_code_buffer+3
			; }
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
game_oiwai_code_inc_b:
	clc
	lda	game_oiwai_code_buffer+2
	adc	#$04
	sta	game_oiwai_code_buffer+2
	and	#$E0
	beq	:+ ; if () {
		lda	#$03
		and	game_oiwai_code_buffer+2
		sta	game_oiwai_code_buffer+2
		inc	game_oiwai_code_buffer+3
		lda	game_oiwai_code_buffer+3
		and	#$E0
		beq	:+ ; if () {
			lda	#$00
			sta	game_oiwai_code_buffer+3
			inc	game_oiwai_code_buffer+4
			lda	game_oiwai_code_buffer+4
			and	#$F0
			sta	game_oiwai_code_buffer+4
		; }
	: ; }

	rts
; ----------------------------------------------------------------------
	.export	disk_load_slot
disk_load_slot:
	ldy	#(zp_work_end-zp_work)-1
	: ; for (entry of zp_work) {
		lda	zp_work, y
		sta	kt_work_buffer, y

		dey
		bpl	:-
	; }

	lda	#nmi_addr_kt_b::kt_wait
	sta	nmi_buffer_ptr_fds_b

	lda	kt_scor_write_req
	beq	:+ ; if (kt_scor_write_req) {
		jsr	kt_scor_write

		ldy	#MIRROR_MODE_H
		jsr	lib_fds_mirror_select
	: ; }

	jsr	lib_ppu_inc_col

	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	: ; while () {
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id_b
		.addr	disk_load_slot_tbl
		beq	:+ ; if () {
			jsr	lib_disk_error
			jmp	:-
		; } else break;
	: ; }

	ldy	#MIRROR_MODE_H
	jsr	lib_fds_mirror_select

	ldy	#0
	sty	kt_mario_loaded

	jsr	lib_disp_vblk_on

	lda	#kt_slot_modes::init
	sta	kt_slot_mode

	lda	#ppu_ctlr0::int
	sta	ppu_ctlr0_b

	inc	kt_mode

	jmp	lib_disp_blk_on
; ----------------------------------------------------------------------
; kt_scor_write - write the score display list file
kt_scor_write:
	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	ldy	#MIRROR_MODE_H
	jsr	lib_fds_mirror_select

	: ; while (write(scor) != 0) {
		lda	#FILE_NO_SCOR
		jsr	fdsbios_file_write
		.addr	disk_header_id_b
		.addr	disk_header_scor
		beq	:+ ; if (write(scor) != 0) {
			jsr	lib_disk_error
			jmp	:-
		; }
	: ; }

	ldy	#0
	sty	kt_scor_write_req
	iny
	jsr	lib_fds_mirror_select

	jmp	lib_disp_vblk_on
; ----------------------------------------------------------------------
	.export	dlist_kt_wait
dlist_kt_wait:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_12+PPU_BG_COL_12
	.byte	(:++)-(:+)
	: .byte	chr_bg::kt_wait+0
	.byte	chr_bg::kt_wait+1
	.byte	chr_bg::kt_wait+2
	.byte	chr_bg::kt_wait+3
	.byte	chr_bg::blank
	.byte	chr_bg::kt_wait+4
	.byte	chr_bg::kt_wait+2
	.byte	chr_bg::kt_wait+5
	.byte	chr_bg::kt_wait+6
	:

	.byte	NMI_LIST_END_FDS
; ----------------------------------------------------------------------
	.export	kt_slot_proc_b
kt_slot_proc_b:	jmp	kt_slot_proc
; ----------------------------------------------------------------------
disk_load_mario_b_tbl:
	.byte	FILE_ID_MARIO
	.byte	FILE_ID_OIWAI_1
	.byte	FILE_ID_NULL
; ----------------
	.export	disk_load_mario_b
disk_load_mario_b:
	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	: ; while () {
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id_b
		.addr	disk_load_mario_b_tbl
		beq	:+ ; if () {
			jsr	lib_disk_error
			jmp	:-
		; } else break;
	: ; }

	jsr	kt_name_disp_load

	jsr	lib_disp_vblk_on

	ldy	#MIRROR_MODE_H
	sty	kt_reload_req
	jmp	lib_fds_mirror_select
; ----------------
	.assert	(MIRROR_MODE_H=1)\
	,error\
	,"MIRROR_MODE_H value assumed"
; ----------------------------------------------------------------------
disk_load_slot_tbl:
	.byte	FILE_ID_SROT
	.byte	FILE_ID_CGE_OBJ
	.byte	FILE_ID_CGE_SROT
	.byte	FILE_ID_NULL
; ----------------------------------------------------------------------
	.export	disk_reload_title
disk_reload_title:
	jsr	lib_disp_vblk_on

	: ; while () {
		jsr	lib_core_loop
		lda	FDS_DISK_SR
		lsr	a
		bcc	:-
	; }

	: ; while () {
		jsr	lib_core_loop
		lda	FDS_DISK_SR
		lsr	a
		bcs	:-
	; }

	lda	#kt_fds_music_base::null
	sta	kt_apu_music_base_req_b

	jsr	lib_disp_objblk_on
	jsr	lib_disp_vblk_off

	: ; while () {
		jsr	fdsbios_filetbl_load
		.addr	disk_header_id
		.addr	disk_reload_title_tbl
		beq	:+ ; if () {
			jsr	lib_disk_error
			jmp	:-
		; } else break;
	: ; }

	ldy	#MIRROR_MODE_H
	jsr	lib_fds_mirror_select

	jsr	lib_disp_vblk_on

	lda	#kt_modes::title_render
	sta	kt_mario_running
	sta	kt_mode

	ldx	#PAGE_SIZE-1
	txs
	jmp	start_loop
; ----------------
	.assert	(kt_modes::title_render=0)\
	,error\
	,"kt_modes 0 assumed"
; ----------------------------------
	.export	disk_header_id
disk_header_id:
	.byte	FDS_VENDOR_NINTENDO
	.byte	"KMA"
	.byte	"R"
	.byte	0

	.byte	0

	.byte	0
	.byte	0
	.byte	0

	.export	disk_header_id_b
disk_header_id_b:
	.byte	FDS_VENDOR_NINTENDO
	.byte	"KMA"
	.byte	"R"
	.byte	0

	.byte	1

	.byte	0
	.byte	0
	.byte	0
; ----------------
disk_reload_title_tbl:
	.byte	FILE_ID_TITLE
	.byte	FILE_ID_NULL
; ----------------------------------------------------------------------
	.export	disk_header_scor
disk_header_scor:
	.byte	FILE_ID_SCOR
	.byte	"SCOR    "
	.addr	kt_scor
	.word	kt_scor_end-kt_scor
	.byte	fds_file_type::prg

	.addr	kt_scor
	.byte	0

disk_load_mario_tbl:
	.byte	FILE_ID_MARIO
	.byte	FILE_ID_OIWAI_1
	.byte	FILE_ID_SCOR
	.byte	FILE_ID_NULL
