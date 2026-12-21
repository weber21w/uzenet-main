.ifndef	MEM_I
MEM_I	= 1

.include	"sys/apu.i"

.if	.defined(FDS)
.include	"sys/fds.i"
.endif	; FDS

.include	"const.i"

.linecont	+

zp_work			= $00
zp_tbl_00		= $00
zp_byte_00		= $00
zp_addr_00		= $00
zp_byte_01		= $01
zp_byte_02		= $02
zp_addr_02		= $02
zp_byte_03		= $03
zp_addr_03		= $03
zp_byte_04		= $04
zp_addr_04		= $04
zp_byte_05		= $05
zp_byte_06		= $06
zp_addr_06		= $06
zp_byte_07		= $07
zp_byte_08		= $08
zp_byte_09		= $09
zp_byte_0A		= $0A
zp_byte_0B		= $0B
zp_byte_0C		= $0C
; ----------------------------------
.if	!.defined(FDS)
.if	!.defined(V2)
ppu_ctlr0_b		= zp_byte_09
ppu_ctlr1_b		= zp_byte_0A
pos_x_game		= zp_byte_0B
pos_y_game		= zp_byte_0C
.endif	; !V2
.endif	; !FDS
pos_y_game_base		= $0D
zp_byte_0E		= $0E
zp_addr_0E		= $0E
zp_work_end		= $10
; ----------------------------------
zp_byte_10		= $10
zp_addr_10		= zp_byte_10
zp_byte_11		= $11
; ----------------------------------
course_scenery_offset	= $12
course_scenery_data	= $14
; ----------------------------------
joypad_p1		= $18
joypad_p1h		= $19
joypad_p2		= $1A
joypad_p2h		= $1B
joypad_press		= joypad_p1
joypad_held		= joypad_p1h
; ----------------------------------
zp_byte_1C		= $1C
zp_byte_1D		= $1D
zp_byte_1E		= $1E
zp_byte_1F		= $1F
; ----------------------------------
nmi_ran			= $20
nmi_displist_req	= $21
nmi_req			= $22
nmi_done		= $23
; ----------------------------------
pause_debounce		= $26
fireball_spawn_delay	= $27
; ----------------------------------
title_select_debounce	= $28
title_mode_sel		= $29
; ----------------------------------
timers			= $2A
timer_nmi_tick		= $2A
timers_nmi		= $2B
timers_nmi_end_short	= $2D
timers_nmi_end		= $2F
timer_extra_a		= $2F
timers_end		= $30
; ----------------------------------
title_running		= $30
game_load_prop_idx	= $31
game_platform_type	= $32
; ----------------------------------
course_scenery_idx	= $33
; ----------------------------------
actor_level		= $34
course_actor_offset	= $35
course_actor_data	= $36
; ----------------------------------
player_count		= $39
game_type		= $3A
game_state_b		= $3B
game_palette_req	= $3F
game_state		= $40
game_phase		= $41
course_proc_ran		= $42
game_actor_count	= $43
game_enemy_moving_count	= $44
game_actor_moving_count	= $45
game_last_enemy		= $46
; ----------------------------------
player_data		= $48
player_data_a		= $48
player_lives		= $48
player_lives_a		= $48
player_game_over_load	= $49
player_game_over_load_a	= $49
player_game_over	= $4A
player_game_over_a	= $4A
player_data_b		= $4C
player_lives_b		= $4C
player_game_over_load_b	= $4D
player_game_over_b	= $4E
; ----------------------------------
title_state		= $50
course_clear		= $51
title_demo_counter	= $52
player_one_up_sfx	= $54
; ----------------------------------
demo_joypad_idx_a	= $55
demo_joypad_timer_a	= $56
demo_joypad_idx_b	= $57
demo_joypad_timer_b	= $58
; ----------------------------------
timers_b		= $5A
timers_b_end		= $60
	.assert	((timers_b_end-timers_b)=(timers_end-timers))\
	,error\
	,"timers_b mis-sized"
; ----------------------------------
pow_block_hits		= $70
pow_block_timer		= $71
pow_block_player	= $72
; ----------------------------------
platform_props		= $74
platform_props_a	= $74
platform_props_b	= $79
platform_props_end	= $7E
.if	!.defined(V2)
pal_timing_counter	= $80
.endif	; V2
platform_actor_props	= $83
platform_actor_props_a	= $83
platform_actor_props_b	= $88
platform_actor_props_end = $8D
platform_props_all_end	= $90
; ----------------------------------
score_base		= $90
score_top_neg		= $90
score_top_ab		= $91
score_top_cd		= $92
score_top_ef		= $93
score_counter_base	= $94
score_counter_neg	= $94
score_counter		= $95
score_counter_a		= $95
score_counter_ab	= $95
score_counter_cd	= $96
score_counter_ef	= $97
score_counter_b_neg	= $98
score_counter_b		= $99
score_counter_b_ab	= $99
score_counter_b_cd	= $9A
score_counter_b_ef	= $9B
score_counter_base_end	= $9C
; ----------------------------------
game_score_update_req	= $9D
game_score_update_req_a	= $9D
game_score_update_req_b	= $9E
game_score_update_idx	= $9F
; ----------------------------------
course_scenery_data_b	= $A0
course_scenery_offset_b	= $A2
; ----------------------------------
player_one_up_a		= $AD
player_one_up_b		= $AE
; ----------------------------------
actor_working		= $B0
actor_working_end	= $D0
ACTOR_SIZE		= <(actor_working_end-actor_working)
.if	.defined(FDS)
APU_ZP_BASE	= $D0
.else
APU_ZP_BASE	= $F0
.endif	; FDS
apu_sfx_pulse_1_current	= APU_ZP_BASE+0
apu_sfx_pulse_1_len	= APU_ZP_BASE+1
apu_pulse_1_freq	= APU_ZP_BASE+2
apu_sfx_pulse_2_len	= APU_ZP_BASE+3
apu_pulse_2_freq	= APU_ZP_BASE+4
apu_sfx_timer_len	= APU_ZP_BASE+5
apu_sfx_fire_freq	= APU_ZP_BASE+6
apu_track		= APU_ZP_BASE+7
apu_triangle_offset	= APU_ZP_BASE+9
apu_pulse_1_offset	= APU_ZP_BASE+10
apu_sfx_pulse_2_current	= APU_ZP_BASE+11
apu_req_tbl		= APU_ZP_BASE+12
apu_sfx_triangle_req	= APU_ZP_BASE+12
apu_music_base_req	= APU_ZP_BASE+13
apu_sfx_pulse_2_req	= APU_ZP_BASE+14
apu_sfx_pulse_1_req	= APU_ZP_BASE+15
apu_req_tbl_end		= APU_ZP_BASE+16
APU_ZP_BASE_END		= apu_req_tbl_end
.if	.defined(KT)
kt_apu_sfx_pulse_1_req		= APU_ZP_BASE+0
kt_apu_sfx_wave_req		= APU_ZP_BASE+1
kt_apu_music_base_req		= APU_ZP_BASE+2
kt_apu_sfx_pulse_1_current	= APU_ZP_BASE+3
kt_apu_sfx_wave_current		= APU_ZP_BASE+4
kt_apu_music_base_current	= APU_ZP_BASE+5
kt_apu_track			= APU_ZP_BASE+6
kt_apu_sfx_pulse_1_len		= APU_ZP_BASE+8
kt_apu_sfx_pulse_1_ramp		= APU_ZP_BASE+9
kt_apu_pause			= APU_ZP_BASE+11
kt_apu_pause_toggling		= APU_ZP_BASE+12
kt_apu_pause_last		= APU_ZP_BASE+13
kt_apu_sfx_noise_req		= APU_ZP_BASE+14
kt_apu_sfx_noise_current	= APU_ZP_BASE+15
.endif	; KT
; ----------------------------------
.if	!.defined(FDS)
.if	.defined(V2)
pos_y_game		= $E0
pos_x_game		= $E1
ppu_ctlr1_b		= $E2
ppu_ctlr0_b		= $E3
.endif	; V2
.endif	; !FDS
; ----------------------------------
.if	.defined(FDS)
joypad_p1_b		= FDS_JOYPAD_PRESS_1
joypad_p2_b		= FDS_JOYPAD_PRESS_2
joypad_p1h_b		= FDS_JOYPAD_HOLD_1
joypad_p2h_b		= FDS_JOYPAD_HOLD_2
joypad_press_b		= joypad_p1_b
joypad_held_b		= joypad_p1h_b
fds_disk_ack_b		= FDS_DISK_ACK_B
fds_ctlr_b		= FDS_CTLR_B
fds_ctrl0_b		= FDS_CTRL0_B
pos_y_game		= FDS_PPU_SCC_V_B
pos_x_game		= FDS_PPU_SCC_H_B
ppu_ctlr1_b		= FDS_PPU_CTLR1_B
ppu_ctlr0_b		= FDS_PPU_CTLR0_B
.endif	; FDS
; ----------------------------------
oam_buffer		= $200
; ----------------------------------
actor_player_a		= $300
actor_player_b		= $320
actor_fireball_b	= $340
actor_bonus_coin	= $340
actor_misc		= $360
actor_misc_a		= $360
actor_misc_b		= $380
actor_misc_c		= $3A0
actor_misc_d		= $3C0
actor_misc_e		= $3E0
actor_misc_f		= $400
actor_misc_end		= $420
actor_fireball_a	= $420
; ----------------------------------
platform_actor_count_b	= $4A8
platform_actor_count_b_end = $4AC
platform_actor_count	= $4AC
platform_actor_count_end = $4B0
; ----------------------------------
bonus_mode		= $4B0
bonus_time_hi		= $4B1
bonus_time_mid		= $4B2
bonus_time_lo		= $4B3
bonus_stats_state	= $4B4
bonus_coin_a		= $4B5
bonus_coin_b		= $4B6
bonus_stats_player_state = $4BA
bonus_coin_inv		= $4BB
bonus_coin_total	= $4BC
; ----------------------------------
fireball_a_flag		= $4BE
fireball_b_flag		= $4BF
; ----------------------------------
slipice_allowed		= $4C0
slipice_active		= $4C1
slipice_spawn_timer	= $4C2
slipice_platform_flag	= $4C5
slipice_platform_idx	= $4C6
slipice_platform_update	= $4C7
slipice_platform_data	= $4C8
slipice_platform_timer	= $4CA
slipice_platform_id	= $4CC
slipice_platform_frozen	= $4CD
; ----------------------------------
game_combo_data		= $4D0
game_combo_data_a	= $4D0
game_combo_data_b	= $4D2
game_score_idx		= $4D5
actor_score_timer	= $4D6
actor_score_timer_end	= $4D8
; ----------------------------------
timer_string_a		= $4F0
timer_string_b		= $4F1
; ----------------------------------
fireball_a_spawn_debounce = $4F3
fireball_a_spawn_dir	= $4F5
fireball_a_spawn	= $4F6
; ----------------------------------
fireball_b_spawn_debounce = $4FC
fireball_b_spawn_idx	= $4FD
fireball_b_spawn_idx_mod = $4FE
fireball_b_timer	= $4FF
; ----------------------------------
srand			= $500
srand_end		= $504
; ----------------------------------
ppu_read_buffer		= $520
ppu_read_buffer_a	= $520
ppu_read_buffer_b	= $52D
ppu_read_buffer_bup	= $540
; ----------------------------------
ppu_dlist_offset	= $590
ppu_dlist_data		= $591
; ----------------------------------
actor_col		= $5F7
motion_dir_actor_b	= $5F8
pos_y_quake		= $5F9
ppu_read_buffer_idx	= $5FA
actor_pipe_left		= $5FB
actor_pipe_right	= $5FC
player_do_physics	= $5FD
player_veloc_x_z	= $5FE
player_bounce_timer_b	= $5FF
start_ram_clear_end	= $600
; ----------------------------------
apu_pulse_2_offset	= $682
apu_noise_offset	= $686
apu_note_len_offset	= $68D
apu_pulse_1_note_len_b	= $691
apu_pulse_2_note_len	= $695
apu_pulse_1_note_len	= $696
apu_triangle_note_len	= $698
apu_noise_note_len	= $69A
apu_header_loaded	= $6A2
apu_sfx_player_death_sweep = $6B7
apu_sfx_fireball_len	= $6C0
apu_sfx_step_counter	= $6F0
snd_header_offset	= $6F2
; ----------------------------------
.if	.defined(V2)
game_mem_extra		= $700
actor_v2_buf		= $700
actor_v2_buf_end	= $71C
platform_disp_count	= $720
pal_timing_counter	= $722
cutscene_actor_ani_timer = $723
cutscene_actor_ani_frame = $725
joypad_p1_inv		= $727
fireball_b_despawn_req		= $728
apu_sfx_triangle_req_b	= $729
.if	.defined(KT)
game_mem_extra_end	= $731
.elseif	.defined(CLS)
game_mem_extra_end	= $730
.endif	; KT|CLS
.if	.defined(CLS)
score_cls_wrk		= $730
cutscene_mode		= $734
cutscene_enemy		= $735
cutscene_msg_timer	= $736
cutscene_msg_step	= $737
cutscene_ready		= $738
.endif	; CLS
; ----------------
actor_render_b_oam_idx	= $780
actor_render_b_skip	= $781
actor_render_b_idx	= $782
actor_render_oam_indices_b = $783
game_load_prop_idx_b	= $786
game_phase_b		= $787
kt_name_chr		= $788
kt_name_chr_end		= $7D8
; ----------------
kt_high_score_a_passed	= $7D8
kt_high_score_b_passed	= $7D9
kt_high_score_a_player_id = $7DA
kt_high_score_b_player_id = $7DB
.endif	; V2
; ----------------------------------
.if	.defined(V2)
	.if	!.defined(FDS)
		v2_score_base_b		= $700
		v2_score_base_b_end	= v2_score_base_b+4
	.else
		v2_score_base_b		= $6000
		v2_score_base_b_end	= v2_score_base_b+4
		kt_dev_name_b		= $6100
		kt_dev_name_b_end	= kt_dev_name_b+4

		L6000_c			= $6000
		L6000_c_end		= $6400
	.endif	; FDS
.endif	; V2

.endif	; MEM_I
