.include	"sys/fds.i"

.include	"const.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; nmi_displist_write_fds_a - write from NMI ball loader display list buffer
	.export	nmi_displist_write_load_c
nmi_displist_write_load_c:
	ldy	nmi_buffer_ptr_load_c
	beq	:++ ; if (nmi_buffer_ptr_load_c != null) {
		dey
		tya
		asl	a
		tay
		lda	nmi_addrs_kt_load_c, y
		sta	:+
		lda	nmi_addrs_kt_load_c+1, y
		sta	1+(:+)
		jsr	fdsbios_ppu_displist_write
		: .addr	0
	
		lda	#nmi_addr_load_c::null
		sta	nmi_buffer_ptr_load_c
	: ; }

	rts
