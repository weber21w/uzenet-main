/* Native AVR assembly baseline imported from mode.
 * Compiler-derived from the retained C references; no speed gain implied.
 * Original copyright/license notices apply; see LICENSES.md.
 * This is a maintained production source, not a generated build artifact.
 */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.Ltext0:
	.comm	rcproam_vm,14,1
.global	m18_edge_patch_first
	.section	.data.m18_edge_patch_first,"aw",@progbits
	.type	m18_edge_patch_first, @object
	.size	m18_edge_patch_first, 1
m18_edge_patch_first:
	.byte	-1
.global	m18_edge_patch_end
	.section	.bss.m18_edge_patch_end,"aw",@nobits
	.type	m18_edge_patch_end, @object
	.size	m18_edge_patch_end, 1
m18_edge_patch_end:
	.zero	1
	.comm	m18_exact_edge_ptrs,504,1
	.section	.text.M18EdgeSet,"ax",@progbits
.global	M18EdgeSet
	.type	M18EdgeSet, @function
M18EdgeSet:
.LFB2:
.LVL0:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	lsl r30
	rol r31
	add r30,r24
	adc r31,r25
	lsr r31
	ror r30
	subi r30,lo8(-(m18_exact_edge_ptrs))
	sbci r31,hi8(-(m18_exact_edge_ptrs))
.LVL1:
	movw r18,r22
	ldi r20,3
	1:
	lsr r19
	ror r18
	dec r20
	brne 1b
.LVL2:
	sbrs r24,0
	rjmp .L2
	ld r24,Z
.LVL3:
	andi r24,lo8(15)
	swap r18
.LVL4:
	andi r18,lo8(-16)
	or r24,r18
	st Z,r24
	lsl r22
	mov r22,r23
	rol r22
	sbc r23,r23
	neg r23
.LVL5:
	std Z+1,r22
	ret
.LVL6:
.L2:
	st Z,r18
	ldd r24,Z+1
.LVL7:
	andi r24,lo8(-16)
	mov r25,r23
	lsr r25
	lsr r25
	lsr r25
	or r24,r25
	std Z+1,r24
/* epilogue start */
	ret
.LFE2:
	.size	M18EdgeSet, .-M18EdgeSet
	.comm	rcproam_vm_test_camera_base,2,1
	.comm	rcproam_vm_test_fine_x,1,1
	.comm	rcproam_vm_test_fine_y,1,1
	.comm	rcproam_vm_prearm_addr,3,1
	.comm	rcproam_vm_prearm_enable,1,1
	.comm	rcproam_vm_prefetch0,1,1
	.comm	rcproam_vm_hot_rows,253,1
	.comm	rcproam_vm_overlay_first_row,1,1
	.comm	rcproam_vm_overlay_row_count,1,1
	.comm	rcproam_vm_scan_source_row,1,1
	.comm	rcproam_vm_scan_tile_y,1,1
	.comm	rcproam_vm_scan_row_stream,1,1
	.comm	rcproam_vm_scan_fine_x,1,1
	.comm	rcproam_vm_flash_tiles_base,2,1
	.comm	m18_loading_raster,1,1
.global	m18_loading_lines
	.section	.data.m18_loading_lines,"aw",@progbits
	.type	m18_loading_lines, @object
	.size	m18_loading_lines, 1
m18_loading_lines:
	.byte	-88
	.comm	rcproam_vm_ram_tiles,2304,8
	.comm	rcproam_vm_ram_tile_used,1,1
	.comm	rcproam_vm_row_start,24,1
	.comm	rcproam_vm_row_stream,118,1
	.comm	m18_sprite_overflow,1,1
	.comm	m18_raster_run_count,1,1
	.comm	m18_raster_run_index,1,1
	.section	.bss.m18_display_list,"aw",@nobits
	.type	m18_display_list, @object
	.size	m18_display_list, 2
m18_display_list:
	.zero	2
	.section	.bss.m18_camera_heads_valid,"aw",@nobits
	.type	m18_camera_heads_valid, @object
	.size	m18_camera_heads_valid, 1
m18_camera_heads_valid:
	.zero	1
	.section	.bss.m18_camera_tile_x_cache,"aw",@nobits
	.type	m18_camera_tile_x_cache, @object
	.size	m18_camera_tile_x_cache, 2
m18_camera_tile_x_cache:
	.zero	2
	.section	.bss.m18_camera_tile_y_cache,"aw",@nobits
	.type	m18_camera_tile_y_cache, @object
	.size	m18_camera_tile_y_cache, 2
m18_camera_tile_y_cache:
	.zero	2
	.section	.text.RcProAmVmBuildRamTilePtr,"ax",@progbits
.global	RcProAmVmBuildRamTilePtr
	.type	RcProAmVmBuildRamTilePtr, @function
RcProAmVmBuildRamTilePtr:
.LFB6:
.LVL8:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,lo8(36)
	brsh .L6
	ldi r18,lo8(64)
	mul r24,r18
	movw r24,r0
	clr __zero_reg__
.LVL9:
	subi r24,lo8(-(rcproam_vm_ram_tiles))
	sbci r25,hi8(-(rcproam_vm_ram_tiles))
	ret
.LVL10:
.L6:
	ldi r25,0
	ldi r24,0
.LVL11:
/* epilogue start */
	ret
.LFE6:
	.size	RcProAmVmBuildRamTilePtr, .-RcProAmVmBuildRamTilePtr
	.section	.text.RcProAmVmSetMap,"ax",@progbits
.global	RcProAmVmSetMap
	.type	RcProAmVmSetMap, @function
RcProAmVmSetMap:
.LFB9:
.LVL12:
	push r12
.LCFI0:
	push r13
.LCFI1:
	push r14
.LCFI2:
	push r15
.LCFI3:
	push r16
.LCFI4:
	push r17
.LCFI5:
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r12,r22
	movw r14,r24
	movw r30,r18
.LVL13:
	cp r20,__zero_reg__
	cpc r21,__zero_reg__
	brne .+2
	rjmp .L12
	sbiw r30,0
	brne .+2
	rjmp .L12
	movw r18,r20
.LVL14:
	movw r26,r30
	call __umulhisi3
.LVL15:
	cpi r22,1
	cpc r23,__zero_reg__
	ldi r18,1
	cpc r24,r18
	cpc r25,__zero_reg__
	brsh .L12
	movw r16,r22
	movw r18,r24
	ldi r24,4
	1:
	lsl r16
	rol r17
	rol r18
	rol r19
	dec r24
	brne 1b
	movw r26,r14
	movw r24,r12
	clr r26
	clr r27
	add r16,r24
	adc r17,r25
	adc r18,r26
	adc r19,r27
	cpi r16,1
	cpc r17,__zero_reg__
	sbci r18,1
	cpc r19,__zero_reg__
	brsh .L12
	sts rcproam_vm,r12
	sts rcproam_vm+1,r13
	sts rcproam_vm+2,r14
	sts rcproam_vm+3,r15
	sts rcproam_vm+4+1,r21
	sts rcproam_vm+4,r20
	sts rcproam_vm+6+1,r31
	sts rcproam_vm+6,r30
	sts m18_camera_heads_valid,__zero_reg__
	ldi r23,0
	ldi r22,0
	ldi r25,0
	ldi r24,0
	call RcProAmVmSetCamera
.LVL16:
	ldi r24,lo8(1)
.L7:
/* epilogue start */
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
.LVL17:
.L12:
	ldi r24,0
	rjmp .L7
.LFE9:
	.size	RcProAmVmSetMap, .-RcProAmVmSetMap
	.section	.text.M18SetStaticMap,"ax",@progbits
.global	M18SetStaticMap
	.type	M18SetStaticMap, @function
M18SetStaticMap:
.LFB10:
.LVL18:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* epilogue start */
	ret
.LFE10:
	.size	M18SetStaticMap, .-M18SetStaticMap
	.section	.text.RcProAmVmSetFlashTilesBase,"ax",@progbits
.global	RcProAmVmSetFlashTilesBase
	.type	RcProAmVmSetFlashTilesBase, @function
RcProAmVmSetFlashTilesBase:
.LFB11:
.LVL19:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts rcproam_vm_flash_tiles_base+1,r25
	sts rcproam_vm_flash_tiles_base,r24
/* epilogue start */
	ret
.LFE11:
	.size	RcProAmVmSetFlashTilesBase, .-RcProAmVmSetFlashTilesBase
	.section	.text.RcProAmVmSetCamera,"ax",@progbits
.global	RcProAmVmSetCamera
	.type	RcProAmVmSetCamera, @function
RcProAmVmSetCamera:
.LFB12:
.LVL20:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r27,r22
	mov r26,r23
.LBB20:
.LBB21:
	lds r20,rcproam_vm+4
	lds r21,rcproam_vm+4+1
	ldi r23,0
	ldi r22,0
.LVL21:
	ldi r19,3
	1:
	lsl r20
	rol r21
	rol r22
	rol r23
	dec r19
	brne 1b
.LVL22:
	movw r30,r20
	subi r30,-16
	sbc r31,__zero_reg__
	cpi r20,-15
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	brsh .L16
	ldi r31,0
	ldi r30,0
.L16:
.LVL23:
.LBE21:
.LBE20:
.LBB22:
.LBB23:
	lds r20,rcproam_vm+6
	lds r21,rcproam_vm+6+1
	ldi r23,0
	ldi r22,0
	ldi r18,3
	1:
	lsl r20
	rol r21
	rol r22
	rol r23
	dec r18
	brne 1b
.LVL24:
	cpi r20,-87
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	brlo .L21
	subi r20,-88
	sbc r21,__zero_reg__
.LVL25:
.L17:
	movw r18,r24
	cp r30,r24
	cpc r31,r25
	brsh .L18
.LVL26:
	movw r18,r30
.LVL27:
.L18:
	mov r24,r27
	mov r25,r26
	cp r20,r24
	cpc r21,r25
	brsh .L19
	movw r24,r20
.L19:
.LVL28:
.LBE23:
.LBE22:
	sts rcproam_vm+8+1,r19
	sts rcproam_vm+8,r18
	sts rcproam_vm+10+1,r25
	sts rcproam_vm+10,r24
	andi r18,lo8(7)
.LVL29:
	sts rcproam_vm+12,r18
	andi r24,lo8(7)
.LVL30:
	sts rcproam_vm+13,r24
	sts rcproam_vm_scan_fine_x,r18
	sts rcproam_vm_scan_tile_y,r24
/* epilogue start */
	ret
.LVL31:
.L21:
.LBB25:
.LBB24:
	ldi r21,0
	ldi r20,0
.LVL32:
	rjmp .L17
.LBE24:
.LBE25:
.LFE12:
	.size	RcProAmVmSetCamera, .-RcProAmVmSetCamera
	.section	.text.RcProAmVmBuildRowAddresses,"ax",@progbits
.global	RcProAmVmBuildRowAddresses
	.type	RcProAmVmBuildRowAddresses, @function
RcProAmVmBuildRowAddresses:
.LFB13:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* epilogue start */
	ret
.LFE13:
	.size	RcProAmVmBuildRowAddresses, .-RcProAmVmBuildRowAddresses
	.section	.text.RcProAmVmRefreshRowHeads,"ax",@progbits
.global	RcProAmVmRefreshRowHeads
	.type	RcProAmVmRefreshRowHeads, @function
RcProAmVmRefreshRowHeads:
.LFB40:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* epilogue start */
	ret
.LFE40:
	.size	RcProAmVmRefreshRowHeads, .-RcProAmVmRefreshRowHeads
	.section	.text.M18PrepareCamera,"ax",@progbits
.global	M18PrepareCamera
	.type	M18PrepareCamera, @function
M18PrepareCamera:
.LFB15:
.LVL33:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r27,r22
	mov r26,r23
.LBB30:
.LBB31:
	lds r20,rcproam_vm+4
	lds r21,rcproam_vm+4+1
	ldi r23,0
	ldi r22,0
.LVL34:
	ldi r19,3
	1:
	lsl r20
	rol r21
	rol r22
	rol r23
	dec r19
	brne 1b
.LVL35:
	movw r30,r20
	subi r30,-16
	sbc r31,__zero_reg__
	cpi r20,-15
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	brsh .L25
	ldi r31,0
	ldi r30,0
.L25:
.LVL36:
.LBE31:
.LBE30:
.LBB32:
.LBB33:
	lds r20,rcproam_vm+6
	lds r21,rcproam_vm+6+1
	ldi r23,0
	ldi r22,0
	ldi r18,3
	1:
	lsl r20
	rol r21
	rol r22
	rol r23
	dec r18
	brne 1b
.LVL37:
	cpi r20,-87
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	brlo .L30
	subi r20,-88
	sbc r21,__zero_reg__
.LVL38:
.L26:
	movw r18,r24
	cp r30,r24
	cpc r31,r25
	brsh .L27
.LVL39:
	movw r18,r30
.LVL40:
.L27:
	mov r24,r27
	mov r25,r26
	cp r20,r24
	cpc r21,r25
	brsh .L28
	movw r24,r20
.L28:
.LVL41:
.LBE33:
.LBE32:
	sts rcproam_vm+8+1,r19
	sts rcproam_vm+8,r18
	sts rcproam_vm+10+1,r25
	sts rcproam_vm+10,r24
	mov r21,r18
	andi r21,lo8(7)
	sts rcproam_vm+12,r21
	mov r20,r24
	andi r20,lo8(7)
	sts rcproam_vm+13,r20
	sts rcproam_vm_scan_fine_x,r21
	sts rcproam_vm_scan_tile_y,r20
	ldi r20,3
	1:
	lsr r19
	ror r18
	dec r20
	brne 1b
.LVL42:
	sts m18_camera_tile_x_cache+1,r19
	sts m18_camera_tile_x_cache,r18
	ldi r21,3
	1:
	lsr r25
	ror r24
	dec r21
	brne 1b
.LVL43:
	sts m18_camera_tile_y_cache+1,r25
	sts m18_camera_tile_y_cache,r24
	ldi r24,lo8(1)
.LVL44:
	sts m18_camera_heads_valid,r24
/* epilogue start */
	ret
.LVL45:
.L30:
.LBB35:
.LBB34:
	ldi r21,0
	ldi r20,0
.LVL46:
	rjmp .L26
.LBE34:
.LBE35:
.LFE15:
	.size	M18PrepareCamera, .-M18PrepareCamera
	.section	.text.M18SetDisplayList,"ax",@progbits
.global	M18SetDisplayList
	.type	M18SetDisplayList, @function
M18SetDisplayList:
.LFB16:
.LVL47:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts m18_display_list+1,r25
	sts m18_display_list,r24
/* epilogue start */
	ret
.LFE16:
	.size	M18SetDisplayList, .-M18SetDisplayList
	.section	.text.M18GetDisplayList,"ax",@progbits
.global	M18GetDisplayList
	.type	M18GetDisplayList, @function
M18GetDisplayList:
.LFB17:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,m18_display_list
	lds r25,m18_display_list+1
/* epilogue start */
	ret
.LFE17:
	.size	M18GetDisplayList, .-M18GetDisplayList
	.section	.text.RcProAmVmBuildHotRows,"ax",@progbits
.global	RcProAmVmBuildHotRows
	.type	RcProAmVmBuildHotRows, @function
RcProAmVmBuildHotRows:
.LFB42:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* epilogue start */
	ret
.LFE42:
	.size	RcProAmVmBuildHotRows, .-RcProAmVmBuildHotRows
	.section	.text.RcProAmVmResetRamTiles,"ax",@progbits
.global	RcProAmVmResetRamTiles
	.type	RcProAmVmResetRamTiles, @function
RcProAmVmResetRamTiles:
.LFB19:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts rcproam_vm_ram_tile_used,__zero_reg__
/* epilogue start */
	ret
.LFE19:
	.size	RcProAmVmResetRamTiles, .-RcProAmVmResetRamTiles
	.section	.text.RcProAmVmFindRamTile,"ax",@progbits
.global	RcProAmVmFindRamTile
	.type	RcProAmVmFindRamTile, @function
RcProAmVmFindRamTile:
.LFB20:
.LVL48:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(-1)
.LVL49:
/* epilogue start */
	ret
.LFE20:
	.size	RcProAmVmFindRamTile, .-RcProAmVmFindRamTile
	.section	.text.RcProAmVmAllocRamTile,"ax",@progbits
.global	RcProAmVmAllocRamTile
	.type	RcProAmVmAllocRamTile, @function
RcProAmVmAllocRamTile:
.LFB44:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(-1)
/* epilogue start */
	ret
.LFE44:
	.size	RcProAmVmAllocRamTile, .-RcProAmVmAllocRamTile
	.section	.text.m18_build_empty_stream,"ax",@progbits
	.type	m18_build_empty_stream, @function
m18_build_empty_stream:
.LFB22:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
.LVL50:
	ldi r30,lo8(rcproam_vm_row_stream)
	ldi r31,hi8(rcproam_vm_row_stream)
	ldi r25,0
	ldi r24,0
.LVL51:
.L38:
	mov r18,r24
	lsl r18
.LVL52:
.LBB36:
	movw r26,r24
	subi r26,lo8(-(rcproam_vm_row_start))
	sbci r27,hi8(-(rcproam_vm_row_start))
	st X,r18
.LVL53:
	ldi r18,lo8(-1)
	st Z,r18
.LVL54:
	std Z+1,__zero_reg__
.LVL55:
	adiw r24,1
.LVL56:
	adiw r30,2
.LVL57:
	cpi r24,22
	cpc r25,__zero_reg__
	brne .L38
/* epilogue start */
.LBE36:
	ret
.LFE22:
	.size	m18_build_empty_stream, .-m18_build_empty_stream
	.section	.text.RcProAmVmBuildRamTileStream,"ax",@progbits
.global	RcProAmVmBuildRamTileStream
	.type	RcProAmVmBuildRamTileStream, @function
RcProAmVmBuildRamTileStream:
.LFB23:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call m18_build_empty_stream
.LVL58:
/* epilogue start */
	ret
.LFE23:
	.size	RcProAmVmBuildRamTileStream, .-RcProAmVmBuildRamTileStream
	.section	.text.RcProAmVmBuildRamTileStreamSorted,"ax",@progbits
.global	RcProAmVmBuildRamTileStreamSorted
	.type	RcProAmVmBuildRamTileStreamSorted, @function
RcProAmVmBuildRamTileStreamSorted:
.LFB46:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call m18_build_empty_stream
/* epilogue start */
	ret
.LFE46:
	.size	RcProAmVmBuildRamTileStreamSorted, .-RcProAmVmBuildRamTileStreamSorted
	.section	.text.m18_init_background_run,"ax",@progbits
.global	m18_init_background_run
	.type	m18_init_background_run, @function
m18_init_background_run:
.LFB25:
.LVL59:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 12) * 2)
1:
.LCFI6:
/* prologue: function */
/* frame size = 0 */
/* stack size = 12 */
.L__stack_usage = 12
	tst r18
	breq .L41
	tst r12
	breq .L41
	mov r28,r18
	cpi r18,lo8(32)
	brlo .L43
	ldi r28,lo8(31)
.L43:
	mov r13,r12
	mov r15,r14
	movw r10,r16
	mov r29,r20
	mov r8,r22
	mov r9,r24
.LVL60:
	mov r18,r28
	call M18TryBackgroundSpan
.LVL61:
	mov r14,r24
.LVL62:
	cpse r24,__zero_reg__
	rjmp .L41
.LVL63:
.L45:
.LBB37:
.LBB38:
	mov r30,r29
	add r30,r14
	add r30,r10
	mov r31,r11
	adc r31,__zero_reg__
	ld r16,Z
.LVL64:
	cpi r16,lo8(-1)
	breq .L44
	ldi r24,lo8(8)
	mul r16,r24
	movw r16,r0
	clr __zero_reg__
.LVL65:
	add r16,r15
	adc r17,__zero_reg__
	ldi r24,3
	1:
	lsl r16
	rol r17
	dec r24
	brne 1b
	subi r16,lo8(-(rcproam_vm_ram_tiles))
	sbci r17,hi8(-(rcproam_vm_ram_tiles))
	mov r18,r13
	mov r20,r15
	mov r22,r9
	mov r24,r29
	add r24,r8
	add r24,r14
	call m18_fetch_bg_rows
.LVL66:
.L44:
.LBE38:
	inc r14
.LVL67:
	cp r14,r28
	brlo .L45
.LVL68:
.L41:
/* epilogue start */
.LBE37:
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(12)
	jmp __epilogue_restores__ + ((18 - 12) * 2)
.LFE25:
	.size	m18_init_background_run, .-m18_init_background_run
	.section	.text.m18_composite_sprite_run_split,"ax",@progbits
.global	m18_composite_sprite_run_split
	.type	m18_composite_sprite_run_split, @function
m18_composite_sprite_run_split:
.LFB32:
.LVL69:
	ldi r26,lo8(14)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)
1:
.LCFI7:
/* prologue: function */
/* frame size = 14 */
/* stack size = 32 */
.L__stack_usage = 32
	movw r30,r24
.LVL70:
.LBB53:
.LBB54:
	or r24,r25
	brne .+2
	rjmp .L55
	ldd r24,Z+8
	ldd r25,Z+9
.LVL71:
	or r24,r25
	brne .+2
	rjmp .L55
	ldd r25,Z+4
	tst r25
	brne .+2
	rjmp .L55
	ldd r24,Z+5
	subi r24,lo8(-(-1))
	cpi r24,lo8(16)
	brlo .+2
	rjmp .L55
	cpi r25,lo8(17)
	brlo .+2
	rjmp .L55
	std Y+6,r15
	std Y+5,r14
	std Y+12,r18
	mov r3,r22
	movw r10,r30
.LVL72:
.LBE54:
.LBE53:
	subi r20,lo8(-(-1))
.LVL73:
	add r20,r22
.LVL74:
	movw r24,r30
	call M18ClipSpriteRun
.LVL75:
	mov r4,r22
.LVL76:
	mov r18,r25
.LVL77:
	tst r24
	breq .L55
.LVL78:
	mov r6,r22
	mov r7,__zero_reg__
.LVL79:
	add r24,r6
	mov r25,r7
	adc r25,__zero_reg__
.LVL80:
	sbiw r24,1
.LVL81:
	mov r8,r23
.LVL82:
	add r18,r23
	clr r19
	rol r19
	movw r20,r18
	subi r20,1
	sbc r21,__zero_reg__
	std Y+10,r21
	std Y+9,r20
.LVL83:
.LBB55:
	movw r26,r10
	adiw r26,6
	ld r2,X
	sbiw r26,6
	cpse r2,__zero_reg__
	rjmp .L58
	adiw r26,4
	ld r2,X
.L58:
.LVL84:
	mov r17,r24
	sub r17,r4
	subi r17,lo8(-(1))
.LVL85:
	movw r30,r10
	ld r24,Z
	ldd r25,Z+1
	add r24,r16
	adc r25,__zero_reg__
	add r24,r6
	adc r25,r7
.LVL86:
	movw r18,r24
	ldi r26,3
	1:
	lsr r19
	ror r18
	dec r26
	brne 1b
	std Y+2,r19
	std Y+1,r18
	ldd r19,Y+1
	std Y+11,r19
.LVL87:
	mov r20,r24
.LVL88:
	andi r20,lo8(7)
	mov r9,r20
.LVL89:
	ldd r24,Z+14
.LVL90:
	andi r24,lo8(1)
	mov r5,r24
.LVL91:
	ldd r22,Z+12
	ldd r23,Z+13
	std Y+4,r23
	std Y+3,r22
.LVL92:
.LBB56:
.LBB57:
	mov r26,r17
	mov r27,r24
	std Y+8,r27
	std Y+7,r26
.LVL93:
.L59:
.LBE57:
	ldd r22,Y+9
	cp r22,r8
	brsh .L83
.LVL94:
.L55:
/* epilogue start */
.LBE56:
.LBE55:
	adiw r28,14
	ldi r30, lo8(18)
	jmp __epilogue_restores__ + ((18 - 18) * 2)
.LVL95:
.L83:
.LBB72:
.LBB71:
.LBB69:
	movw r30,r10
	ldd r16,Z+2
	add r16,r8
.LVL96:
	ldd r18,Z+5
.LVL97:
.LBB58:
.LBB59:
	ldd r24,Z+14
	subi r18,lo8(-(-1))
	sub r18,r8
	sbrs r24,1
.LVL98:
	mov r18,r8
.L60:
.LVL99:
.LBE59:
.LBE58:
	movw r26,r10
	adiw r26,10
	ld r30,X+
	ld r31,X
	sbiw r26,10+1
	sbiw r30,0
	breq .L85
.LBB60:
	adiw r26,7
	ld r24,X
	sbiw r26,7
	adiw r26,4
	ld r19,X
	cpse r24,__zero_reg__
	rjmp .L62
	mov r24,r19
	ldi r25,0
	adiw r24,7
	ldi r23,3
	1:
	lsr r25
	ror r24
	dec r23
	brne 1b
.LVL100:
.L62:
	mul r18,r24
	add r30,r0
	adc r31,r1
	clr __zero_reg__
.LVL101:
.LBB61:
/* #APP */
 ;  1073 "../rcproam_spivram_mode.c" 1
	lpm r27, Z
	
 ;  0 "" 2
.LVL102:
/* #NOAPP */
.LBE61:
	mov r20,r27
	ldi r21,0
	mov r23,r20
	clr r22
	std Y+14,r23
	std Y+13,r22
.LVL103:
	cpi r19,lo8(9)
	brlo .L63
.LVL104:
.LBB62:
	adiw r30,1
.LVL105:
/* #APP */
 ;  1074 "../rcproam_spivram_mode.c" 1
	lpm r30, Z
	
 ;  0 "" 2
.LVL106:
/* #NOAPP */
.LBE62:
	or r22,r30
.LVL107:
	std Y+14,r23
	std Y+13,r22
.LVL108:
.L63:
	ldd r24,Y+13
	ldd r25,Y+14
.LVL109:
	or r24,r25
	brne .L61
.LVL110:
.L64:
.LBE60:
.LBE69:
	inc r8
.LVL111:
	rjmp .L59
.LVL112:
.L85:
.LBB70:
	ldi r26,lo8(-1)
	ldi r27,lo8(-1)
	std Y+14,r27
	std Y+13,r26
.LVL113:
.L61:
	movw r30,r10
	ldd r12,Z+8
	ldd r13,Z+9
	mul r18,r2
	add r12,r0
	adc r13,r1
	clr __zero_reg__
.LVL114:
	tst r5
	brne .+2
	rjmp .L65
	ldd r18,Z+4
	ldi r25,lo8(16)
	sub r25,r18
	ldd r20,Y+13
	ldd r21,Y+14
	rjmp 2f
	1:
	lsr r21
	ror r20
	2:
	dec r25
	brpl 1b
.LVL115:
	mov r0,r6
	rjmp 2f
	1:
	lsr r21
	ror r20
	2:
	dec r0
	brpl 1b
.LVL116:
	std Y+14,r21
	std Y+13,r20
.LVL117:
	mov r24,r4
	com r24
	add r24,r18
	add r12,r24
	adc r13,__zero_reg__
.LVL118:
.L66:
	lds r24,rcproam_vm
	lds r25,rcproam_vm+1
	lds r26,rcproam_vm+2
	lds r27,rcproam_vm+3
	sbiw r24,0
	sbci r26,1
	cpc r27,__zero_reg__
	breq .L67
	lds r22,rcproam_vm+10
	lds r23,rcproam_vm+10+1
	add r22,r16
	adc r23,__zero_reg__
	lds r24,rcproam_vm+8
	lds r25,rcproam_vm+8+1
	add r24,r4
	adc r25,__zero_reg__
	movw r26,r10
	ld r18,X+
	ld r19,X
	mov r20,r5
	add r24,r18
	adc r25,r19
	call JnbForegroundVisible
.LVL119:
	ldd r30,Y+13
	ldd r31,Y+14
	and r30,r24
	and r31,r25
	std Y+14,r31
	std Y+13,r30
.LVL120:
.L67:
	ldd r18,Y+13
	ldd r19,Y+14
	or r18,r19
	brne .+2
	rjmp .L64
	ldd r24,Y+12
	sub r24,r3
	add r16,r24
.LVL121:
	ldd r20,Y+3
	ldd r21,Y+4
	or r20,r21
	brne .+2
	rjmp .L86
	lsl r16
	lsl r16
	lsl r16
	add r16,r9
	ldd r14,Y+7
	ldd r15,Y+8
	ldd r18,Y+5
	ldd r19,Y+6
	ldd r21,Y+1
	add r18,r21
	adc r19,__zero_reg__
	ldd r20,Y+13
	ldd r21,Y+14
	ldd r22,Y+3
	ldd r23,Y+4
	movw r24,r12
	call M18BlitMaterialRow
.LVL122:
	rjmp .L64
.LVL123:
.L65:
	ldd r22,Y+13
	ldd r23,Y+14
	mov r0,r6
	rjmp 2f
	1:
	lsl r22
	rol r23
	2:
	dec r0
	brpl 1b
	std Y+14,r23
	std Y+13,r22
.LVL124:
	add r12,r4
	adc r13,__zero_reg__
.LVL125:
	rjmp .L66
.LVL126:
.L82:
.LBB63:
.LBB64:
	ldi r18,lo8(8)
	sub r18,r19
.LVL127:
	mov r24,r25
	cp r18,r25
	brsh .L70
.LVL128:
	mov r24,r18
.LVL129:
.L70:
	sub r25,r24
.LVL130:
	cpi r20,lo8(31)
	brsh .L71
	ldd r30,Y+5
	ldd r31,Y+6
	add r30,r20
	adc r31,__zero_reg__
	ld r26,Z
.LVL131:
	cpi r26,lo8(-1)
	brne .L72
.LVL132:
.L71:
	mov r18,r24
	ldi r19,0
.LVL133:
	tst r5
	breq .L73
.LVL134:
	ldd r22,Y+13
	ldd r23,Y+14
	rjmp 2f
	1:
	lsr r23
	ror r22
	2:
	dec r24
	brpl 1b
	std Y+14,r23
	std Y+13,r22
.LVL135:
	sub r12,r18
	sbc r13,r19
.LVL136:
.L75:
	subi r20,lo8(-(1))
	ldi r19,0
.L69:
.LVL137:
.LBE64:
	cpse r25,__zero_reg__
	rjmp .L82
	rjmp .L64
.LVL138:
.L73:
.LBB67:
	ldd r26,Y+13
	ldd r27,Y+14
	rjmp 2f
	1:
	lsl r26
	rol r27
	2:
	dec r24
	brpl 1b
	std Y+14,r27
	std Y+13,r26
.LVL139:
	add r12,r18
	adc r13,r19
.LVL140:
	rjmp .L75
.LVL141:
.L72:
	ldi r30,lo8(8)
	mul r26,r30
	movw r26,r0
	clr __zero_reg__
.LVL142:
	add r26,r16
	adc r27,__zero_reg__
	ldi r18,3
	1:
	lsl r26
	rol r27
	dec r18
	brne 1b
	add r26,r19
	adc r27,__zero_reg__
	movw r18,r26
	subi r18,lo8(-(rcproam_vm_ram_tiles))
	sbci r19,hi8(-(rcproam_vm_ram_tiles))
	movw r14,r18
.LVL143:
	tst r5
	breq .L87
	mov r18,r24
	movw r30,r12
.LVL144:
.L78:
	ldd r19,Y+13
	sbrs r19,0
	rjmp .L77
.LVL145:
.LBB65:
/* #APP */
 ;  1147 "../rcproam_spivram_mode.c" 1
	lpm r19, Z
	
 ;  0 "" 2
.LVL146:
/* #NOAPP */
.LBE65:
	movw r26,r14
	st X,r19
.LVL147:
.L77:
	ldd r22,Y+13
	ldd r23,Y+14
	lsr r23
	ror r22
	std Y+14,r23
	std Y+13,r22
.LVL148:
	sbiw r30,1
.LVL149:
	ldi r23,-1
	sub r14,r23
	sbc r15,r23
.LVL150:
	subi r18,lo8(-(-1))
.LVL151:
	brne .L78
	ldi r21,1
	sub r12,r21
	sbc r13,__zero_reg__
	subi r24,lo8(-(-1))
.LVL152:
	sub r12,r24
	sbc r13,__zero_reg__
.LVL153:
	rjmp .L75
.LVL154:
.L87:
	mov r21,r24
	movw r30,r12
.LVL155:
.L76:
	ldd r26,Y+13
	ldd r27,Y+14
	sbrs r27,7
	rjmp .L80
.LVL156:
.LBB66:
/* #APP */
 ;  1150 "../rcproam_spivram_mode.c" 1
	lpm r22, Z
	
 ;  0 "" 2
.LVL157:
/* #NOAPP */
.LBE66:
	movw r18,r30
	sub r18,r12
	sbc r19,r13
	add r18,r14
	adc r19,r15
	movw r26,r18
	st X,r22
.LVL158:
.L80:
	ldd r18,Y+13
	ldd r19,Y+14
	lsl r18
	rol r19
	std Y+14,r19
	std Y+13,r18
.LVL159:
	adiw r30,1
.LVL160:
	subi r21,lo8(-(-1))
.LVL161:
	brne .L76
	ldi r19,-1
	sub r12,r19
	sbc r13,r19
.LVL162:
	subi r24,lo8(-(-1))
.LVL163:
	add r12,r24
	adc r13,__zero_reg__
.LVL164:
	rjmp .L75
.LVL165:
.L86:
.LBE67:
.LBE63:
	ldd r20,Y+11
.LBB68:
	mov r25,r17
	mov r19,r9
	rjmp .L69
.LBE68:
.LBE70:
.LBE71:
.LBE72:
.LFE32:
	.size	m18_composite_sprite_run_split, .-m18_composite_sprite_run_split
	.section	.text.RcProAmVmSelectScanRow,"ax",@progbits
.global	RcProAmVmSelectScanRow
	.type	RcProAmVmSelectScanRow, @function
RcProAmVmSelectScanRow:
.LFB36:
.LVL166:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r30,lo8(rcproam_vm_prearm_addr)
	ldi r31,hi8(rcproam_vm_prearm_addr)
	st Z,__zero_reg__
	std Z+1,__zero_reg__
	std Z+2,__zero_reg__
/* epilogue start */
	ret
.LFE36:
	.size	RcProAmVmSelectScanRow, .-RcProAmVmSelectScanRow
	.section	.text.RcProAmVmPrepareScanline,"ax",@progbits
.global	RcProAmVmPrepareScanline
	.type	RcProAmVmPrepareScanline, @function
RcProAmVmPrepareScanline:
.LFB37:
.LVL167:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,rcproam_vm+13
.LVL168:
	mov r20,r25
	add r20,r24
	clr r21
	rol r21
.LVL169:
	movw r18,r20
	ldi r20,3
	1:
	lsr r19
	ror r18
	dec r20
	brne 1b
.LVL170:
	cpi r18,lo8(22)
	brlo .L109
	ldi r18,lo8(21)
.LVL171:
.L109:
	sts rcproam_vm_scan_source_row,r18
	add r25,r24
.LVL172:
	andi r25,lo8(7)
	sts rcproam_vm_scan_tile_y,r25
	mov r30,r18
	ldi r31,0
	subi r30,lo8(-(rcproam_vm_row_start))
	sbci r31,hi8(-(rcproam_vm_row_start))
	ld r24,Z
.LVL173:
	sts rcproam_vm_scan_row_stream,r24
	lds r24,rcproam_vm+12
	sts rcproam_vm_scan_fine_x,r24
	mov r24,r18
	call RcProAmVmSelectScanRow
.LVL174:
	ldi r24,lo8(1)
	sts rcproam_vm_prearm_enable,r24
/* epilogue start */
	ret
.LFE37:
	.size	RcProAmVmPrepareScanline, .-RcProAmVmPrepareScanline
	.text
.Letext0:
