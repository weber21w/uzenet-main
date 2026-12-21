        .export slipice_platform_dlists
        .export slipice_platform_dlists_a
        .export slipice_platform_dlists_b
        .export slipice_platform_dlists_c
slipice_platform_dlists:
slipice_platform_dlists_a:
	.dbyt	dlist_slipice_frame_a_a
	.dbyt	dlist_slipice_frame_a_b
	.dbyt	dlist_slipice_frame_a_c
	.dbyt	dlist_slipice_frame_a_d
	.byte	0

slipice_platform_dlists_b:
	.dbyt	dlist_slipice_frame_b_a
	.dbyt	dlist_slipice_frame_b_b
	.dbyt	dlist_slipice_frame_b_c
	.byte	0

slipice_platform_dlists_c:
	.dbyt	dlist_slipice_frame_c_a
	.dbyt	dlist_slipice_frame_c_b
	.dbyt	dlist_slipice_frame_c_c
	.byte	0

.if	.defined(CLS)
	.export	slipice_platform_dlists_d
slipice_platform_dlists_d:
	.dbyt	dlist_slipice_frame_cls_a
	.dbyt	dlist_slipice_frame_cls_b
	.dbyt	dlist_slipice_frame_cls_c
	.dbyt	dlist_slipice_frame_cls_d
	.byte	0
.endif	; CLS
