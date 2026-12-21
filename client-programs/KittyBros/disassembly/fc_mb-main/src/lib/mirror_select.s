.include	"sys/fds.i"

.include	"mem.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; lib_fds_mirror_select - select the nametable mirroring mode
	.export	lib_fds_mirror_select
lib_fds_mirror_select:
	dey
	bmi	:+
; ----------------
; lib_fds_mirror_h - set horizontal nametable mirroring mode
	.export	lib_fds_mirror_h
lib_fds_mirror_h:
	; if (LBA0A || --y >= (MIRROR_MODE_H-1)) {
		lda	#fds_ctlr::mask\
			|fds_ctlr::drive_ready\
			|fds_ctlr::mirror_h\
			|fds_ctlr::io_mode_r\
			|fds_ctlr::transfer_reset\
			|fds_ctlr::motor_on
	bne	:++
	: ; } else {
		lda	#fds_ctlr::mask\
			|fds_ctlr::drive_ready\
			|fds_ctlr::mirror_v\
			|fds_ctlr::io_mode_r\
			|fds_ctlr::transfer_reset\
			|fds_ctlr::motor_on
	: ; }
	sta	FDS_CTLR
	sta	fds_ctlr_b
	rts
