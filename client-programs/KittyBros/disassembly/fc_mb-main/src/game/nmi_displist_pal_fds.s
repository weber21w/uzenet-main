.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; nmi_displist_pal_write_fds - write from NMI palette display list buffer
	.export	nmi_displist_pal_write_fds
nmi_displist_pal_write_fds:
	ldy	game_palette_req_kt
	beq	:+ ; if (kt_nmi_buffer_ptr > palette_a) {
		dey
		tya
		asl	a
		tay
		lda	nmi_addrs_pal_kt, y
		ldx	nmi_addrs_pal_kt+1, y

		ldy	#game_palette_reqs_kt::null
		sty	game_palette_req_kt

		sta	nmi_fdslist
		stx	nmi_fdslist+1
		jsr	fdsbios_ppu_displist_write
		nmi_fdslist: .addr	0
	: ; }

	rts
; ----------------------------------------------------------------------
; ppu_displist_write_scc_h_v_fds - update scroll registers
	.export	ppu_displist_write_scc_h_v_fds
ppu_displist_write_scc_h_v_fds:
	pha
	lda	pos_x_game
	sta	PPU_SCC_H_V
	lda	pos_y_game
	sta	PPU_SCC_H_V
	pla
	rts
