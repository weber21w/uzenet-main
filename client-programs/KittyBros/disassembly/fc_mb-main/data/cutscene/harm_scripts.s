.include	"sys/cpu.i"

.include	"const.i"
.include	"actor.i"

.linecont	+

	.export	cutscene_dlist_scripts
	.export	cutscene_dlist_scripts_00
	.export	cutscene_dlist_scripts_01
	.export	cutscene_dlist_scripts_02
	.export	cutscene_dlist_scripts_03
	.export	cutscene_dlist_scripts_04
	.export	cutscene_dlist_scripts_05
	.export	cutscene_dlist_scripts_06
	.export	cutscene_dlist_scripts_07
	.export	cutscene_dlist_scripts_08
	.export	cutscene_dlist_scripts_09
	.export	cutscene_dlist_scripts_0A
	.export	cutscene_dlist_scripts_0B
	.export	cutscene_dlist_scripts_0C
	.export	cutscene_dlist_scripts_0D
	.export	cutscene_dlist_scripts_0E
	.export	cutscene_dlist_scripts_0F
	.export	cutscene_dlist_scripts_10
	.export	cutscene_dlist_scripts_11
	.export	cutscene_dlist_scripts_12
cutscene_dlist_scripts:
cutscene_dlist_scripts_00:	.addr	dlist_cutscene_demonstration
cutscene_dlist_scripts_01:	.addr	dlist_cutscene_jumpup
cutscene_dlist_scripts_02:	.addr	dlist_cutscene_shellcreeper_hit_a
cutscene_dlist_scripts_03:	.addr	dlist_cutscene_enemy_kick_off
cutscene_dlist_scripts_04:	.addr	dlist_cutscene_enemy_upside_down
cutscene_dlist_scripts_05:	.addr	dlist_cutscene_enemy_harm_sidestepper
cutscene_dlist_scripts_06:	.addr	dlist_cutscene_sidestepper_hit_a
cutscene_dlist_scripts_07:	.addr	dlist_cutscene_sidestepper_hit_b
cutscene_dlist_scripts_08:	.addr	dlist_cutscene_enemy_harm_fighterfly
cutscene_dlist_scripts_09:	.addr	dlist_cutscene_fighterfly_hit_a
cutscene_dlist_scripts_0A:	.addr	dlist_cutscene_enemy_harm_slipice
cutscene_dlist_scripts_0B:	.addr	dlist_cutscene_demonstration_blank
cutscene_dlist_scripts_0C:	.addr	dlist_cutscene_jumpup_blank
cutscene_dlist_scripts_0D:	.addr	dlist_cutscene_shellcreeper_hit_a_blank
cutscene_dlist_scripts_0E:	.addr	dlist_cutscene_sidestepper_hit_a_blank
cutscene_dlist_scripts_0F:	.addr	dlist_cutscene_sidestepper_hit_a_misc
cutscene_dlist_scripts_10:	.addr	dlist_cutscene_sidestepper_hit_a_misc_blank
cutscene_dlist_scripts_11:	.addr	dlist_cutscene_sidestepper_hit_b_blank
cutscene_dlist_scripts_12:	.addr	dlist_cutscene_fighterfly_hit_a_blank
cutscene_dlist_scripts_end:
	.assert	(((cutscene_dlist_scripts_end-cutscene_dlist_scripts)/WORD_SIZE)=cutscene_dlists::count)\
	,error\
	,"cutscene_dlist_scripts mis-sized"
; ----------------------------------------------------------------------
	.export	cutscene_enemy_harm_scripts
cutscene_enemy_harm_scripts:
	.addr	cutscene_enemy_harm_script_shellcreeper
	.addr	cutscene_enemy_harm_script_sidestepper
	.addr	cutscene_enemy_harm_script_fighterfly
	.addr	cutscene_enemy_harm_script_slipice
cutscene_enemy_harm_scripts_end:
	.assert	(((cutscene_enemy_harm_scripts_end-cutscene_enemy_harm_scripts)/WORD_SIZE)=actor_enemies::ext_count)\
	,error\
	,"cutscene_enemy_harm_scripts mis-sized"

cutscene_enemy_harm_script_shellcreeper:
	.byte	112, cutscene_dlists::none

	.byte	60, cutscene_dlists::none

	.byte	20, cutscene_dlists::none

	.byte	92, cutscene_dlists::none

	.byte	32, cutscene_dlists::shellcreeper_hit_a
	.byte	16, cutscene_dlists::none

	.byte	32, cutscene_dlists::none

	.byte	8, cutscene_dlists::shellcreeper_hit_a_blank
	.byte	24, cutscene_dlists::jumpup
	.byte	16, cutscene_dlists::none

	.byte	8, cutscene_dlists::jumpup_blank
	.byte	1, cutscene_dlists::enemy_kick_off
	.byte	255, cutscene_dlists::enemy_upside_down
	.byte	255, cutscene_dlists::none

cutscene_enemy_harm_script_sidestepper:
	.byte	120, cutscene_dlists::none

	.byte	32, cutscene_dlists::sidestepper_hit_a_misc
	.byte	1, cutscene_dlists::sidestepper_hit_a_misc_blank
	.byte	47, cutscene_dlists::sidestepper_hit_a
	.byte	1, cutscene_dlists::sidestepper_hit_a_blank
	.byte	23, cutscene_dlists::sidestepper_hit_b
	.byte	32, cutscene_dlists::none

	.byte	1, cutscene_dlists::sidestepper_hit_b_blank
	.byte	16, cutscene_dlists::shellcreeper_hit_a_blank
	.byte	16, cutscene_dlists::jumpup
	.byte	28, cutscene_dlists::none

	.byte	16, cutscene_dlists::jumpup_blank
	.byte	1, cutscene_dlists::enemy_kick_off
	.byte	255, cutscene_dlists::enemy_upside_down
	.byte	255, cutscene_dlists::none

cutscene_enemy_harm_script_fighterfly:
	.byte	92, cutscene_dlists::none

	.byte	48, cutscene_dlists::none

	.byte	16, cutscene_dlists::none

	.byte	52, cutscene_dlists::none

	.byte	16, cutscene_dlists::none

	.byte	1, cutscene_dlists::shellcreeper_hit_a
	.byte	47, cutscene_dlists::fighterfly_hit_a
	.byte	32, cutscene_dlists::none

	.byte	1, cutscene_dlists::shellcreeper_hit_a_blank
	.byte	7, cutscene_dlists::fighterfly_hit_a_blank
	.byte	24, cutscene_dlists::jumpup
	.byte	8, cutscene_dlists::none

	.byte	8, cutscene_dlists::jumpup_blank
	.byte	8, cutscene_dlists::none

	.byte	1, cutscene_dlists::enemy_kick_off
	.byte	255, cutscene_dlists::enemy_upside_down

cutscene_enemy_harm_script_slipice:
	.byte	255, cutscene_dlists::none

	.byte	255, cutscene_dlists::none

	.byte	255, cutscene_dlists::none
