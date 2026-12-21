.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"mem.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; nmi - FDS non-maskable (vertical) interrupt
	.export	nmi_fds
nmi_fds:
	cli
	pha
	txa
	pha
	tya
	pha

	lda	#<oam_buffer
	sta	PPU_OAM_AR
	lda	#>oam_buffer
	sta	OBJ_DMA

	lda	kt_irq_req
	beq	:+ ; if (kt_irq_req) {
		lda	#fds_irqmode::game_vec
		sta	FDS_STACK_IRQMODE

		ldy	#fds_io::sound|fds_timer_ctlr::irq
		sty	FDS_IO_ENABLE
		sty	FDS_TIMER_CTLR
		iny
		sty	FDS_IO_ENABLE

		lda	kt_irq_timer+1
		sta	FDS_TIMER_DATA_HI
		lda	kt_irq_timer
		sta	FDS_TIMER_DATA_LO

		lda	#fds_timer_ctlr::irq
		sta	FDS_TIMER_CTLR
	: ; }

	jsr	nmi_displist_write_load_c
	jsr	nmi_displist_write_fds_b
	jsr	nmi_displist_pal_write_fds

	jsr	lib_text_superscript_3
	jsr	lib_text_superscript_2
	jsr	lib_text_script
	jsr	lib_text_commit

	lda	fds_ctlr_b
	sta	FDS_CTLR

	jsr	ppu_displist_write_scc_h_v_fds
	lda	ppu_ctlr0_b
	sta	PPU_CTLR0
	lda	ppu_ctlr1_b
	sta	PPU_CTLR1

	jsr	lib_joypad_read_wrap

	ldy	#(APU_ZP_BASE_END-APU_ZP_BASE)-1
	: ; for (entry of APU_ZP_BASE) {
		lda	APU_ZP_BASE, y
		ldx	kt_nmi_apu_buffer, y
		sta	kt_nmi_apu_buffer, y
		txa
		sta	APU_ZP_BASE, y
		dey
		bpl	:-
	; }
	jsr	apu_cycle_fds
	ldy	#(APU_ZP_BASE_END-APU_ZP_BASE)-1
	: ; for (entry of APU_ZP_BASE) {
		lda	kt_nmi_apu_buffer, y
		ldx	APU_ZP_BASE, y
		sta	APU_ZP_BASE
		txa
		sta	kt_nmi_apu_buffer, y
		dey
		bpl	:-
	; }

	inc	kt_frame_count
	ldy	#0
	sty	kt_nmi_unk
	iny
	sty	lib_core_nmi_done

	pla
	tay
	pla
	tax
	pla
	rti
; ----------------------------------------------------------------------
; irq - maskable interrupt
	.export	irq
irq:
	pha
	lda	PPU_SR

	lda	kt_irq_addr+1
	sta	PPU_VRAM_AR
	lda	kt_irq_addr
	sta	PPU_VRAM_AR

	lda	ppu_ctlr0_b
	eor	#ppu_ctlr0::bg_parity
	sta	PPU_CTLR0

	lda	kt_irq_scroll
	sta	PPU_SCC_H_V
	sta	PPU_SCC_H_V

	lda	#fds_io::sound|fds_timer_ctlr::irq
	sta	FDS_IO_ENABLE
	sta	FDS_TIMER_CTLR
	lda	#fds_io::sound|fds_io::disk
	sta	FDS_IO_ENABLE
	pla
	rti
