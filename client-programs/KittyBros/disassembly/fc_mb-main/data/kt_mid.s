.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"chr_ext.i"
.include	"oshirase.i"
.include	"slot.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_nmi_unk
	.export	kt_slot_mode
	.export	kt_reload_req
	.export	lib_text_superscript_3_stage
	.export	kt_work_buffer
	.export	game_palette_req_kt
	.export	kt_load_screen_id
	.export	kt_frame_count
	.export	kt_irq_req
	.export	kt_irq_addr
	.export	kt_irq_timer
	.export	kt_irq_scroll
	.export	nmi_buffer_ptr_load_c
	.export	kt_slot_mode_saveonly_req
kt_nmi_unk:		.byte	0
kt_slot_mode:		.byte	kt_slot_modes::init
kt_reload_req:		.byte	0
lib_text_superscript_3_stage:	.byte	0
kt_work_buffer:		.res	(zp_work_end-zp_work), 0
game_palette_req_kt:	.byte	game_palette_reqs_kt::null
kt_load_screen_id:	.byte	0
kt_frame_count:		.byte	0
kt_irq_req:		.byte	0
kt_irq_addr:		.addr	0
kt_irq_timer:		.word	0
kt_irq_scroll:		.byte	0
nmi_buffer_ptr_load_c:	.byte	nmi_addr_load_c::null
kt_slot_mode_saveonly_req:	.byte	0
; ----------------------------------------------------------------------
	.export	kt_name, kt_name_end
	.export	kt_name_str, kt_name_str_end
	.export	kt_name_a, kt_name_b
	.export	kt_name_a_str, kt_name_b_str
	.export	kt_name_a_str_end, kt_name_b_str_end
	.export	kt_name_a_misc_a
	.export	kt_name_a_misc_b
	.export	kt_name_a_number
	.export	kt_name_a_gender
	.export	kt_name_b_misc_a
	.export	kt_name_b_misc_b
	.export	kt_name_b_number
	.export	kt_name_b_gender
kt_name:
kt_name_a:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_7
kt_name_str:
kt_name_a_str:
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
kt_name_str_end:
kt_name_a_str_end:

kt_name_a_misc_a:	.byte	$FF
kt_name_a_misc_b:	.byte	$FF
kt_name_a_number:	.byte	$FF
kt_name_a_gender:	.byte	NAME_GENDER_X

kt_name_b:
	.dbyt	PPU_VRAM_BG1+PPU_BG_ROW_11+PPU_BG_COL_15
kt_name_b_str:
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
	.byte	chr_oshirase_b::kana_dash
kt_name_b_str_end:

kt_name_b_misc_a:	.byte	$FF
kt_name_b_misc_b:	.byte	$FF
kt_name_b_number:	.byte	$FF
kt_name_b_gender:	.byte	NAME_GENDER_X
kt_name_end:
; ----------------------------------------------------------------------
	.export	srand_b, srand_b_end
srand_b:
	.byte	RAND_SEED, 0, 0, 0
srand_b_end:
; ----------------------------------------------------------------------
	.export	kt_load_screen_req
	.export	lib_title_load_req
kt_load_screen_req:	.byte	0
lib_title_load_req:	.byte	0
; ----------------------------------------------------------------------
	.export	kt_nmi_apu_buffer
	.export	kt_apu_sfx_pulse_1_req_b
	.export	kt_apu_sfx_wave_req_b
	.export	kt_apu_music_base_req_b
	.export	kt_apu_pause_b
kt_nmi_apu_buffer:
kt_apu_sfx_pulse_1_req_b:	.byte	0
kt_apu_sfx_wave_req_b:		.byte	0
kt_apu_music_base_req_b:	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.addr	0
	.byte	0
	.byte	0
	.byte	0
kt_apu_pause_b:	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
