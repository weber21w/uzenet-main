.include	"sys/ppu.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; oam_entry_inc - increment an OAM slot
	.export	oam_entry_inc
oam_entry_inc:
	.repeat	OBJ_SIZE
		inx
	.endrep	; OBJ_SIZE
	rts
; ----------------------------------------------------------------------
; oam_entry_dec - decrement an OAM slot
	.export	oam_entry_dec
oam_entry_dec:
	.repeat	OBJ_SIZE
		dex
	.endrep	; OBJ_SIZE
	rts
