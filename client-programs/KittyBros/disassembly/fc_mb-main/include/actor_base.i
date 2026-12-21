.ifndef	ACTOR_BASE_I
ACTOR_BASE_I	= 1

.include	"sys/cpu.i"

.include	"mem.i"
.include	"chr.i"
.include	"actor_base.i"

ACTOR_ANI_FLIP_MIRROR	= $00
ACTOR_ANI_BASE_END	= $99
ACTOR_ANI_BASE_NO_COL	= $AA
ACTOR_ANI_REQ_B		= $BB
ACTOR_ANI_RENDER_TYPE	= $CC
ACTOR_ANI_CHR_NEXT	= $DD
ACTOR_ANI_END		= $EE
ACTOR_ANI_FLIP_END	= $FF
ACTOR_ANI_JMP		= $FF

ACTOR_PALETTE_PREV	= $FF

ACTOR_TURN_FLIP		= 1
ACTOR_TURN_END		= $FF

ACTOR_MOTION_SIZE	= 3

ACTOR_LIST_POS_END	= $80
ACTOR_LIST_CHR_ATTR	= $FF

	; actor_fields - properties of an actor object
	.enum	actor_fields
		active		; is the object active?
		motion
		timer_reprime	; value used for special repriming of the base timer
		timer		; general use timer for actors
		ani_frame	; animation table entry
		render_type	; sprite dimensions
		chr_no		; base OBJ CHR ID
		attr		; OBJ attributes
		pos_y		; base vertical (y) position
		pos_x		; base horizontal (x) position
		oam_ptr		; OAM base pointer

		prop_misc	; misc property
		pal_id		= prop_misc	; palette selection for regular enemies
		fireball_timer	= prop_misc	; extra fireball timer
		bounce_timer	= prop_misc	; player bounce timer
		id_b		= prop_misc	; secondary ID field
		data_ptr	; pointer to data used in various routines
		data_ptr_hi	; ", high byte

		platform_id	; current platform ID
		id		; object ID

		joypad
		col		= joypad
		misc
		misc_b
		friction	= misc_b
		motion_b	= misc_b

		veloc_x_tbl
		veloc_x_idx
		veloc_x
		state

		misc_ptr
		misc_ptr_hi
		accel_x		= misc_ptr
		ani_turn	= misc_ptr+1

		vram_pos
		harm_stage	= vram_pos
		vram_pos_hi

		ceiling_tile_id	; type of tile being hit by the object
		player_col
		floor_tile_id	; type of tile under the object
		col_height	; collision margin height
		col_width	; collision margin width
	.endenum

	.enum	actor_ani_ptr
		ani_normal	= $00
		ani_flipped	= $02
		render_props_a	= $04
		render_props_b	= $06
		render_props_c	= $08
	.endenum

	.enum	actor_motions
		none	= 0
		left	= (1<<0)
		right	= (1<<1)
		skid	= (1<<2)
		fixed	= (1<<3)
		down	= (1<<6)
		up	= (1<<7)
	.endenum

	.enum	actor_states
		no_00		= 0
		no_01		= 1
		no_02		= 2
		no_03		= 3
		no_04		= 4
		no_08		= 8
		lo_mask		= NIBBLE_MASK_LO
		mid_mask	= %00001100

		no_10		= (1<<4)
		no_20		= (2<<4)
		hi_mask		= NIBBLE_MASK_HI
	.endenum

	.enum	actor_death_stages
		no_00	= $00
		no_10	= $10
		no_20	= $20
	.endenum

	.enum	actor_fields_v2
		state		= 0
		timer		= 4
		ani_frame	= 8
		veloc_step	= 12
		pos_y		= 16
		chr_no		= 20
		attr		= 24
		pos_x		= 28
	.endenum

	.enum	actor_v2_states
		no_00
		no_01
		no_02
		no_03
		no_04
	.endenum

.endif	; ACTOR_BASE_I
