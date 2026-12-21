.include	"sys/cpu.i"

.include	"joypad.i"
.include	"const.i"
.include	"actor.i"

.linecont	+

	.export	cutscene_enemy_scripts
cutscene_enemy_scripts:
	.addr	cutscene_enemy_script_shellcreeper
	.addr	cutscene_enemy_script_sidestepper
	.addr	cutscene_enemy_script_fighterfly
	.addr	cutscene_enemy_script_slipice
cutscene_enemy_scripts_end:
	.assert	(((cutscene_enemy_scripts_end-cutscene_enemy_scripts)/WORD_SIZE)=actor_enemies::ext_count)\
	,error\
	,"cutscene_enemy_scripts mis-sized"

cutscene_enemy_script_shellcreeper:
	.byte	joypad_button::none,	112
	.byte	joypad_button::face_a,	60
	.byte	joypad_button::left,	24
	.byte	joypad_button::none,	88
	.byte	joypad_button::face_a,	48
	.byte	joypad_button::left,	72
	.byte	joypad_button::right,	24
	.byte	joypad_button::face_a,	23
	.byte	joypad_button::right,	64
	.byte	LIST_END

cutscene_enemy_script_sidestepper:
	.byte	joypad_button::none,	116
	.byte	joypad_button::face_a,	32
	.byte	joypad_button::left,	32
	.byte	joypad_button::none,	36
	.byte	joypad_button::face_a,	48
	.byte	joypad_button::left,	64
	.byte	joypad_button::right,	16
	.byte	joypad_button::face_a,	16
	.byte	joypad_button::right,	64
	.byte	LIST_END

cutscene_enemy_script_fighterfly:
	.byte	joypad_button::none,	92
	.byte	joypad_button::face_a,	48
	.byte	joypad_button::left,	16
	.byte	joypad_button::none,	52
	.byte	joypad_button::face_a,	48
	.byte	joypad_button::left,	72
	.byte	joypad_button::right,	16
	.byte	joypad_button::face_a,	26
	.byte	joypad_button::right,	64
	.byte	LIST_END

cutscene_enemy_script_slipice:
	.byte	joypad_button::none,	8
	.byte	joypad_button::right,	63
	.byte	joypad_button::right,	1
	.byte	joypad_button::face_a,	48
	.byte	joypad_button::left,	4
	.byte	joypad_button::none,	52
	.byte	joypad_button::none,	128
	.byte	LIST_END
