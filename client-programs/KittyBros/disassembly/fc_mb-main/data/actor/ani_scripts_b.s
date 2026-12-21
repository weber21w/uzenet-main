.include	"const.i"
.include	"chr.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; actor_coin_pickup_ani - animation steps for coin pickup
	.export	actor_coin_b_ani
actor_coin_b_ani:
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1

	.byte	ACTOR_ANI_CHR_NEXT
.if	!.defined(V2)
	.byte	chr_obj::sparkle+1
.else
	.byte	actor_render_frames::sparkle_b
.endif	; V2

	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0

	.byte	ACTOR_ANI_CHR_NEXT
.if	!.defined(V2)
	.byte	chr_obj::sparkle+2
.else
	.byte	actor_render_frames::sparkle_c
.endif	; V2

	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1

	.byte	ACTOR_ANI_RENDER_TYPE, actor_render_types::x16_y16

	.byte	ACTOR_ANI_CHR_NEXT
.if	!.defined(V2)
	.byte	chr_obj::sparkle+3
.else
	.byte	actor_render_frames::sparkle_d
.endif	; V2

	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0

	.byte	ACTOR_ANI_RENDER_TYPE, ACTOR_RENDER_TYPE_X8_Y16
	.byte	ACTOR_ANI_CHR_NEXT
.if	!.defined(V2)
	.byte	chr_obj::money+0
.else
	.byte	actor_render_frames::money
.endif	; V2

	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	ACTOR_ANI_END
; ----------------------------------------------------------------------
; actor_slipice_ani - animation steps for slipice
	.export	actor_slipice_ani
actor_slipice_ani:
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1

	.byte	ACTOR_ANI_CHR_NEXT
.if	!.defined(V2)
	.byte	chr_obj::ice_break+3
.else
	.byte	actor_render_frames::slipice_e
.endif	; V2

	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0

	.byte	ACTOR_ANI_CHR_NEXT
.if	!.defined(V2)
	.byte	chr_obj::ice_dust+0
.else
	.byte	actor_render_frames::slipice_f
.endif	; V2

	.byte	0
	.byte	0
	.byte	0

.if	.defined(V2)
	.byte	ACTOR_ANI_CHR_NEXT
	.byte	actor_render_frames::slipice_g
.endif	; V2

	.byte	0
	.byte	0
	.byte	0

.if	.defined(V2)
	.byte	ACTOR_ANI_CHR_NEXT
	.byte	actor_render_frames::poof_e

	.byte	0
	.byte	0
	.byte	0
.endif	; V2

	.byte	ACTOR_ANI_END
