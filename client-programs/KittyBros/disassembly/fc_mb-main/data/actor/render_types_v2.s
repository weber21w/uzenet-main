.include	"sys/cpu.i"

.include	"actor.i"

.linecont	+

	.export	actor_render_types
	.export	actor_render_types_vec_x16_y24
	.export	actor_render_types_vec_x16_y16
	.export	actor_render_types_vec_x16_y8
	.export	actor_render_types_vec_x8_y16
	.export	actor_render_types_vec_x8_y8
	.export	actor_render_types_vec_x16_y16_corner
	.export	actor_render_types_vec_x15_y15
	.export	actor_render_types_vec_x8_y16_b
	.export	actor_render_types_vec_x10_y10_corner
	.export	actor_render_types_vec_shellcreeper_a
	.export	actor_render_types_vec_shellcreeper_b
	.export	actor_render_types_vec_shellcreeper_c
	.export	actor_render_types_vec_shellcreeper_d
	.export	actor_render_types_vec_shellcreeper_e
	.export	actor_render_types_vec_shellcreeper_f
	.export	actor_render_types_vec_shellcreeper_g
	.export	actor_render_types_vec_shellcreeper_h
	.export	actor_render_types_vec_shellcreeper_i
	.export	actor_render_types_vec_shellcreeper_j
	.export	actor_render_types_vec_shellcreeper_k
	.export	actor_render_types_vec_shellcreeper_l
	.export	actor_render_types_vec_shellcreeper_m
	.export	actor_render_types_vec_shellcreeper_n
	.export	actor_render_types_vec_shellcreeper_o
	.export	actor_render_types_vec_shellcreeper_p
actor_render_types:
actor_render_types_vec_x16_y24:	.addr	actor_render_type_x16_y24
actor_render_types_vec_x16_y16:	.addr	actor_render_type_x16_y16
actor_render_types_vec_x16_y8:	.addr	actor_render_type_x16_y8
actor_render_types_vec_x8_y16:	.addr	actor_render_type_x8_y16
actor_render_types_vec_x8_y8:	.addr	actor_render_type_x8_y8
actor_render_types_vec_x16_y16_corner:	.addr	actor_render_type_x16_y16_corner
actor_render_types_vec_x15_y15:	.addr	actor_render_type_x15_y15
actor_render_types_vec_x8_y16_b:	.addr	actor_render_type_x8_y16_b
actor_render_types_vec_x10_y10_corner:	.addr	actor_render_type_x10_y10_corner
actor_render_types_vec_shellcreeper_a:	.addr	actor_render_type_shellcreeper_a
actor_render_types_vec_shellcreeper_b:	.addr	actor_render_type_shellcreeper_b
actor_render_types_vec_shellcreeper_c:	.addr	actor_render_type_shellcreeper_c
actor_render_types_vec_shellcreeper_d:	.addr	actor_render_type_shellcreeper_d
actor_render_types_vec_shellcreeper_e:	.addr	actor_render_type_shellcreeper_e
actor_render_types_vec_shellcreeper_f:	.addr	actor_render_type_shellcreeper_f
actor_render_types_vec_shellcreeper_g:	.addr	actor_render_type_shellcreeper_g
actor_render_types_vec_shellcreeper_h:	.addr	actor_render_type_shellcreeper_h
actor_render_types_vec_shellcreeper_i:	.addr	actor_render_type_shellcreeper_i
actor_render_types_vec_shellcreeper_j:	.addr	actor_render_type_shellcreeper_j
actor_render_types_vec_shellcreeper_k:	.addr	actor_render_type_shellcreeper_k
actor_render_types_vec_shellcreeper_l:	.addr	actor_render_type_shellcreeper_l
actor_render_types_vec_shellcreeper_m:	.addr	actor_render_type_shellcreeper_m
actor_render_types_vec_shellcreeper_n:	.addr	actor_render_type_shellcreeper_n
actor_render_types_vec_shellcreeper_o:	.addr	actor_render_type_shellcreeper_o
actor_render_types_vec_shellcreeper_p:	.addr	actor_render_type_shellcreeper_p
actor_render_types_end:
	.assert	(((actor_render_types_end-actor_render_types)/WORD_SIZE)=actor_render_types::count)\
	,error\
	,"actor_render_types mis-sized"
; ----------------------------------------------------------------------
actor_render_type_x16_y24:
	.byte	<-16, <-8
	.byte	<-16, 0
; ----------------
actor_render_type_x16_y16:
	.byte	<-8, <-8
	.byte	<-8, 0
	.byte	0, <-8
	.byte	0, 0
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x16_y8:
	.byte	<-4, <-8
	.byte	<-4, 0
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x8_y16:
	.byte	<-8, <-4
	.byte	0, <-4
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x8_y8:
	.byte	<-4, <-4
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x16_y16_corner:
	.byte	<-12, <-12
	.byte	<-12, 4
	.byte	4, <-12
	.byte	4, 4
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x15_y15:
	.byte	<-7, <-7
	.byte	<-7, 0
	.byte	0, <-7
	.byte	0, 0
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x8_y16_b:
	.byte	<-4, <-4
	.byte	4, <-4
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_x10_y10_corner:
	.byte	<-10, <-10
	.byte	<-10, 2
	.byte	2, <-10
	.byte	2, 2
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_a:
	.byte	0, <-6
	.byte	<-8, <-8
	.byte	<-8, 0
	.byte	0, <-8
	.byte	0, 0
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_b:
	.byte	0, <-6
	.byte	<-10, <-6
	.byte	<-10, 2
	.byte	<-2, <-6
	.byte	<-2, 2
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_c:
	.byte	0, <-6
	.byte	<-12, <-4
	.byte	<-12, 4
	.byte	<-4, <-4
	.byte	<-4, 4
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_d:
	.byte	0, <-6
	.byte	<-14, <-2
	.byte	<-14, 6
	.byte	<-6, <-2
	.byte	<-6, 6
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_e:
	.byte	0, <-6
	.byte	<-12, 0
	.byte	<-12, 8
	.byte	<-4, 0
	.byte	<-4, 8
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_f:
	.byte	0, <-6
	.byte	<-10, 2
	.byte	<-10, 10
	.byte	<-2, 2
	.byte	<-2, 10
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_g:
	.byte	0, <-6
	.byte	<-8, 4
	.byte	<-8, 12
	.byte	0, 4
	.byte	0, 12
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_h:
	.byte	<-2, <-6
	.byte	<-8, 4
	.byte	<-8, 12
	.byte	0, 4
	.byte	0, 12
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_i:
	.byte	<-2, <-6
	.byte	<-8, 4
	.byte	<-8, 12
	.byte	0, 4
	.byte	0, 12
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_j:
	.byte	0, <-6
	.byte	<-8, 4
	.byte	<-8, 12
	.byte	0, 4
	.byte	0, 12
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_k:
	.byte	0, <-6
	.byte	<-9, 2
	.byte	<-9, 10
	.byte	<-1, 2
	.byte	<-1, 10
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_l:
	.byte	0, <-6
	.byte	<-8, 0
	.byte	<-8, 8
	.byte	0, 0
	.byte	0, 8
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_m:
	.byte	0, <-6
	.byte	<-9, <-2
	.byte	<-9, 6
	.byte	<-1, <-2
	.byte	<-1, 6
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_n:
	.byte	0, <-6
	.byte	<-8, <-4
	.byte	<-8, 4
	.byte	0, <-4
	.byte	0, 4
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_o:
	.byte	0, <-6
	.byte	<-9, <-6
	.byte	<-9, 2
	.byte	<-1, <-6
	.byte	<-1, 2
	.byte	ACTOR_LIST_POS_END
; ----------------------------------
actor_render_type_shellcreeper_p:
	.byte	0, <-6
	.byte	<-8, <-8
	.byte	<-8, 0
	.byte	0, <-8
	.byte	0, 0
	.byte	ACTOR_LIST_POS_END
