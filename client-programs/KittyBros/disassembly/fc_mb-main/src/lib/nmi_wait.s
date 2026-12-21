.include	"mem.i"

; ----------------------------------------------------------------------
; nmi_wait - wait for the next NMI
	.export nmi_wait, nmi_wait_rts
nmi_wait:
	lda	#0
	sta	nmi_done
	nop
	: ; while (!nmi_done) {
		lda	nmi_done
		beq	:-
	; }

nmi_wait_rts:
	rts
