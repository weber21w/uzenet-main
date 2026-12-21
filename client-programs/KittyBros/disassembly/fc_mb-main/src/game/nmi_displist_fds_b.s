.include	"sys/fds.i"

.include	"const.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; nmi_buffer_ptr_fds_b - buffer ID for NMI display list write
	.export	nmi_buffer_ptr_fds_b
nmi_buffer_ptr_fds_b:	.byte	nmi_addr_kt_b::null
; ----------------
; nmi_displist_write_fds_b - write from NMI display list buffer
	.export	nmi_displist_write_fds_b
nmi_displist_write_fds_b:
	ldy	nmi_buffer_ptr_fds_b
	beq	:++ ; if (nmi_buffer_ptr_fds_b != null) {
		dey
		tya
		asl	a
		tay
		lda	nmi_addrs_kt_b, y
		sta	:+
		lda	nmi_addrs_kt_b+1, y
		sta	1+(:+)
		jsr	fdsbios_ppu_displist_write
		: .addr	0

		lda	#nmi_addr_kt_b::null
		sta	nmi_buffer_ptr_fds_b
	: ; }
	
	rts
