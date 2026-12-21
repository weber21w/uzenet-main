.include	"sys/fds.i"

.segment	"PR_SIDEA_CODE"

.if	.defined(OG_PAD)
	.res	5, $FF
.endif	; OG_PAD

; ----------------------------------------------------------------------
; kt_proc_req - request return to standard processing
	.export	kt_proc_req
kt_proc_req:
	lda	#fds_nmimode::game_vec_2
	sta	FDS_STACK_NMIMODE
	lda	#0
	sta	kt_reload_req
	jmp	start_loop
