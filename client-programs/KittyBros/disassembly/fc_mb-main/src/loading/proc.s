.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"fileids.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"
.include	"sound.i"
.include	"loading.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_load_screen_proc_do - transfer to the appropriate load screen
	.export	kt_load_screen_proc_do
kt_load_screen_proc_do:
	ldy	kt_load_screen_id
	bne	:+ ; if (load_screen_id == 0) {
		jmp	load_screen_a_proc
	: dey
	bne	:+ ; } else if (load_screen_id == 1) {
		jmp	load_screen_b_proc
	: ; } else {
		jmp	load_screen_c_proc
	; }
; ----------------
	.export	kt_load_screen_mode
	.export	kt_load_screen_a_nmi_ptr
	.export	kt_load_screen_a_wait_count
	.export	kt_load_screen_obj_idx
	.export	kt_load_screen_step
kt_load_screen_mode:		.byte	0
kt_load_screen_a_nmi_ptr:	.byte	nmi_addr_kt_b::null
kt_load_screen_a_wait_count:	.byte	0
kt_load_screen_obj_idx:		.byte	0
kt_load_screen_step:		.byte	0
