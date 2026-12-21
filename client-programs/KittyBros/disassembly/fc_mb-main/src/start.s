.include	"sys/ppu.i"
.include	"sys/apu.i"

.if	.defined(FDS)
.include	"sys/fds.i"
.endif	; FDS

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"

.if	!.defined(FDS)
.include	"title.i"
.endif	; FDS

.linecont	+

; ----------------------------------------------------------------------
.if	!.defined(FDS)
.segment	"VECTORS"
; vectors - 6502 entry vectors
vectors:
	.addr	nmi
	.addr	start
	.addr	start
; ----------------------------------------------------------------------
.code
.endif	; !FDS
; ----------------------------------------------------------------------
; start - cold boot
	.export	start
start:
	.if	!.defined(FDS)
		cld

		sei

		: ; while (!PPU_SR.int) {
			lda	PPU_SR
			bpl	:-
		; }

		ldx	#0
		stx	PPU_CTLR0
		stx	PPU_CTLR1

		dex
		txs
	.endif	; !FDS

	ldx	pow_block_hits

	.if	.defined(KT)
		ldy	#<((kt_dev_name_end-kt_dev_name)-1)
		: ; for (entry of kt_dev_name) {
			lda	kt_dev_name, y
			sta	kt_dev_name_b, y
			dey
			bpl	:-
		; }
	.endif	; KT

	.if	.defined(V2)
		ldy	#<((v2_score_base_b_end-v2_score_base_b)-1)
		: ; for (entry of score_base) {
			lda	score_base, y
			sta	v2_score_base_b, y
			dey
			bpl	:-
		; }
	.endif	; V2

	ldy	#>start_ram_clear_end
	sty	start_ram_buffer+1
	ldy	#<start_ram_clear_end
	sty	start_ram_buffer
	.if	!.defined(KT)
		lda	#0
	.else
		tya
	.endif	; !KT
	: ; for (entry of RAM) {
		sta	(start_ram_buffer), y
		dey
		bne	:-
		dec	start_ram_buffer+1
		bpl	:-
	; }

	.if	.defined(CLS)
		lda	score_cls_wrk+0
		cmp	score_cls_ref+0
		bne	:++
		lda	score_cls_wrk+1
		cmp	score_cls_ref+1
		bne	:++
		lda	score_cls_wrk+2
		cmp	score_cls_ref+2
		bne	:++
		lda	score_cls_wrk+3
		cmp	score_cls_ref+3
		bne	:++ ; if (tbl_730 == L9B97) {
			ldy	#<((v2_score_base_b_end-v2_score_base_b)-1)
			: ; for (entry of score_base) {
				lda	v2_score_base_b, y
				sta	score_base, y
				dey
				bpl	:-
			; }
		: ; }

		ldy	#>game_mem_extra
		sty	zp_addr_00+1
		ldy	#<game_mem_extra
		sty	zp_addr_00
		lda	#0
		: ; for (entry of high_page) {
			sta	(zp_addr_00), y
			dey
			bne	:-
		; }

		ldy	#<((v2_score_base_b_end-v2_score_base_b)-1)
		: ; for (entry of L9B97) {
			lda	score_cls_ref, y
			sta	score_cls_wrk, y
			dey
			bpl	:-
		; }
	.endif	; CLS

	.if	!.defined(CLS)
	txa
	bne	:+ ; if (CLS || pow_block_hits == 0) {
	.endif	; !CLS
		ldx	#RAND_SEED
	: ; }
	stx	srand+0

	.if	!.defined(V2)
		jsr	nt_init_bg3
		jsr	oam_init
	.endif	; !V2

	.if	.defined(KT)
		ldy	#<((kt_dev_name_end-kt_dev_name)-1)
		: ; for (entry of kt_shio) {
			lda	kt_shio, y
			sta	kt_dev_name, y
			dey
			bpl	:-
		; }
	.endif	; KT

	.if	.defined(FDS)
		lda	#fds_ctlr::irq_no\
			|fds_ctlr::drive_ready\
			|fds_ctlr::mirror_v\
			|fds_ctlr::io_mode_r\
			|fds_ctlr::transfer_reset\
			|fds_ctlr::motor_on
		sta	FDS_CTLR
		lda	#fds_nmimode::game_vec_1|fds_irqmode::ack_dly
		sta	FDS_STACK_NMIMODE
		sta	FDS_STACK_IRQMODE
		lda	#FDS_RESET_READY
		sta	FDS_STACK_RESET_F
		lda	#FDS_RESET_FIRSTBOOT
		sta	FDS_STACK_RESET_T
	.endif	; FDS

	ldy	#0
	.if	!.defined(FDS)
		sta	PPU_SCC_H_V
		sta	PPU_SCC_H_V
	.else
		sty	PPU_SCC_H_V
		sty	PPU_SCC_H_V
	.endif	; FDS

	.if	!.defined(FDS)
		iny
		sty	title_running
	.endif	; !FDS

	lda	#dmcstatus::noise\
		|dmcstatus::tri\
		|dmcstatus::pulse_2\
		|dmcstatus::pulse_1
	sta	DMCSTATUS

	lda	#ppu_ctlr0::int\
		|ppu_ctlr0::sprite_8\
		|ppu_ctlr0::bg_seg1\
		|ppu_ctlr0::obj_seg0\
		|ppu_ctlr0::inc_1\
		|ppu_ctlr0::bg1
	sta	PPU_CTLR0
	sta	ppu_ctlr0_b
	lda	#ppu_ctlr1::objblk_on\
		|ppu_ctlr1::bgblk_on\
		|ppu_ctlr1::bglblk_off\
		|ppu_ctlr1::objlblk_off\
		|ppu_ctlr1::color
	sta	ppu_ctlr1_b

	: ; for (;;) {
		lda	#0
		sta	nmi_ran

		.if	(!.defined(V2))&&(!.defined(FDS))
		lda	title_running
		beq	:+
		lda	title_state
		cmp	#title_states::proc
		bne	:++
		.endif	; !V2 && !FDS
		: ; if (!title || title.state == proc) {
			jsr	apu_cycle
		: ; }

		jsr	timers_tick
		jsr	main

		lda	#1
		sta	nmi_req

		: ; while (!nmi_ran) {
			lda	nmi_ran
			beq	:+ ; if (nmi_ran) {
				inc	timer_extra_a

				lda	#0
				sta	nmi_req
				jmp	:----
			: ; } else {
				jsr	lib_rand
				jmp	:--
			; }
		; }
	; }
