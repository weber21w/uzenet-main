.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_lsr_fds - variable right-shift table
	.export	lib_lsr_4_fds, lib_asl_4_fds
lib_lsr_6_fds:	lsr	a
lib_lsr_5_fds:	lsr	a
lib_lsr_4_fds:	lsr	a
lib_lsr_3_fds:	lsr	a
lib_lsr_2_fds:	lsr	a
lib_lsr_1_fds:	lsr	a
	rts
; ----------------------------------------------------------------------
; lib_asl_fds - variable left-shift table
	.export	lib_asl_4_fds
lib_asl_5_fds:	asl	a
lib_asl_4_fds:	asl	a
lib_asl_3_fds:	asl	a
lib_asl_2_fds:	asl	a
lib_asl_1_fds:	asl	a
	rts
