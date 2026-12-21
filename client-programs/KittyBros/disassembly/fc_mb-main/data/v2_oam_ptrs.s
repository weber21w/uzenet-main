.include	"sys/ppu.i"

	.export	actor_render_b_oam_entries
actor_render_b_oam_entries:
	.byte   (OBJ_SIZE*20)
        .byte   (OBJ_SIZE*32)
	.byte	(OBJ_SIZE*29)
	.byte	(OBJ_SIZE*41)
	.byte	(OBJ_SIZE*23)
	.byte	(OBJ_SIZE*35)
	.byte	(OBJ_SIZE*26)
	.byte	(OBJ_SIZE*38)
