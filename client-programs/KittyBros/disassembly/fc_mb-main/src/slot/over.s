.segment	"PRG_SLOT_CODE"

.if	.defined(OG_PAD)
BAD_COPY	= 1

	.include	"../obj/actor/init.s"
	.include	"../obj/actor/data_load.s"
	.include	"../obj/actor/proc.s"
	.include	"../obj/actor/render_b.s"
.endif	; OG_PAD
