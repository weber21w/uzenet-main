.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"chr_ext.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

	.export	load_screen_objs, load_screen_obj_0_end
load_screen_objs:
	.export	load_obj_player_a
load_obj_player_a:
	.byte	0
	.byte	183, 6
	.byte	24, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	FDS_OBJ_ATTR_H_FLIP
	.byte	obj_attr::color2
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*0)

	.addr	load_script_proc_a_player_a
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_screen_obj_0_end:
; ----------------------------------
	.export	load_obj_player_b
load_obj_player_b:
	.byte	0
	.byte	183, 6
	.byte	248, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	0
	.byte	obj_attr::color3
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*6)

	.addr	load_script_proc_a_player_b
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_obj_player_b_end:
; ----------------
	.assert	((load_obj_player_b_end-load_obj_player_b)=(load_screen_obj_0_end-load_screen_objs))\
	,error\
	,"load_obj_player_b mis-sized"
; ----------------------------------------------------------------------
	.export	load_obj_kitajima_a
load_obj_kitajima_a:
	.byte	0
	.byte	175, 6
	.byte	239, 0
	.byte	0
	.dbyt	chr_list_load_kitajima
	.byte	0
	.byte	obj_attr::color0
	.byte	(4<<4)|(3<<0)
	.byte	(OBJ_SIZE*12)

	.addr	load_script_kitajima
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_obj_kitajima_a_end:
; ----------------
	.assert	((load_obj_kitajima_a_end-load_obj_kitajima_a)=(load_screen_obj_0_end-load_screen_objs))\
	,error\
	,"load_obj_kitajima_a mis-sized"
; ----------------------------------------------------------------------
	.export	load_obj_proc_a_players, load_obj_proc_a_players_end
load_obj_proc_a_players:
	.byte	0
	.byte	183, 6
	.byte	24, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	FDS_OBJ_ATTR_H_FLIP
	.byte	obj_attr::color2
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*0)

	.addr	load_script_proc_a_player_a
	.byte	0

	.byte	0
	.byte	0
	.byte	0
; ----------------------------------
load_obj_proc_a_player_b:
	.byte	0
	.byte	183, 6
	.byte	248, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	0
	.byte	obj_attr::color3
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*6)

	.addr	load_script_proc_a_player_b
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_obj_proc_a_players_end:
; ----------------
	.assert	((load_obj_proc_a_players_end-load_obj_proc_a_players)=(load_obj_player_b_end-load_obj_player_a))\
	,error\
	,"load_obj_proc_a_players mis-sized"
; ----------------------------------------------------------------------
	.export	load_obj_proc_c_players, load_obj_proc_c_players_end
load_obj_proc_c_players:
	.byte	0
	.byte	183, 6
	.byte	247, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	0
	.byte	obj_attr::color2
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*0)

	.addr	load_script_proc_c_player_a
	.byte	0

	.byte	0
	.byte	0
	.byte	0
; ----------------------------------
load_obj_proc_c_player_b:
	.byte	0
	.byte	183, 6
	.byte	0, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	FDS_OBJ_ATTR_H_FLIP
	.byte	obj_attr::color3
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*6)

	.addr	load_script_proc_c_player_b
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_obj_proc_c_players_end:
; ----------------
	.assert	((load_obj_proc_c_players_end-load_obj_proc_c_players)=(load_obj_player_b_end-load_obj_player_a))\
	,error\
	,"load_obj_proc_c_players mis-sized"
; ----------------------------------------------------------------------
	.export	load_obj_proc_b_players, load_obj_proc_b_players_end
load_obj_proc_b_players:
	.byte	0
	.byte	183, 6
	.byte	247, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	0
	.byte	obj_attr::color2
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*18)

	.addr	load_script_proc_b_player_a
	.byte	0

	.byte	0
	.byte	0
	.byte	0
; ----------------------------------
load_obj_proc_b_player_b:
	.byte	0
	.byte	183, 6
	.byte	0, 0
	.byte	0
	.dbyt	chr_list_load_player
	.byte	FDS_OBJ_ATTR_H_FLIP
	.byte	obj_attr::color3
	.byte	(3<<4)|(2<<0)
	.byte	(OBJ_SIZE*12)

	.addr	load_script_proc_b_player_b
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_obj_proc_b_players_end:
; ----------------
	.assert	((load_obj_proc_b_players_end-load_obj_proc_b_players)=(load_obj_player_b_end-load_obj_player_a))\
	,error\
	,"load_obj_proc_b_players mis-sized"
; ----------------------------------------------------------------------
	.export	load_obj_kitajima_b, load_obj_kitajima_b_end
load_obj_kitajima_b:
	.byte	0
	.byte	175, 6
	.byte	239, 0
	.byte	0
	.dbyt	chr_list_load_kitajima
	.byte	0
	.byte	obj_attr::color0
	.byte	(4<<4)|(3<<0)
	.byte	(OBJ_SIZE*0)

	.addr	load_script_kitajima
	.byte	0

	.byte	0
	.byte	0
	.byte	0
load_obj_kitajima_b_end:
; ----------------
	.assert	((load_obj_kitajima_b_end-load_obj_kitajima_b)=(load_obj_kitajima_a_end-load_obj_kitajima_a))\
	,error\
	,"load_obj_kitajima_b mis-sized"
; ----------------------------------------------------------------------
chr_list_load_player:
	.byte	chr_title_obj::player_a+0
	.byte	chr_title_obj::player_a+2
	.byte	chr_title_obj::player_a+4

	.byte	chr_title_obj::player_a+1
	.byte	chr_title_obj::player_a+3
	.byte	chr_title_obj::player_a+5
; ----------------
	.byte	chr_title_obj::player_a+12
	.byte	chr_title_obj::player_a+14
	.byte	chr_title_obj::player_a+16

	.byte	chr_title_obj::player_a+13
	.byte	chr_title_obj::player_a+15
	.byte	chr_title_obj::player_a+17
; ----------------
	.byte	chr_title_obj::player_a+6
	.byte	chr_title_obj::player_a+8
	.byte	chr_title_obj::player_a+10

	.byte	chr_title_obj::player_a+7
	.byte	chr_title_obj::player_a+9
	.byte	chr_title_obj::player_a+11
; ----------------
	.byte	chr_title_obj::player_a+18
	.byte	chr_title_obj::player_a+20
	.byte	chr_title_obj::player_a+22

	.byte	chr_title_obj::player_a+19
	.byte	chr_title_obj::player_a+21
	.byte	chr_title_obj::player_a+23
; ----------------
	.byte	chr_title_obj::player_a+24
	.byte	chr_title_obj::player_a+26
	.byte	chr_title_obj::player_a+28

	.byte	chr_title_obj::player_a+25
	.byte	chr_title_obj::player_a+27
	.byte	chr_title_obj::player_a+29
; ----------------
	.byte	chr_title_obj::player_a+30
	.byte	chr_title_obj::player_b+0
	.byte	chr_title_obj::player_a+28

	.byte	chr_title_obj::player_a+31
	.byte	chr_title_obj::player_b+1
	.byte	chr_title_obj::player_a+29
; ----------------------------------
chr_list_load_kitajima:
	.byte	chr_title_obj::kitajima_e+0
	.byte	chr_title_obj::kitajima_f+3
	.byte	chr_title_obj::kitajima_g+0
	.byte	chr_title_obj::kitajima_h+0

	.byte	chr_title_obj::kitajima_e+1
	.byte	chr_title_obj::kitajima_f+4
	.byte	chr_title_obj::kitajima_g+1
	.byte	chr_title_obj::kitajima_h+1

	.byte	chr_title_obj::kitajima_e+2
	.byte	chr_title_obj::kitajima_f+5
	.byte	chr_title_obj::kitajima_g+2
	.byte	chr_title_obj::kitajima_h+2
; ----------------
	.byte	chr_title_obj::kitajima_e+3
	.byte	chr_title_obj::kitajima_f+6
	.byte	chr_title_obj::kitajima_g+3
	.byte	chr_title_obj::kitajima_h+3

	.byte	chr_title_obj::kitajima_e+4
	.byte	chr_title_obj::kitajima_f+7
	.byte	chr_title_obj::kitajima_g+4
	.byte	chr_title_obj::kitajima_h+4

	.byte	chr_title_obj::kitajima_e+5
	.byte	chr_title_obj::kitajima_f+8
	.byte	chr_title_obj::kitajima_g+5
	.byte	chr_title_obj::kitajima_h+5
; ----------------
	.byte	chr_title_obj::kitajima_e+6
	.byte	chr_title_obj::kitajima_f+9
	.byte	chr_title_obj::kitajima_g+6
	.byte	chr_title_obj::kitajima_h+6

	.byte	chr_title_obj::kitajima_e+7
	.byte	chr_title_obj::kitajima_f+10
	.byte	chr_title_obj::kitajima_g+7
	.byte	chr_title_obj::kitajima_h+7

	.byte	chr_title_obj::kitajima_e+8
	.byte	chr_title_obj::kitajima_f+11
	.byte	chr_title_obj::kitajima_g+8
	.byte	chr_title_obj::kitajima_h+8
; ----------------
	.byte	chr_title_obj::kitajima_a+0
	.byte	chr_title_obj::kitajima_b+0
	.byte	chr_title_obj::kitajima_c+0
	.byte	chr_title_obj::kitajima_d+0

	.byte	chr_title_obj::kitajima_a+1
	.byte	chr_title_obj::kitajima_b+1
	.byte	chr_title_obj::kitajima_c+1
	.byte	chr_title_obj::kitajima_d+1

	.byte	chr_title_obj::kitajima_a+2
	.byte	chr_title_obj::kitajima_b+2
	.byte	chr_title_obj::kitajima_c+2
	.byte	chr_title_obj::kitajima_d+2
; ----------------
	.byte	chr_title_obj::kitajima_d+6
	.byte	chr_title_obj::kitajima_d+9
	.byte	chr_title_obj::kitajima_d+12
	.byte	chr_title_obj::kitajima_d+15

	.byte	chr_title_obj::kitajima_d+7
	.byte	chr_title_obj::kitajima_d+10
	.byte	chr_title_obj::kitajima_d+13
	.byte	chr_title_obj::kitajima_e+9

	.byte	chr_title_obj::kitajima_d+8
	.byte	chr_title_obj::kitajima_d+11
	.byte	chr_title_obj::kitajima_d+14
	.byte	chr_title_obj::kitajima_e+10
; ----------------
	.byte	chr_title_obj::kitajima_a+0
	.byte	chr_title_obj::kitajima_f+0
	.byte	chr_title_obj::kitajima_h+9
	.byte	chr_title_obj::kitajima_d+15

	.byte	chr_title_obj::kitajima_a+1
	.byte	chr_title_obj::kitajima_f+1
	.byte	chr_title_obj::kitajima_h+10
	.byte	chr_title_obj::kitajima_e+9

	.byte	chr_title_obj::kitajima_a+2
	.byte	chr_title_obj::kitajima_f+2
	.byte	chr_title_obj::kitajima_h+11
	.byte	chr_title_obj::kitajima_e+10
