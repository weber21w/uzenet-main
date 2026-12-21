.ifndef	TITLE_I
TITLE_I	= 1

.include	"sys/cpu.i"
.include	"sys/ppu.i"

; ------------------------------Constants-------------------------------
TITLE_CHOICE_POS_Y_BASE	= 128	; vertical (y) position of title screen choices

.if	!.defined(V2)
TITLE_COPYRIGHT_ROW	= PPU_BG_ROW_24
.else
TITLE_COPYRIGHT_ROW	= PPU_BG_ROW_25
.endif	; V2

.if	.defined(CLS)
TITLE_COPYRIGHT_COL	= PPU_BG_COL_2
.elseif	.defined(KT)
TITLE_COPYRIGHT_COL	= PPU_BG_COL_6
.else
TITLE_COPYRIGHT_COL	= PPU_BG_COL_5
.endif	; CLS | KT
; --------------------------------Enums---------------------------------
	.if	!.defined(FDS)
	; title_states - title screen and demo execution states
	.enum	title_states
		; draw the title screen
		render		= <((title_state_tbl_vec_00-title_state_tbl)/WORD_SIZE)

		; apply a title selection
		proc		= <((title_state_tbl_vec_01-title_state_tbl)/WORD_SIZE)

		; perform course setup for cutscene mode
		course_setup	= <((title_state_tbl_vec_02-title_state_tbl)/WORD_SIZE)

		; load the cutscene mode course
		course_load	= <((title_state_tbl_vec_03-title_state_tbl)/WORD_SIZE)

		; render the cutscene mode course
		course_render	= <((title_state_tbl_vec_04-title_state_tbl)/WORD_SIZE)

		; prepare for cutscene mode gameplay
		gameplay_init	= <((title_state_tbl_vec_05-title_state_tbl)/WORD_SIZE)

		; process demo controls and course process
		demo_proc	= <((title_state_tbl_vec_06-title_state_tbl)/WORD_SIZE)

		; re-enter the title screen
		restart		= <((title_state_tbl_vec_07-title_state_tbl)/WORD_SIZE)
		count
	.endenum
	.endif	; !FDS

	; title_game_modes - title game mode options
	.enum	title_game_modes
		single_a	; 1 PLAYER GAME A
		single_b	; 1 PLAYER GAME B
	.if	.defined(ER)
		count
	.endif
		battle_a	 = single_b+1	; 2 PLAYER GAME A
		battle_b			; 2 PLAYER GAME B
	.if	!.defined(ER)
		count
	.endif
	.endenum

	.if	.defined(KT)
	; kt_title_modes - kaettekita title game mode options
	.enum	kt_title_modes
		single	= <(title_cursor_kt_pos_y_vec00-title_cursor_kt_pos_y)	; 1 PLAYER GAME
	.if	!.defined(ER)
		battle	= <(title_cursor_kt_pos_y_vec01-title_cursor_kt_pos_y)	; 2 PLAYER GAME
	.endif
		nakatanien_single	= <(title_cursor_kt_pos_y_vec02-title_cursor_kt_pos_y)	; NAKATANIEN WORLD 1 PLAYER GAME
	.if	!.defined(ER)
		nakatanien_battle	= <(title_cursor_kt_pos_y_vec03-title_cursor_kt_pos_y)	; NAKATANIEN WORLD 2 PLAYER GAME
	.endif
		name_register	= <(title_cursor_kt_pos_y_vec04-title_cursor_kt_pos_y)
		info		= <(title_cursor_kt_pos_y_vec05-title_cursor_kt_pos_y)
		count
	.endenum
	.endif

.endif	; TITLE_I
