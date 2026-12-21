.include	"sys/cpu.i"
.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"slot.i"
.include	"fileids.i"
.include	"chr_ext.i"
.include	"charmap.slot.i"
.include	"sound.i"

.linecont	+

.segment	"PRG_SLOT_CODE"

; ----------------------------------------------------------------------
        .export kt_slot_actor_id
kt_slot_actor_id:	.byte	(OBJ_SIZE*0)

        .export kt_slot_actor_data_a, kt_slot_actor_data_a_end
	.export	kt_slot_actor_counter
	.export	kt_slot_actor_proc_id
kt_slot_actor_data_a:
kt_slot_actor_counter:
kt_slot_actor_proc_id:	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
kt_slot_actor_timer:	.byte	0
kt_slot_actor_data_a_end:

        .export kt_slot_actor_post_step_timers
kt_slot_actor_post_step_timers:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0

        .export kt_slot_actor_ani_frame, kt_slot_actor_data_b_end
kt_slot_actor_ani_frame:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0

        .export kt_slot_actor_ani_frame_spec
kt_slot_actor_ani_frame_spec:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0

kt_slot_actor_veloc_y_id:	.byte	0
kt_slot_actor_proc_state:	.byte	0
kt_slot_actor_data_b_end:

kt_slot_actor_proc_ids:
	.byte	kt_slot_actor_proc::short_shellcreeper_a_write
	.byte	kt_slot_actor_proc::short_shellcreeper_b_write
	.byte	kt_slot_actor_proc::short_shellcreeper_cde_write
	.byte	kt_slot_actor_proc::short_shellcreeper_f_write
	.byte	kt_slot_actor_proc::short_shellcreeper_h_write
	.byte	kt_slot_actor_proc::shellcreeper_a_write
	.byte	kt_slot_actor_proc::shellcreeper_b_write

	.byte	kt_slot_actor_proc::music_a
	.byte	kt_slot_actor_proc::actor_pos_y_sub
	.byte	kt_slot_actor_proc::actor_pos_y_add
	.byte	kt_slot_actor_proc::actor_veloc_y_graph_lower
	.byte	kt_slot_actor_proc::actor_pos_y_sub
	.byte	kt_slot_actor_proc::actor_do_vflip
	.byte	kt_slot_actor_proc::actor_pos_y_add
	.byte	kt_slot_actor_proc::short_shellcreeper_abc_write
	.byte	kt_slot_actor_proc::shellcreeper_flipped_write
	.byte	kt_slot_actor_proc::short_shellcreeper_g_write
	.byte	kt_slot_actor_proc::short_shellcreeper_i_write
	.byte	kt_slot_actor_proc::actor_pos_y_add4

	.byte	kt_slot_actor_proc::music_b
	.byte	kt_slot_actor_proc::splash_a
	.byte	kt_slot_actor_proc::splash_b
	.byte	kt_slot_actor_proc::splash_c
	.byte	kt_slot_actor_proc::splash_d
	.byte	kt_slot_actor_proc::none
	.byte	kt_slot_actor_proc::null

kt_slot_actor_proc_timers:
	.byte	7
	.byte	7
	.byte	88
	.byte	16
	.byte	16
	.byte	5
	.byte	0
	.byte	1
	.byte	12
	.byte	12
	.byte	0
	.byte	9
	.byte	0
	.byte	9
	.byte	86
	.byte	2
	.byte	16
	.byte	8
	.byte	8
	.byte	1
	.byte	2
	.byte	5
	.byte	3
	.byte	16
	.byte	0
; ----------------
; kt_slot_actor_proc - process actors
        .export kt_slot_actor_proc
kt_slot_actor_proc:
	lda	kt_slot_actor_proc_id
	beq	:+++ ; if (prod_id > 0) {
		dec	kt_slot_actor_timer
		bne	:++ ; if (--timer == 0) {
		: ; for () {
			ldy	kt_slot_actor_proc_state
			lda	kt_slot_actor_proc_ids, y
			sta	kt_slot_actor_proc_id

			lda	kt_slot_actor_proc_id
			beq	:+++ ; if (proc_id > 0) {
				; if (timer != 0) {
					lda	kt_slot_actor_proc_timers, y
					sta	kt_slot_actor_timer
					inc	kt_slot_actor_proc_state
				: ; }
                        ; }

			jsr	kt_slot_actor_render

			lda	kt_slot_actor_timer
			beq	:--
		; }
	: ; }

	; if () {
		rts
	: ; } else {
		lda	#1
		sta	kt_slot_actors_done
		rts
	; }
; ----------------------------------------------------------------------
; kt_slot_actor_render - render actors and perform actions
kt_slot_actor_render:
	ldy	kt_slot_actor_proc_id
	dey
	tya
	jsr	fdsbios_tbljmp
	.export	kt_slot_actor_render_tbl
	.export	kt_slot_actor_render_vec_00
	.export	kt_slot_actor_render_vec_01
	.export	kt_slot_actor_render_vec_02
	.export	kt_slot_actor_render_vec_03
	.export	kt_slot_actor_render_vec_04
	.export	kt_slot_actor_render_vec_05
	.export	kt_slot_actor_render_vec_06
	.export	kt_slot_actor_render_vec_07
	.export	kt_slot_actor_render_vec_08
	.export	kt_slot_actor_render_vec_09
	.export	kt_slot_actor_render_vec_0A
	.export	kt_slot_actor_render_vec_0B
	.export	kt_slot_actor_render_vec_0C
	.export	kt_slot_actor_render_vec_0D
	.export	kt_slot_actor_render_vec_0E
	.export	kt_slot_actor_render_vec_0F
	.export	kt_slot_actor_render_vec_10
	.export	kt_slot_actor_render_vec_11
	.export	kt_slot_actor_render_vec_12
	.export	kt_slot_actor_render_vec_13
	.export	kt_slot_actor_render_vec_14
	.export	kt_slot_actor_render_vec_15
	.export	kt_slot_actor_render_vec_16
kt_slot_actor_render_tbl:
kt_slot_actor_render_vec_00:	.addr	kt_slot_short_shellcreeper_ab_write
kt_slot_actor_render_vec_01:	.addr	kt_slot_short_shellcreeper_ab_write
kt_slot_actor_render_vec_02:	.addr	kt_slot_short_shellcreeper_cde_write
kt_slot_actor_render_vec_03:	.addr	kt_slot_short_shellcreeper_f_write
kt_slot_actor_render_vec_04:	.addr	kt_slot_short_shellcreeper_h_write
kt_slot_actor_render_vec_05:	.addr	kt_slot_shellcreeper_a_write
kt_slot_actor_render_vec_06:	.addr	kt_slot_shellcreeper_b_write
kt_slot_actor_render_vec_07:	.addr	kt_slot_actor_pos_y_sub
kt_slot_actor_render_vec_08:	.addr	kt_slot_actor_pos_y_add
kt_slot_actor_render_vec_09:	.addr	kt_slot_short_shellcreeper_abc_write
kt_slot_actor_render_vec_0A:	.addr	kt_slot_actor_pos_y_add4
kt_slot_actor_render_vec_0B:	.addr	kt_slot_actor_veloc_y_graph_lower
kt_slot_actor_render_vec_0C:	.addr	kt_slot_actor_do_vflip
kt_slot_actor_render_vec_0D:	.addr	kt_slot_shellcreeper_flipped_write
kt_slot_actor_render_vec_0E:	.addr	kt_slot_short_shellcreeper_g_write
kt_slot_actor_render_vec_0F:	.addr	kt_slot_short_shellcreeper_i_write
kt_slot_actor_render_vec_10:	.addr	kt_slot_splash_a_do
kt_slot_actor_render_vec_11:	.addr	kt_slot_splash_b_do
kt_slot_actor_render_vec_12:	.addr	kt_slot_splash_c_do
kt_slot_actor_render_vec_13:	.addr	kt_slot_splash_d_do
kt_slot_actor_render_vec_14:	.addr	kt_slot_actor_rts
kt_slot_actor_render_vec_15:	.addr	kt_slot_actors_music_a
kt_slot_actor_render_vec_16:	.addr	kt_slot_actors_sfx_pulse_1_silence
kt_slot_actor_render_tbl_end:
	.assert	(((kt_slot_actor_render_tbl_end-kt_slot_actor_render_tbl)/WORD_SIZE)=kt_slot_actor_proc::count)\
	,error\
	,"kt_slot_actor_render_tbl mis-sized"
; ----------------------------------------------------------------------
; kt_slot_actor_veloc_y_graph_lower - progress lower in the velocity graph
kt_slot_actor_veloc_y_graph_lower:
	lda	#4
	sta	kt_slot_actor_veloc_y_id

kt_slot_actor_rts:
	rts
; ----------------------------------------------------------------------
; kt_slot_actor_do_vflip - vertically flip actor
kt_slot_actor_do_vflip:
	lda	#obj_attr::v_flip|obj_attr::color1
	sta	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))+OBJ_ATTR
	rts
; ----------------------------------------------------------------------
; kt_slot_actors_music_a - audio cue A
kt_slot_actors_music_a:
	lda	#kt_fds_sfx_wave::no_0A
	sta	kt_apu_sfx_wave_req_b
	rts
; ----------------------------------------------------------------------
; kt_slot_actors_music_silence - silence pulse 1 sfx
kt_slot_actors_sfx_pulse_1_silence:
	lda	#kt_fds_sfx_pulse_1::none
	sta	kt_apu_sfx_pulse_1_req_b
	rts
; ----------------------------------------------------------------------
kt_slot_short_shellcreepers_ab:
	.addr	kt_slot_shortlist_shellcreeper_a
	.addr	kt_slot_shortlist_shellcreeper_b
; ----------------
; kt_slot_short_shellcreeper_ab_write - write shellcreepers A/B shortlist
kt_slot_short_shellcreeper_ab_write:
	ldy	kt_slot_actor_proc_id
	dey
	tya
	asl	a
	tay
	lda	kt_slot_short_shellcreepers_ab, y
	sta	lib_oam_list_ptr
	lda	kt_slot_short_shellcreepers_ab+1, y
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_D
	jsr	kt_slot_oam_chr_shortlist_set
	rts
; ----------------------------------------------------------------------
kt_slot_short_shellcreepers_cde:
	.addr	kt_slot_shortlist_shellcreeper_c
	.addr	kt_slot_shortlist_shellcreeper_d
	.addr	kt_slot_shortlist_shellcreeper_e
; ----------------
; kt_slot_short_shellcreeper_cde_write - write shellcreepers C/D/E shortlist
kt_slot_short_shellcreeper_cde_write:
	lda	kt_slot_actor_timer
	and	#MOD_2
	beq	:+ ; if ((timer % 2)) {
		lda	kt_slot_actor_ani_frame
		asl	a
		tay
		lda	kt_slot_short_shellcreepers_cde, y
		sta	lib_oam_list_ptr
		lda	kt_slot_short_shellcreepers_cde+1, y
		sta	lib_oam_list_ptr+1
		ldx	#OAM_PTR_D
		jsr	kt_slot_oam_chr_shortlist_set

		inc	kt_slot_actor_ani_frame
		lda	kt_slot_actor_ani_frame
		cmp	#3
		bne	:+ ; if (++kt_slot_actor_ani_frame == 3) {
			lda	#0
			sta	kt_slot_actor_ani_frame
		; }
	: ; }

	ldx	#OAM_PTR_D
	jsr	kt_slot_obj_pos_x_dec
	rts
; ----------------------------------------------------------------------
kt_slot_short_shellcreepers_abc:
	.addr	kt_slot_shortlist_shellcreeper_spec_a
	.addr	kt_slot_shortlist_shellcreeper_spec_b
	.addr	kt_slot_shortlist_shellcreeper_spec_c
; ----------------
; kt_slot_short_shellcreeper_abc_write - write shellcreepers A/B/C shortlist
kt_slot_short_shellcreeper_abc_write:
	lda	kt_slot_actor_timer
	and	#MOD_2
	beq	:+ ; if ((timer % 2)) {
		lda	kt_slot_actor_ani_frame_spec
		asl	a
		tay
		lda	kt_slot_short_shellcreepers_abc, y
		sta	lib_oam_list_ptr
		lda	kt_slot_short_shellcreepers_abc+1, y
		sta	lib_oam_list_ptr+1
		ldx	#OAM_PTR_D
		jsr	kt_slot_oam_chr_shortlist_set

		inc	kt_slot_actor_ani_frame_spec
		lda	kt_slot_actor_ani_frame_spec
		cmp	#3
		bne	:+ ; if (++kt_slot_actor_ani_frame == 3) {
			lda	#0
			sta	kt_slot_actor_ani_frame_spec
		; }
	: ; }

	ldx	#OAM_PTR_D
	jsr	kt_slot_obj_pos_x_inc
	rts
; ----------------------------------------------------------------------
; kt_slot_short_shellcreeper_f_write - write the shellcreeper f shortlist
kt_slot_short_shellcreeper_f_write:
	lda	#<kt_slot_shortlist_shellcreeper_f
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_shellcreeper_f
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_D
	jsr	kt_slot_oam_chr_shortlist_set
	rts
; ----------------------------------------------------------------------
; kt_slot_short_shellcreeper_g_write - write the shellcreeper g shortlist
kt_slot_short_shellcreeper_g_write:
	lda	#<kt_slot_shortlist_shellcreeper_g
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_shellcreeper_g
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_D
	jsr	kt_slot_oam_chr_shortlist_set
	rts
; ----------------------------------------------------------------------
; kt_slot_short_shellcreeper_h_write - write the shellcreeper h shortlist
kt_slot_short_shellcreeper_h_write:
	lda	#<kt_slot_shortlist_shellcreeper_h
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_shellcreeper_h
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_D
	jsr	kt_slot_oam_chr_shortlist_set
	rts
; ----------------------------------------------------------------------
; kt_slot_short_shellcreeper_i_write - write the shellcreeper i shortlist
kt_slot_short_shellcreeper_i_write:
	lda	#<kt_slot_shortlist_shellcreeper_i
	sta	lib_oam_list_ptr
	lda	#>kt_slot_shortlist_shellcreeper_i
	sta	lib_oam_list_ptr+1
	ldx	#OAM_PTR_D
	jsr	kt_slot_oam_chr_shortlist_set
	rts
; ----------------------------------------------------------------------
; kt_slot_shellcreeper_b_write - write the shellcreeper a object
kt_slot_shellcreeper_a_write:
	lda	#<kt_slot_oam_shellcreeper_a
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_shellcreeper_a
	sta	lib_oam_list_ptr+1
	ldy	#OAM_PTR_D
	jsr	lib_oam_list_write
	rts
; ----------------------------------------------------------------------
kt_slot_actor_basic_veloc_y_graph:
	.byte	4
	.byte	3
	.byte	3
	.byte	3
	.byte	2
	.byte	2
	.byte	2
	.byte	1
	.byte	1
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
; ----------------
; kt_slot_actor_basic_pos_y_sub - move forward and up
kt_slot_actor_pos_y_sub:
	inc	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))+OBJ_POS_H
	inc	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_H
	ldy	kt_slot_actor_veloc_y_id
	lda	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_V
	sec
	sbc	kt_slot_actor_basic_veloc_y_graph, y
	sta	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_V
	inc	kt_slot_actor_veloc_y_id
	rts
; ----------------------------------------------------------------------
; kt_slot_actor_basic_pos_y_add - move forward and down
kt_slot_actor_pos_y_add:
	inc	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_H
	inc	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_H
	dec	kt_slot_actor_veloc_y_id
	ldy	kt_slot_actor_veloc_y_id
	lda	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_V
	clc
	adc	kt_slot_actor_basic_veloc_y_graph, y
	sta	oam_buffer+(OAM_PTR_D+(OBJ_SIZE*4))++OBJ_POS_V
	rts
; ----------------------------------------------------------------------
; kt_slot_shellcreeper_b_write - write the shellcreeper b object
kt_slot_shellcreeper_b_write:
	lda	#<kt_slot_oam_shellcreeper_b
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_shellcreeper_b
	sta	lib_oam_list_ptr+1
	ldy	#OAM_PTR_D
	jsr	lib_oam_list_write
	rts
; ----------------------------------------------------------------------
; kt_slot_shellcreeper_flipped_write - write the shellcreeper flipped object
kt_slot_shellcreeper_flipped_write:
	lda	#<kt_slot_oam_shellcreeper_flipped
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_shellcreeper_flipped
	sta	lib_oam_list_ptr+1
	ldy	#OAM_PTR_D
	jsr	lib_oam_list_write
	rts
; ----------------------------------------------------------------------
; kt_slot_obj_pos_y_add4 - add 4 to vertical (Y) position
kt_slot_actor_pos_y_add4:
	lda	#4
	ldx	#OAM_PTR_D
	jsr	kt_slot_obj_pos_y_add
	rts
; ----------------------------------------------------------------------
; kt_slot_splash_a_do - animate splash frame a
kt_slot_splash_a_do:
	lda	#<kt_slot_oam_splash_a
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_splash_a
	sta	lib_oam_list_ptr+1
	jmp	kt_slot_splash_write
; ----------------------------------------------------------------------
; kt_slot_splash_b_do - animate splash frame b
kt_slot_splash_b_do:
	lda	#<kt_slot_oam_splash_b
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_splash_b
	sta	lib_oam_list_ptr+1
	jmp	kt_slot_splash_write
; ----------------------------------------------------------------------
; kt_slot_splash_c_do - animate splash frame c
kt_slot_splash_c_do:
	lda	#<kt_slot_oam_splash_c
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_splash_c
	sta	lib_oam_list_ptr+1
	jmp	kt_slot_splash_write
; ----------------------------------------------------------------------
; kt_slot_splash_d_do - animate splash frame d
kt_slot_splash_d_do:
	lda	#<kt_slot_oam_splash_d
	sta	lib_oam_list_ptr
	lda	#>kt_slot_oam_splash_d
	sta	lib_oam_list_ptr+1
; ----------------
kt_slot_splash_write:
	ldy	#OAM_PTR_D
	jsr	lib_oam_list_write
	rts
; ----------------------------------------------------------------------
; kt_slot_actor_post_step - step secondary actor routines
        .export kt_slot_actor_post_step
kt_slot_actor_post_step:
	dec	kt_slot_actor_post_step_timers
	beq	:+
	jmp	kt_slot_actor_post_step_rts
	: ; if (--timer > 0) {
		lda	kt_slot_actor_counter
		cmp	#12
		bcs	:+; if (proc_id < 12) {
			jsr	kt_slot_actor_player_ani
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#13
		bcs	:+ ; } else if (proc_id < 13) {
			jsr	kt_slot_actor_player_hold_render
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#21
		bcs	:+ ; } else if (proc_id < 21) {
			jsr	kt_slot_actor_veloc_y_neg
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#30
		bcs	:+ ; } else if (proc_id < 30) {
			jsr	kt_slot_actor_veloc_y_pos
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#42
		bcs	:+ ; } else if (proc_id < 42) {
			jsr	kt_slot_actor_player_ani
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#43
		bcs	:+ ; } else if (proc_id < 43) {
			jsr	kt_slot_actor_player_hold_render
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#51
		bcs	:+ ; } else if (proc_id < 51) {
			jsr	kt_slot_actor_veloc_y_neg
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#60
		bcs	:+ ; } else if (proc_id < 60) {
			jsr	kt_slot_actor_veloc_y_pos
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#78
		bcs	:+ ; } else if (proc_id < 78) {
			jsr	kt_slot_actor_player_ani
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#79
		bcs	:+ ; } else if (proc_id < 79) {
			jsr	kt_slot_actor_player_hold_render
			inc	kt_slot_actor_counter
		: cmp	#87
		bcs	:+ ; } else? if (proc_id < 87) {
			jsr	kt_slot_actor_veloc_y_neg
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#96
		bcs	:+ ; } else if (proc_id < 96) {
			jsr	kt_slot_actor_veloc_y_pos
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#106
		bcs	:+ ; } else if (proc_id < 106) {
			jsr	kt_slot_actor_veloc_y_neg
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#115
		bcs	:+ ; } else if (proc_id < 115) {
			jsr	kt_slot_actor_veloc_y_pos
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#116
		bcs	:+ ; } else if (proc_id < 116) {
			lda	#0
			sta	kt_slot_actor_ani_frame
		: cmp	#126
		bcs	:+ ; } else? if (proc_id < 126) {
			jsr	kt_slot_actor_veloc_y_neg
			inc	kt_slot_actor_counter
		jmp	kt_slot_actor_post_step_rts
		: cmp	#137
		bcs	:+ ; } else if (proc_id < 137) {
			jsr	kt_slot_actor_veloc_y_pos
			inc	kt_slot_actor_counter

			jsr	kt_slot_actor_clip
		; }
	: ; }

kt_slot_actor_post_step_rts:	rts
; ----------------------------------------------------------------------
; kt_slot_actor_clip - clip half of actor
kt_slot_actor_clip:
	lda	kt_slot_actor_id
	clc
	adc	#(OBJ_SIZE*1)
	tay
	lda	#OAM_INIT_SCANLINE
	sta	oam_buffer+OBJ_POS_V, y
	tya
	adc	#(OBJ_SIZE*2)
	tay
	lda	#OAM_INIT_SCANLINE
	sta	oam_buffer+OBJ_POS_V, y
	tya
	adc	#(OBJ_SIZE*2)
	tay
	lda	#OAM_INIT_SCANLINE
	sta	oam_buffer+OBJ_POS_V, y
	rts
; ----------------------------------------------------------------------
kt_slot_player_ani_steps:
	.addr	kt_slot_chr_player_step_a
	.addr	kt_slot_chr_player_step_b
	.addr	kt_slot_chr_player_step_mid
; ----------------
; kt_slot_actor_player_ani - perform player animation
kt_slot_actor_player_ani:
	lda	kt_slot_actor_ani_frame
	cmp	#2
	bne	:+ ; if (kt_slot_actor_ani_frame++ == 2) {
		lda	#<-1
		sta	kt_slot_actor_ani_frame
	: ; }
	inc	kt_slot_actor_ani_frame
	lda	kt_slot_actor_ani_frame
	asl	a
	tay
	lda	kt_slot_player_ani_steps, y
	sta	lib_oam_list_ptr
	lda	kt_slot_player_ani_steps+1, y
	sta	lib_oam_list_ptr+1
	ldx	kt_slot_actor_id
	jsr	kt_slot_obj_player_chr_set

	ldx	kt_slot_actor_id
	jsr	kt_slot_obj_pos_x_inc
	lda	#1
	sta	kt_slot_actor_post_step_timers+0
	rts
; ----------------------------------------------------------------------
kt_slot_actor_hold_veloc_y_graph:
	.byte	11
	.byte	8
	.byte	6
	.byte	4
	.byte	3
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
; ----------------
; kt_slot_actor_player_hold_render - render player holding graphic
kt_slot_actor_player_hold_render:
	lda	#<kt_slot_chr_player_hold_on
	sta	lib_oam_list_ptr
	lda	#>kt_slot_chr_player_hold_on
	sta	lib_oam_list_ptr+1
	ldx	kt_slot_actor_id
	jsr	kt_slot_obj_player_chr_set

; kt_slot_actor_veloc_y_neg - apply negative vertical (Y) velocity graph
kt_slot_actor_veloc_y_neg:
	ldy	kt_slot_actor_ani_frame_spec
	lda	kt_slot_actor_hold_veloc_y_graph, y
	ldx	kt_slot_actor_id
	jsr	kt_slot_obj_pos_y_sub
	inc	kt_slot_actor_ani_frame_spec
	jmp	kt_slot_actor_veloc_x_do
; ----------------------------------------------------------------------
; kt_slot_actor_veloc_y_pos - apply positive vertical (Y) velocity graph
kt_slot_actor_veloc_y_pos:
	dec	kt_slot_actor_ani_frame_spec
	ldy	kt_slot_actor_ani_frame_spec
	lda	kt_slot_actor_hold_veloc_y_graph, y
	ldx	kt_slot_actor_id
	jsr	kt_slot_obj_pos_y_add

kt_slot_actor_veloc_x_do:
	ldx	kt_slot_actor_id
	jsr	kt_slot_obj_pos_x_inc
	lda	#2
	sta	kt_slot_actor_post_step_timers+0
	rts
; ----------------------------------------------------------------------
; kt_slot_obj_player_chr_set - setup player sprite
kt_slot_obj_player_chr_set:
	ldy	#0
	: ; for (entry of oam_list) {
		inx
		lda	(lib_oam_list_ptr), y
		sta	oam_buffer+OBJ_CHR_NO-1, x
		iny
		inx
		inx
		inx
		cpy	#6
		bne	:-
	; }

	rts
