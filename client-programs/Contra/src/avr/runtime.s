/* AVR assembly baseline derived from src/jungle.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
#include "sprite_layout.inc"
	.global sprite_pixels
	.file	"jungle.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
 ;  GNU C99 (GCC) version 5.4.0 (avr)
 ; 	compiled by GNU C version 11.2.0, GMP version 6.2.1, MPFR version 4.1.0, MPC version 1.2.1
 ;  GGC heuristics: --param ggc-min-expand=100 --param ggc-min-heapsize=131072
 ;  options passed:  -I /home/datastream/dev/uzebox-master/kernel
 ;  -I /home/datastream/dev/uzebox-master/demos/Contra/src
 ;  -I /home/datastream/dev/uzebox-master/demos/Contra/src/net/shared
 ;  -I /home/datastream/dev/uzebox-master/demos/Contra/build/jungle
 ;  -imultilib avr5 -D__AVR_ATmega644__ -D__AVR_DEVICE_NAME__=atmega644
 ;  -D CONTRA_RELEASE=1 -D F_CPU=28636360UL -D VIDEO_MODE=0
 ;  -D VIDEO_MODE_PATH=/home/datastream/dev/uzebox-master/demos/Contra/src/video
 ;  -D INTRO_LOGO=0 -D NO_EEPROM_FORMAT=1 -D SOUND_MIXER=3
 ;  -D CUSTOM_SOUND_MIXER=1 -D NO_CHANNELS=1 -D AUDIO_OUT_HSYNC_CYCLES=207
 ;  -D AUDIO_OUT_VSYNC_CYCLES=66 -D SCROLLING=0 -D UART=0 -D ENABLE_MIXER=0
 ;  -D PF_USE_LSEEK=1
 ;  /home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c
 ;  -mn-flash=1 -mno-skip-bug -mmcu=avr5 -auxbase-strip src/avr/runtime.s
 ;  -Os -O2 -Wall -Wextra -std=gnu99 -fno-common -ffunction-sections
 ;  -fdata-sections -fverbose-asm
 ;  options enabled:  -Wmisspelled-isr -faggressive-loop-optimizations
 ;  -falign-functions -falign-jumps -falign-labels -falign-loops
 ;  -fauto-inc-dec -fbranch-count-reg -fchkp-check-incomplete-type
 ;  -fchkp-check-read -fchkp-check-write -fchkp-instrument-calls
 ;  -fchkp-narrow-bounds -fchkp-optimize -fchkp-store-bounds
 ;  -fchkp-use-static-bounds -fchkp-use-static-const-bounds
 ;  -fchkp-use-wrappers -fcombine-stack-adjustments -fcompare-elim
 ;  -fcprop-registers -fcrossjumping -fcse-follow-jumps -fdata-sections
 ;  -fdefer-pop -fdevirtualize -fdevirtualize-speculatively
 ;  -fdwarf2-cfi-asm -fearly-inlining -feliminate-unused-debug-types
 ;  -fexpensive-optimizations -fforward-propagate -ffunction-cse
 ;  -ffunction-sections -fgcse -fgcse-lm -fgnu-runtime -fgnu-unique
 ;  -fguess-branch-probability -fhoist-adjacent-loads -fident
 ;  -fif-conversion -fif-conversion2 -findirect-inlining -finline
 ;  -finline-atomics -finline-functions-called-once
 ;  -finline-small-functions -fipa-cp -fipa-cp-alignment -fipa-icf
 ;  -fipa-icf-functions -fipa-icf-variables -fipa-profile -fipa-pure-const
 ;  -fipa-ra -fipa-reference -fipa-sra -fira-hoist-pressure
 ;  -fira-share-save-slots -fira-share-spill-slots
 ;  -fisolate-erroneous-paths-dereference -fivopts -fkeep-static-consts
 ;  -fleading-underscore -flifetime-dse -flra-remat -flto-odr-type-merging
 ;  -fmath-errno -fmerge-constants -fmerge-debug-strings
 ;  -fmove-loop-invariants -fomit-frame-pointer -foptimize-sibling-calls
 ;  -foptimize-strlen -fpartial-inlining -fpeephole -fpeephole2
 ;  -fprefetch-loop-arrays -freg-struct-return -freorder-blocks
 ;  -freorder-functions -frerun-cse-after-loop
 ;  -fsched-critical-path-heuristic -fsched-dep-count-heuristic
 ;  -fsched-group-heuristic -fsched-interblock -fsched-last-insn-heuristic
 ;  -fsched-rank-heuristic -fsched-spec -fsched-spec-insn-heuristic
 ;  -fsched-stalled-insns-dep -fschedule-fusion -fsemantic-interposition
 ;  -fshow-column -fshrink-wrap -fsigned-zeros -fsplit-ivs-in-unroller
 ;  -fsplit-wide-types -fssa-phiopt -fstdarg-opt -fstrict-aliasing
 ;  -fstrict-overflow -fstrict-volatile-bitfields -fsync-libcalls
 ;  -fthread-jumps -ftoplevel-reorder -ftrapping-math -ftree-bit-ccp
 ;  -ftree-builtin-call-dce -ftree-ccp -ftree-ch -ftree-coalesce-vars
 ;  -ftree-copy-prop -ftree-copyrename -ftree-dce -ftree-dominator-opts
 ;  -ftree-dse -ftree-forwprop -ftree-fre -ftree-loop-if-convert
 ;  -ftree-loop-im -ftree-loop-ivcanon -ftree-loop-optimize
 ;  -ftree-parallelize-loops= -ftree-phiprop -ftree-pre -ftree-pta
 ;  -ftree-reassoc -ftree-scev-cprop -ftree-sink -ftree-slsr -ftree-sra
 ;  -ftree-switch-conversion -ftree-tail-merge -ftree-ter -ftree-vrp
 ;  -funit-at-a-time -fverbose-asm -fzero-initialized-in-bss

	.section	.text.bus_wait,"ax",@progbits
	.type	bus_wait, @function
bus_wait:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,65	 ;  n,
	cpc r25,__zero_reg__	 ;  n
	brlo .L5	 ; ,
	cpi r24,-103	 ;  n,
	cpc r25,__zero_reg__	 ;  n
	brlo .L6	 ; ,
	cpi r24,-23	 ;  n,
	cpc r25,__zero_reg__	 ;  n
	brsh .L16	 ; ,
	ldi r18,lo8(3)	 ;  margin,
	rjmp .L2	 ; 
.L5:
	ldi r18,lo8(1)	 ;  margin,
.L2:
	ldi r19,0	 ;  D.4641
	subi r18,24	 ;  D.4641,
	sbci r19,-1	 ;  D.4641,
	rjmp .L4	 ; 
.L17:
	lds r24,sync_phase	 ;  D.4640, sync_phase
	tst r24	 ;  D.4640
	breq .L1	 ; ,
	lds r24,sync_pulse	 ;  D.4640, sync_pulse
	cpi r24,lo8(8)	 ;  D.4640,
	brlo .L1	 ; ,
	lds r24,sync_pulse	 ;  D.4640, sync_pulse
	ldi r25,0	 ;  D.4641
	cp r18,r24	 ;  D.4641, D.4641
	cpc r19,r25	 ;  D.4641, D.4641
	brlt .L1	 ; ,
.L4:
	lds r24,video_ready	 ;  D.4640, video_ready
	cpse r24,__zero_reg__	 ;  D.4640,
	rjmp .L17	 ; 
.L1:
	ret
.L6:
	ldi r18,lo8(2)	 ;  margin,
	rjmp .L2	 ; 
.L16:
	ldi r18,lo8(4)	 ;  margin,
	rjmp .L2	 ; 
	.size	bus_wait, .-bus_wait
#include "renderer_mark.inc"
	.section	.text.add_actor.part.1,"ax",@progbits
	.type	add_actor.part.1, @function
add_actor.part.1:
	push r10	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	mov r30,r20	 ;  D.4705, code
	ldi r31,0	 ;  D.4705
	subi r30,lo8(-(sprite_code_to_id))	 ;  D.4706,
	sbci r31,hi8(-(sprite_code_to_id))	 ;  D.4706,
/* #APP */
 ;  401 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
    mov r20,r30
    add r20,r18
	ldi r21,0	 ;  id
    /* Opaque tiles are all 16x16 and centered; only others have table rows. */
    ldi r26,-8
    ldi r30,-8
    ldi r28,16
    ldi r17,8
    cpi r20,OPAQUE_SPRITE_FIRST
    brsh .Lactor_size
    movw r30,r20
    subi r30,lo8(-(sprite_height))
    sbci r31,hi8(-(sprite_height))
    lpm r28,Z
    movw r30,r20
    subi r30,lo8(-(sprite_width))
    sbci r31,hi8(-(sprite_width))
    lpm r17,Z
    movw r30,r20
    subi r30,lo8(-(sprite_origin))
    sbci r31,hi8(-(sprite_origin))
    lpm r30,Z
    mov r26,r30
    swap r26
    andi r26,0x0e
    subi r26,10
    andi r30,31
    subi r30,14
.Lactor_size:
	movw r18,r22	 ;  D.4708, y
	subi r18,16	 ;  D.4708,
	sbc r19,__zero_reg__	 ;  D.4708
	sbrc r19,7	 ;  D.4708,
	rjmp .L53	 ; 
.L43:
	movw r22,r18	 ;  D.4708, D.4708
	asr r23	 ;  D.4708
	ror r22	 ;  D.4708
	add r22,r30	 ;  top, __result
	adc r23,__zero_reg__	 ;  top
	sbrc r30,7	 ;  __result
	dec r23	 ;  top
	sbrc r23,7	 ;  top,
	rjmp .L54	 ; 
	cpi r22,112	 ;  top,
	cpc r23,__zero_reg__	 ;  top
	brlt .+2	 ; 
	rjmp .L42	 ; 
	mov r19,__zero_reg__	 ;  skip
.L46:
	lds r30,jungle_game+282	 ;  jungle_game.camera, jungle_game.camera
	lds r31,jungle_game+282+1	 ;  jungle_game.camera, jungle_game.camera
	lsr r31	 ;  D.4707
	ror r30	 ;  D.4707
	lsr r31	 ;  D.4707
	ror r30	 ;  D.4707
	lsr r25	 ;  D.4707
	ror r24	 ;  D.4707
	add r24,r26	 ;  left, __result
	adc r25,__zero_reg__	 ;  left
	sbrc r26,7	 ;  __result
	dec r25	 ;  left
	sbrc r25,7	 ;  left,
	rjmp .L55	 ; 
.L47:
	asr r25	 ;  D.4708
	ror r24	 ;  D.4708
	sub r24,r30	 ;  relative, D.4707
	sbc r25,r31	 ;  relative, D.4707
	sbrc r25,7	 ;  relative,
	rjmp .L56	 ; 
	cpi r24,64	 ;  relative,
	cpc r25,__zero_reg__	 ;  relative
	brlt .+2	 ; 
	rjmp .L42	 ; 
	mov r27,r24	 ;  D.4711, relative
	mov r16,r17	 ;  w, w
	mov r10,__zero_reg__	 ;  D.4707
.L49:
	add r24,r16	 ;  D.4708, w
	adc r25,__zero_reg__	 ;  D.4708
	cpi r24,65	 ;  D.4708,
	cpc r25,__zero_reg__	 ;  D.4708
	brlt .L50	 ; ,
	ldi r16,lo8(64)	 ;  tmp137,
	sub r16,r27	 ;  w, D.4711
.L50:
	movw r24,r22	 ;  D.4708, top
	add r24,r28	 ;  D.4708, h
	adc r25,__zero_reg__	 ;  D.4708
	cpi r24,113	 ;  D.4708,
	cpc r25,__zero_reg__	 ;  D.4708
	brlt .L52	 ; ,
	ldi r28,lo8(112)	 ;  tmp140,
	sub r28,r22	 ;  h, top
.L52:
	lds r26,jungle_object_count	 ;  D.4711, jungle_object_count
	ldi r24,lo8(1)	 ;  D.4711,
	add r24,r26	 ;  D.4711, D.4711
	sts jungle_object_count,r24	 ;  jungle_object_count, D.4711
    ldi r18,5
    mul r26,r18
    movw r30,r0
    clr r1
	subi r30,lo8(-(objects))	 ;  tmp145,
	sbci r31,hi8(-(objects))	 ;  tmp145,
    /* draw_view_byte belongs to this same retryable object snapshot. */
    lds r18,draw_view_byte
	add r18,r27	 ;  D.4711, D.4711
	st Z,r18	 ;  objects[_60].x, D.4711
	std Z+1,r22	 ;  objects[_60].y, D.4711
	std Z+2,r16	 ;  objects[_60].w, w
	std Z+3,r28	 ;  objects[_60].h, h
	std Z+4,r20	 ;  objects[_60].id, id
    cpi r20,OPAQUE_SPRITE_FIRST
    brsh .Lactor_opaque_offset
    movw r30,r20
    lsl r30
    rol r31
    subi r30,lo8(-(sprite_offsets))
    sbci r31,hi8(-(sprite_offsets))
    lpm r24,Z+
    lpm r25,Z
    rjmp .Lactor_offset
.Lactor_opaque_offset:
    mov r25,r20
    subi r25,OPAQUE_SPRITE_FIRST
    clr r24
    lsr r25
    ror r24
    subi r24,lo8(-(OPAQUE_SPRITE_OFFSET))
    sbci r25,hi8(-(OPAQUE_SPRITE_OFFSET))
.Lactor_offset:
    mov r30,r26
    clr r31
	lsl r30	 ;  tmp181
	subi r30,lo8(-(object_offsets))	 ;  tmp182,
	sbci r31,hi8(-(object_offsets))	 ;  tmp182,
	mul r19,r17	 ;  skip, w
    add r24,r0
    adc r25,r1
    clr r1
    add r24,r10
    adc r25,r1
	std Z+1,r25	 ;  object_offsets, D.4707
	st Z,r24	 ;  object_offsets, D.4707
    mov r30,r26
    clr r31
	subi r30,lo8(-(object_stride))	 ;  tmp187,
	sbci r31,hi8(-(object_stride))	 ;  tmp187,
	st Z,r17	 ;  object_stride, w
.L42:
/* epilogue start */
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r10	 ; 
	ret
.L54:
	mov r19,r22	 ;  skip,
	neg r19	 ;  skip
	cp r19,r28	 ;  skip, h
	brsh .L42	 ; ,
	add r28,r22	 ;  h, top
	ldi r22,0	 ;  top
	ldi r23,0	 ;  top
	rjmp .L46	 ; 
.L53:
	subi r18,-1	 ;  D.4708,
	sbci r19,-1	 ;  D.4708,
	rjmp .L43	 ; 
.L56:
	mov r10,r24	 ;  skip_x,
	neg r10	 ;  skip_x
	cp r10,r17	 ;  skip_x, w
	brsh .L42	 ; ,
	mov r16,r17	 ;  w, w
	add r16,r24	 ;  w, relative
	mov r27,__zero_reg__	 ;  D.4711
	ldi r24,0	 ;  relative
	ldi r25,0	 ;  relative
	rjmp .L49	 ; 
.L55:
	adiw r24,1	 ;  left,
	rjmp .L47	 ; 
	.size	add_actor.part.1, .-add_actor.part.1
/* Draw flying laser pieces as the NES sprites 23 (up), 24 (flat) and 25
 * (slanted, mirrored when it leans the other way). */
    .section .text.add_lasers,"ax",@progbits
add_lasers:
    push r28
    push r29
    push r17
    ldi r28,lo8(jungle_game+128)
    ldi r29,hi8(jungle_game+128)
    ldi r17,10
.Llaser_next:
    ldd r24,Y+10
    cpi r24,5
    brne .Llaser_skip
    lds r24,jungle_object_count
    cpi r24,16
    brsh .Llaser_done
    ldi r18,0
    ldd r24,Y+5
    ldd r25,Y+7
    ldi r20,0x23
    tst r24
    breq .Llaser_add
    ldi r20,0x24
    tst r25
    breq .Llaser_add
    ldi r20,0x25
    eor r24,r25
    sbrc r24,7
    ldi r18,1
.Llaser_add:
    ldd r22,Y+2
    ldd r23,Y+3
    ld r24,Y
    ldd r25,Y+1
    call add_actor.part.1
.Llaser_skip:
    adiw r28,11
    dec r17
    brne .Llaser_next
.Llaser_done:
    pop r17
    pop r29
    pop r28
    ret
    .size add_lasers,.-add_lasers
	.section	.text.text_row.part.2,"ax",@progbits
	.type	text_row.part.2, @function
text_row.part.2:
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	sub r24,r22	 ;  row, top
	tst r18	 ;  selected
	breq .L58	 ; ,
	ldi r25,lo8(-18)	 ;  tmp90,
	sts work+1,r25	 ;  work, tmp90
.L58:
	ldi r22,lo8(1)	 ;  tmp92,
	ldi r23,0	 ; 
	rjmp 2f
	1:
	lsl r22	 ;  D.4744
	rol r23	 ;  D.4744
	2:
	dec r24	 ;  row
	brpl 1b
	movw r16,r20	 ; ,
	ldi r28,lo8(8)	 ;  ivtmp.375,
	ldi r29,0	 ;  ivtmp.375
.L62:
	movw r30,r16	 ; , ivtmp.374
/* #APP */
 ;  591 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	lpm r25, Z	 ;  ch
	
 ;  0 "" 2
/* #NOAPP */
	tst r25	 ;  ch
	breq .L57	 ; ,
	ldi r24,lo8(-65)	 ;  glyph,
	add r24,r25	 ;  glyph, ch
	cpi r24,lo8(26)	 ;  glyph,
	brlo .L60	 ; ,
	ldi r24,lo8(-48)	 ;  D.4743,
	add r24,r25	 ;  D.4743, ch
	cpi r24,lo8(10)	 ;  D.4743,
	brsh .L67	 ; ,
	ldi r24,lo8(-22)	 ;  glyph,
	add r24,r25	 ;  glyph, ch
.L60:
	ldi r31,lo8(5)	 ; ,
	mul r24,r31	 ;  glyph,
	movw r24,r0	 ;  D.4748
	clr __zero_reg__
	movw r30,r24	 ;  ivtmp.363, D.4748
	subi r30,lo8(-(menu_font))	 ;  ivtmp.363,
	sbci r31,hi8(-(menu_font))	 ;  ivtmp.363,
	movw r18,r24	 ;  D.4746, D.4748
	subi r18,lo8(-(menu_font+5))	 ;  D.4746,
	sbci r19,hi8(-(menu_font+5))	 ;  D.4746,
	movw r20,r28	 ;  D.4742, ivtmp.375
	subi r20,lo8(menu_font)	 ;  D.4742,
	sbci r21,hi8(menu_font)	 ;  D.4742,
	sub r20,r24	 ;  D.4742, D.4748
	sbc r21,r25	 ;  D.4742, D.4748
.L66:
/* #APP */
 ;  594 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	lpm r24, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r25,0	 ;  D.4744
	and r24,r22	 ;  D.4744, D.4744
	and r25,r23	 ;  D.4744, D.4744
	or r24,r25	 ;  D.4744
	breq .L64	 ; ,
	movw r14,r20	 ;  D.4744, D.4742
	add r14,r30	 ;  D.4744, ivtmp.363
	adc r15,r31	 ;  D.4744, ivtmp.363
	movw r26,r14	 ;  D.4744, D.4744
	asr r27	 ;  D.4744
	ror r26	 ;  D.4744
	subi r26,lo8(-(work))	 ;  tmp108,
	sbci r27,hi8(-(work))	 ;  tmp108,
	ld r25,X	 ;  D.4745, work
	sbrs r14,0	 ;  D.4744,
	rjmp .L68	 ; 
	ldi r24,lo8(14)	 ;  D.4745,
.L65:
	or r24,r25	 ;  D.4745, D.4745
	st X,r24	 ;  work, D.4745
.L64:
	adiw r30,1	 ;  ivtmp.363,
	cp r18,r30	 ;  D.4746, ivtmp.363
	cpc r19,r31	 ;  D.4746, ivtmp.363
	brne .L66	 ; ,
.L67:
	subi r16,-1	 ;  ivtmp.374,
	sbci r17,-1	 ;  ivtmp.374,
	adiw r28,6	 ;  ivtmp.375,
	cpi r28,122	 ;  ivtmp.375,
	cpc r29,__zero_reg__	 ;  ivtmp.375
	breq .+2	 ; 
	rjmp .L62	 ; 
.L57:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	ret
.L68:
	ldi r24,lo8(-32)	 ;  D.4745,
	rjmp .L65	 ; 
	.size	text_row.part.2, .-text_row.part.2
	.section	.text.audio_tick,"ax",@progbits
	.type	audio_tick, @function
audio_tick:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	lds r24,jungle_fields	 ;  D.4759, jungle_fields
	lds r25,jungle_fields+1	 ;  D.4759, jungle_fields
	adiw r24,1	 ;  D.4759,
	sts jungle_fields+1,r25	 ;  jungle_fields, D.4759
	sts jungle_fields,r24	 ;  jungle_fields, D.4759
	ldi r24,lo8(1)	 ;  tmp94,
	sts network_poll_due,r24	 ;  network_poll_due, tmp94
	sts projectile_due,r24	 ;  projectile_due, tmp94
	lds r24,jungle_fields	 ;  D.4759, jungle_fields
	lds r25,jungle_fields+1	 ;  D.4759, jungle_fields
	sbrs r24,0	 ;  D.4759,
	rjmp .L97	 ; 
	ldi r24,lo8(7)	 ;  D.4758,
	sts jungle_palette,r24	 ;  jungle_palette, D.4758
	lds r24,runtime_ready	 ;  D.4760, runtime_ready
	cpse r24,__zero_reg__	 ;  D.4760,
	rjmp .L119	 ; 
.L77:
/* epilogue start */
	pop r28	 ; 
	ret
.L97:
	ldi r24,lo8(63)	 ;  D.4758,
	sts jungle_palette,r24	 ;  jungle_palette, D.4758
	lds r24,runtime_ready	 ;  D.4760, runtime_ready
	tst r24	 ;  D.4760
	breq .L77	 ; ,
.L119:
	ldi r24,lo8(1)	 ;  tmp98,
	sts audio_due,r24	 ;  audio_due, tmp98
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	lds r24,jungle_logic_ticks	 ;  D.4759, jungle_logic_ticks
	lds r25,jungle_logic_ticks+1	 ;  D.4759, jungle_logic_ticks
	adiw r24,1	 ;  D.4759,
	sts jungle_logic_ticks+1,r25	 ;  jungle_logic_ticks, D.4759
	sts jungle_logic_ticks,r24	 ;  jungle_logic_ticks, D.4759
	lds r24,jungle_loading	 ;  D.4760, jungle_loading
	tst r24	 ;  D.4760
	brne .+2	 ; 
	rjmp .L120	 ; 
.L99:
	ldi r24,0	 ;  stepped
.L81:
	lds r18,jungle_game+282	 ;  jungle_game.camera, jungle_game.camera
	lds r19,jungle_game+282+1	 ;  jungle_game.camera, jungle_game.camera
	lsr r19	 ;  D.4759
	ror r18	 ;  D.4759
	sts jungle_camera+1,r19	 ;  jungle_camera, D.4759
	sts jungle_camera,r18	 ;  jungle_camera, D.4759
/* #APP */
 ;  182 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	.global JungleLogicDone
JungleLogicDone:
 ;  0 "" 2
/* #NOAPP */
	lds r25,audio_tail	 ;  tail, audio_tail
	lds r18,audio_head	 ;  D.4760, audio_head
	cp r25,r18	 ;  tail, D.4760
	brne .+2	 ; 
	rjmp .L121	 ; 
	ldi r18,lo8(16)	 ; ,
	mul r25,r18	 ;  tail,
	movw r30,r0	 ;  tmp103
	clr __zero_reg__
	subi r30,lo8(-(audio_queue))	 ;  r,
	sbci r31,hi8(-(audio_queue))	 ;  r,
	ld r18,Z	 ;  D.4760, *r_30
	sts ApuPulse1StepLo,r18	 ;  ApuPulse1StepLo, D.4760
	ldd r18,Z+1	 ;  D.4760, MEM[(u8 *)r_30 + 1B]
	sts ApuPulse1StepHi,r18	 ;  ApuPulse1StepHi, D.4760
	ldd r18,Z+2	 ;  D.4760, MEM[(u8 *)r_30 + 2B]
	sts ApuPulse1Amp,r18	 ;  ApuPulse1Amp, D.4760
	ldd r18,Z+3	 ;  D.4760, MEM[(u8 *)r_30 + 3B]
	sts ApuPulse1DutyLimit,r18	 ;  ApuPulse1DutyLimit, D.4760
	ldd r18,Z+4	 ;  D.4760, MEM[(u8 *)r_30 + 4B]
	sts ApuPulse2StepLo,r18	 ;  ApuPulse2StepLo, D.4760
	ldd r18,Z+5	 ;  D.4760, MEM[(u8 *)r_30 + 5B]
	sts ApuPulse2StepHi,r18	 ;  ApuPulse2StepHi, D.4760
	ldd r18,Z+6	 ;  D.4760, MEM[(u8 *)r_30 + 6B]
	sts ApuPulse2Amp,r18	 ;  ApuPulse2Amp, D.4760
	ldd r18,Z+7	 ;  D.4760, MEM[(u8 *)r_30 + 7B]
	sts ApuPulse2DutyLimit,r18	 ;  ApuPulse2DutyLimit, D.4760
	ldd r18,Z+8	 ;  D.4760, MEM[(u8 *)r_30 + 8B]
	sts ApuTriStepLo,r18	 ;  ApuTriStepLo, D.4760
	ldd r18,Z+9	 ;  D.4760, MEM[(u8 *)r_30 + 9B]
	sts ApuTriStepHi,r18	 ;  ApuTriStepHi, D.4760
	ldd r18,Z+10	 ;  D.4760, MEM[(u8 *)r_30 + 10B]
	sts ApuTriAmp,r18	 ;  ApuTriAmp, D.4760
	ldd r18,Z+11	 ;  D.4760, MEM[(u8 *)r_30 + 11B]
	sts ApuNoiseAmp,r18	 ;  ApuNoiseAmp, D.4760
	ldd r18,Z+12	 ;  D.4760, MEM[(u8 *)r_30 + 12B]
	sts ApuNoiseReload8,r18	 ;  ApuNoiseReload8, D.4760
	ldd r18,Z+13	 ;  D.4760, MEM[(u8 *)r_30 + 13B]
	sts ApuNoiseMode,r18	 ;  ApuNoiseMode, D.4760
	ldd r18,Z+14	 ;  D.4760, MEM[(u8 *)r_30 + 14B]
	sbrs r18,0	 ;  D.4760,
	rjmp .L85	 ; 
	sts ApuPulse1PhaseHi,__zero_reg__	 ;  ApuPulse1PhaseHi,
	sts ApuPulse1PhaseLo,__zero_reg__	 ;  ApuPulse1PhaseLo,
.L85:
	sbrs r18,1	 ;  D.4760,
	rjmp .L86	 ; 
	sts ApuPulse2PhaseHi,__zero_reg__	 ;  ApuPulse2PhaseHi,
	sts ApuPulse2PhaseLo,__zero_reg__	 ;  ApuPulse2PhaseLo,
.L86:
	sbrs r18,2	 ;  D.4760,
	rjmp .L87	 ; 
	sts ApuTriPhaseHi,__zero_reg__	 ;  ApuTriPhaseHi,
	sts ApuTriPhaseLo,__zero_reg__	 ;  ApuTriPhaseLo,
.L87:
	ldd r18,Z+15	 ;  D.4760, MEM[(u8 *)r_30 + 15B]
	cpse r18,__zero_reg__	 ;  D.4760
	sts sample_request,r18	 ;  sample_request, D.4760
.L88:
	subi r25,lo8(-(1))	 ;  D.4762,
	andi r25,lo8(15)	 ;  D.4760,
	sts audio_tail,r25	 ;  audio_tail, D.4760
	tst r24	 ;  stepped
	breq .L91	 ; ,
	lds r24,jungle_game+334	 ;  D.4760, jungle_game.events
	tst r24	 ;  D.4760
	breq .L91	 ; ,
	sts effect_kind,r24	 ;  effect_kind, D.4760
	andi r24,lo8(28)	 ;  D.4760,
	brne .+2	 ; 
	rjmp .L100	 ; 
	ldi r24,lo8(12)	 ;  D.4758,
.L90:
	subi r24,lo8(-(-1))	 ;  D.4760,
	sts effect_timer,r24	 ;  effect_timer, D.4760
	lds r24,effect_kind	 ;  D.4760, effect_kind
	sbrc r24,3	 ;  D.4760,
	rjmp .L122	 ; 
	andi r24,lo8(20)	 ;  D.4760,
	breq .L123	 ; ,
	ldi r24,lo8(14)	 ;  tmp118,
	sts ApuNoiseAmp,r24	 ;  ApuNoiseAmp, tmp118
	ldi r24,lo8(31)	 ;  D.4763,
.L96:
	sts ApuNoiseReload8,r24	 ;  ApuNoiseReload8, D.4763
	sts ApuNoiseMode,__zero_reg__	 ;  ApuNoiseMode,
/* epilogue start */
	pop r28	 ; 
	ret
.L91:
	lds r24,effect_timer	 ;  D.4758, effect_timer
	cpse r24,__zero_reg__	 ;  D.4758,
	rjmp .L90	 ; 
/* epilogue start */
	pop r28	 ; 
	ret
.L120:
	lds r24,runtime_mode	 ;  D.4760, runtime_mode
	cpi r24,lo8(1)	 ;  D.4760,
	breq .L124	 ; ,
	lds r24,runtime_mode	 ;  D.4760, runtime_mode
	cpi r24,lo8(2)	 ;  D.4760,
	breq .+2	 ; 
	rjmp .L99	 ; 
	call NetworkTick	 ; 
	rjmp .L81	 ; 
.L121:
	lds r24,jungle_loading	 ;  D.4760, jungle_loading
	cpse r24,__zero_reg__	 ;  D.4760,
	rjmp .L77	 ; 
	lds r24,audio_underruns	 ;  D.4760, audio_underruns
	subi r24,lo8(-(1))	 ;  D.4760,
	sts audio_underruns,r24	 ;  audio_underruns, D.4760
	rjmp .L77	 ; 
.L122:
	ldi r24,lo8(8)	 ;  tmp113,
	sts ApuPulse2StepHi,r24	 ;  ApuPulse2StepHi, tmp113
	sts ApuPulse2StepLo,__zero_reg__	 ;  ApuPulse2StepLo,
	ldi r24,lo8(10)	 ;  tmp114,
	sts ApuPulse2Amp,r24	 ;  ApuPulse2Amp, tmp114
	ldi r24,lo8(64)	 ;  tmp115,
	sts ApuPulse2DutyLimit,r24	 ;  ApuPulse2DutyLimit, tmp115
	rjmp .L77	 ; 
.L123:
	ldi r24,lo8(7)	 ;  tmp117,
	sts ApuNoiseAmp,r24	 ;  ApuNoiseAmp, tmp117
	ldi r24,lo8(3)	 ;  D.4763,
	rjmp .L96	 ; 
.L100:
	ldi r24,lo8(3)	 ;  D.4758,
	rjmp .L90	 ; 
.L124:
	call GamePad	 ; 
	mov r28,r24	 ;  D.4760,
	ldi r24,0	 ; 
	call GamePad	 ; 
	mov r22,r28	 ; , D.4760
	call JungleGameTickPair	 ; 
	ldi r24,lo8(1)	 ;  stepped,
	rjmp .L81	 ; 
	.size	audio_tick, .-audio_tick
	.section	.text.service_projectiles.part.5,"ax",@progbits
	.type	service_projectiles.part.5, @function
service_projectiles.part.5:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r22,video_xbyte	 ;  D.4766, video_xbyte
	lds r25,video_high	 ;  D.4766, video_high
	ldi r24,lo8(1)	 ;  D.4767,
	cpse r25,__zero_reg__	 ;  D.4766,
	rjmp .L126	 ; 
	ldi r24,0	 ;  D.4767
.L126:
	call ProjectilesErase	 ; 
	call ProjectilesSnapshot	 ; 
	lds r25,video_high	 ;  D.4766, video_high
	lds r22,front_camera_world	 ;  front_camera_world, front_camera_world
	lds r23,front_camera_world+1	 ;  front_camera_world, front_camera_world
	ldi r24,lo8(1)	 ;  D.4767,
	cpse r25,__zero_reg__	 ;  D.4766,
	rjmp .L127	 ; 
	ldi r24,0	 ;  D.4767
.L127:
	call ProjectilesDraw	 ; 
	lds r24,jungle_projectile_presented	 ;  D.4768, jungle_projectile_presented
	lds r25,jungle_projectile_presented+1	 ;  D.4768, jungle_projectile_presented
	adiw r24,1	 ;  D.4768,
	sts jungle_projectile_presented+1,r25	 ;  jungle_projectile_presented, D.4768
	sts jungle_projectile_presented,r24	 ;  jungle_projectile_presented, D.4768
/* #APP */
 ;  578 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	.global JungleProjectilesPresented
JungleProjectilesPresented:
 ;  0 "" 2
/* #NOAPP */
	ret
	.size	service_projectiles.part.5, .-service_projectiles.part.5
	.section	.text.service_projectiles,"ax",@progbits
	.type	service_projectiles, @function
service_projectiles:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts projectile_due,__zero_reg__	 ;  projectile_due,
	lds r24,video_ready	 ;  D.4777, video_ready
	tst r24	 ;  D.4777
	breq .L128	 ; ,
	lds r24,jungle_loading	 ;  D.4777, jungle_loading
	cpse r24,__zero_reg__	 ;  D.4777,
	rjmp .L128	 ; 
	lds r24,result_screen	 ;  result_screen, result_screen
	cpse r24,__zero_reg__	 ;  result_screen,
	rjmp .L128	 ; 
	lds r24,runtime_mode	 ;  D.4777, runtime_mode
	cpi r24,lo8(1)	 ;  D.4777,
	breq .L132	 ; ,
	lds r24,runtime_mode	 ;  D.4777, runtime_mode
	cpi r24,lo8(2)	 ;  D.4777,
	breq .L132	 ; ,
.L128:
	ret
.L132:
	in r18,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r24,jungle_fields	 ;  value, jungle_fields
	lds r25,jungle_fields+1	 ;  value, jungle_fields
	out __SREG__,r18	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	lds r18,last_present	 ;  last_present, last_present
	lds r19,last_present+1	 ;  last_present, last_present
	sub r24,r18	 ;  D.4778, last_present
	sbc r25,r19	 ;  D.4778, last_present
	sbiw r24,1	 ;  D.4778,
	brne .L128	 ; ,
	jmp service_projectiles.part.5	 ; 
	.size	service_projectiles, .-service_projectiles
	.section	.text.write_stage_row.constprop.6,"ax",@progbits
	.type	write_stage_row.constprop.6, @function
write_stage_row.constprop.6:
    /* Fixed source work[]; bus_wait preserves X and the count in r23:r22. */
    movw r26,r24
    movw r24,r22
    call bus_wait
    movw r18,r22
    movw r22,r26
    ldi r20,lo8(work)
    ldi r21,hi8(work)
    ldi r24,0
    ldi r25,1
    sts video_busy,r25
    call SpiRamWriteFrom
    sts video_busy,r1
    ret

	.size	write_stage_row.constprop.6, .-write_stage_row.constprop.6
	.section	.text.refill_audio,"ax",@progbits
	.type	refill_audio, @function
refill_audio:
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 8 */
.L__stack_usage = 8
	sts audio_due,__zero_reg__	 ;  audio_due,
	lds r28,audio_head	 ;  D.4792, audio_head
	subi r28,lo8(-(1))	 ;  D.4793,
	andi r28,lo8(15)	 ;  next,
	lds r24,audio_tail	 ;  D.4792, audio_tail
	cp r28,r24	 ;  next, D.4792
	brne .+2	 ; 
	rjmp .L144	 ; 
	ldi r17,lo8(1)	 ;  tmp183,
	rjmp .L155	 ; 
.L159:
	sts audio_frame+1,r25	 ;  audio_frame, D.4796
	sts audio_frame,r24	 ;  audio_frame, D.4796
.L142:
	sts audio_head,r28	 ;  audio_head, next
	lds r28,audio_head	 ;  D.4792, audio_head
	subi r28,lo8(-(1))	 ;  D.4793,
	andi r28,lo8(15)	 ;  next,
	lds r24,audio_tail	 ;  D.4792, audio_tail
	cp r24,r28	 ;  D.4792, next
	brne .+2	 ; 
	rjmp .L144	 ; 
.L155:
	lds r29,audio_head	 ;  D.4792, audio_head
	lds r12,audio_frame	 ;  audio_frame, audio_frame
	lds r13,audio_frame+1	 ;  audio_frame, audio_frame
	mov r14,__zero_reg__	 ;  D.4797
	mov r15,__zero_reg__	 ;  D.4797
	ldi r18,16	 ; ,
	add r13,r18	 ;  D.4797,
	adc r14,__zero_reg__	 ;  D.4797
	adc r15,__zero_reg__	 ;  D.4797
	lsl r12	 ;  tmp124
	rol r13	 ;  tmp124
	rol r14	 ;  tmp124
	rol r15	 ;  tmp124
	lsl r12	 ;  tmp124
	rol r13	 ;  tmp124
	rol r14	 ;  tmp124
	rol r15	 ;  tmp124
	lsl r12	 ;  tmp126
	rol r13	 ;  tmp126
	rol r14	 ;  tmp126
	rol r15	 ;  tmp126
	lsl r12	 ;  tmp126
	rol r13	 ;  tmp126
	rol r14	 ;  tmp126
	rol r15	 ;  tmp126
	ldi r24,lo8(16)	 ; ,
	ldi r25,0	 ; 
	call bus_wait	 ; 
	sts video_busy,r17	 ;  video_busy, tmp183
	ldi r24,lo8(16)	 ; ,
	mul r29,r24	 ;  D.4792,
	movw r20,r0	 ;  tmp129
	clr __zero_reg__
	subi r20,lo8(-(audio_queue))	 ;  D.4795,
	sbci r21,hi8(-(audio_queue))	 ;  D.4795,
	ldi r18,lo8(16)	 ; ,
	ldi r19,0	 ; 
	movw r22,r12	 ; , tmp126
	mov r24,r14	 ; ,
	call SpiRamReadInto	 ; 
	sts video_busy,__zero_reg__	 ;  video_busy,
	lds r24,audio_frame	 ;  audio_frame, audio_frame
	lds r25,audio_frame+1	 ;  audio_frame, audio_frame
	adiw r24,1	 ;  D.4796,
	cpi r24,-80	 ;  D.4796,
	ldi r18,4	 ; ,
	cpc r25,r18	 ;  D.4796,
	breq .+2	 ; 
	rjmp .L159	 ; 
	sts audio_frame+1,__zero_reg__	 ;  audio_frame,
	sts audio_frame,__zero_reg__	 ;  audio_frame,
	rjmp .L142	 ; 
.L144:
	in r24,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r18,sample_request	 ;  request, sample_request
	sts sample_request,__zero_reg__	 ;  sample_request,
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	in r19,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r24,pcm_tail	 ;  D.4796, pcm_tail
	lds r25,pcm_tail+1	 ;  D.4796, pcm_tail
	out __SREG__,r19	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	tst r18	 ;  request
	breq .L140	 ; ,
	ldi r19,0	 ;  D.4798
	movw r30,r18	 ;  D.4798, D.4798
	lsl r30	 ;  D.4798
	rol r31	 ;  D.4798
	subi r30,lo8(-(pcm_offsets-2))	 ;  __addr16,
	sbci r31,hi8(-(pcm_offsets-2))	 ;  __addr16,
/* #APP */
 ;  225 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	lpm r20, Z+	 ;  __result
	lpm r21, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	subi r20,lo8(-(pcm_samples))	 ;  D.4796,
	sbci r21,hi8(-(pcm_samples))	 ;  D.4796,
	sts pcm_source+1,r21	 ;  pcm_source, D.4796
	sts pcm_source,r20	 ;  pcm_source, D.4796
	subi r18,1	 ;  D.4794,
	sbc r19,__zero_reg__	 ;  D.4794
	movw r30,r18	 ;  tmp143, D.4794
	lsl r30	 ;  tmp143
	rol r31	 ;  tmp143
	add r30,r18	 ;  tmp144, D.4794
	adc r31,r19	 ; , D.4794
	lsl r30	 ;  tmp145
	rol r31	 ;  tmp145
	subi r30,lo8(-(sample_assets+4))	 ;  __addr16,
	sbci r31,hi8(-(sample_assets+4))	 ;  __addr16,
/* #APP */
 ;  226 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	lpm r18, Z+	 ;  __result
	lpm r19, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	sts pcm_remaining+1,r19	 ;  pcm_remaining, __result
	sts pcm_remaining,r18	 ;  pcm_remaining, __result
.L140:
	lds r16,pcm_head	 ;  D.4796, pcm_head
	lds r17,pcm_head+1	 ;  D.4796, pcm_head
	subi r24,lo8(pcm_ring)	 ;  tail,
	sbci r25,hi8(pcm_ring)	 ;  tail,
	sub r24,r16	 ;  D.4796, D.4796
	sbc r25,r17	 ;  D.4796, D.4796
	sbiw r24,1	 ;  D.4796,
	andi r25,1	 ;  free,
	sbiw r24,0	 ;  free,
	brne .L160	 ; ,
.L137:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	ret
.L160:
	mov r14,__zero_reg__	 ;  tmp182
	ldi r18,lo8(2)	 ; ,
	mov r15,r18	 ; ,
.L151:
	cpi r24,65	 ;  D.4796,
	cpc r25,__zero_reg__	 ;  D.4796
	brlo .L146	 ; ,
	ldi r24,lo8(64)	 ;  D.4796,
	ldi r25,0	 ;  D.4796
.L146:
	movw r18,r14	 ;  D.4796, tmp182
	sub r18,r16	 ;  D.4796, D.4796
	sbc r19,r17	 ;  D.4796, D.4796
	cp r18,r24	 ;  D.4796, D.4796
	cpc r19,r25	 ;  D.4796, D.4796
	brsh .L148	 ; ,
	mov r24,r16	 ;  count,
	neg r24	 ;  count
.L148:
	mov r28,r24	 ;  D.4794, count
	ldi r29,0	 ;  D.4794
	lds r12,pcm_remaining	 ;  D.4796, pcm_remaining
	lds r13,pcm_remaining+1	 ;  D.4796, pcm_remaining
	cp r28,r12	 ;  D.4794, D.4796
	cpc r29,r13	 ;  D.4794, D.4796
	brsh .L149	 ; ,
	movw r12,r28	 ;  D.4796, D.4794
.L149:
	cpse r12,__zero_reg__	 ;  D.4796,
	rjmp .L161	 ; 
.L150:
	movw r20,r28	 ;  D.4794, D.4794
	sub r20,r12	 ;  D.4794, D.4796
	sbc r21,r13	 ;  D.4794, D.4796
	movw r24,r12	 ;  D.4798, D.4796
	add r24,r16	 ;  D.4798, D.4796
	adc r25,r17	 ;  D.4798, D.4796
	ldi r22,0	 ; 
	ldi r23,0	 ; 
	subi r24,lo8(-(pcm_ring))	 ; ,
	sbci r25,hi8(-(pcm_ring))	 ; ,
	call memset	 ; 
	add r28,r16	 ;  D.4796, D.4796
	adc r29,r17	 ;  D.4796, D.4796
	andi r29,1	 ;  D.4796,
	sts pcm_head+1,r29	 ;  pcm_head, D.4796
	sts pcm_head,r28	 ;  pcm_head, D.4796
	in r18,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r24,pcm_head	 ;  pcm_head, pcm_head
	lds r25,pcm_head+1	 ;  pcm_head, pcm_head
	subi r24,lo8(-(pcm_ring))	 ;  D.4796,
	sbci r25,hi8(-(pcm_ring))	 ;  D.4796,
	sts pcm_head_address+1,r25	 ;  pcm_head_address, D.4796
	sts pcm_head_address,r24	 ;  pcm_head_address, D.4796
	out __SREG__,r18	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	in r18,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r24,pcm_tail	 ;  D.4796, pcm_tail
	lds r25,pcm_tail+1	 ;  D.4796, pcm_tail
	out __SREG__,r18	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	lds r16,pcm_head	 ;  D.4796, pcm_head
	lds r17,pcm_head+1	 ;  D.4796, pcm_head
	subi r24,lo8(pcm_ring)	 ;  tail,
	sbci r25,hi8(pcm_ring)	 ;  tail,
	sub r24,r16	 ;  D.4796, D.4796
	sbc r25,r17	 ;  D.4796, D.4796
	sbiw r24,1	 ;  D.4796,
	andi r25,1	 ;  free,
	sbiw r24,0	 ;  free,
	brne .+2	 ; 
	rjmp .L137	 ; 
	rjmp .L151	 ; 
.L161:
	lds r22,pcm_source	 ;  pcm_source, pcm_source
	lds r23,pcm_source+1	 ;  pcm_source, pcm_source
	movw r20,r12	 ; , D.4796
	movw r24,r16	 ; , D.4796
	subi r24,lo8(-(pcm_ring))	 ; ,
	sbci r25,hi8(-(pcm_ring))	 ; ,
	call memcpy_P	 ; 
	lds r24,pcm_source	 ;  pcm_source, pcm_source
	lds r25,pcm_source+1	 ;  pcm_source, pcm_source
	add r24,r12	 ;  D.4796, D.4796
	adc r25,r13	 ;  D.4796, D.4796
	sts pcm_source+1,r25	 ;  pcm_source, D.4796
	sts pcm_source,r24	 ;  pcm_source, D.4796
	lds r24,pcm_remaining	 ;  pcm_remaining, pcm_remaining
	lds r25,pcm_remaining+1	 ;  pcm_remaining, pcm_remaining
	sub r24,r12	 ;  D.4796, D.4796
	sbc r25,r13	 ;  D.4796, D.4796
	sts pcm_remaining+1,r25	 ;  pcm_remaining, D.4796
	sts pcm_remaining,r24	 ;  pcm_remaining, D.4796
	lds r16,pcm_head	 ;  D.4796, pcm_head
	lds r17,pcm_head+1	 ;  D.4796, pcm_head
	rjmp .L150	 ; 
	.size	refill_audio, .-refill_audio
    .section .progmem.data.menu_rows,"a",@progbits
/* Row, menu choice that highlights it (255: none), text. 255 ends a list. */
menu_connect:
    .byte 8,255
    .word __c.3095
    .byte 40,255
    .word __c.3097
    .byte 56,255
    .word __c.3099
    .byte 88,255
    .word __c.3101
    .byte 255
menu_clear:
    .byte 8,255
    .word __c.3095
    .byte 40,255
    .word __c.3103
    .byte 64,255
    .word __c.3107
    .byte 255
menu_over:
    .byte 8,255
    .word __c.3095
    .byte 40,255
    .word __c.3105
    .byte 64,255
    .word __c.3107
    .byte 255
menu_stopped:
    .byte 8,255
    .word __c.3095
    .byte 32,255
    .word __c.3109
    .byte 48,255
    .word __c.3111
    .byte 80,255
    .word __c.3113
    .byte 255
menu_err_strings:
    .asciz "ERR 00"
    .asciz "ERR 01"
    .asciz "ERR 02"
    .asciz "ERR 03"
    .asciz "ERR 04"
    .asciz "ERR 05"
    .asciz "ERR 06"
    .asciz "ERR 07"
    .asciz "ERR 08"
    .asciz "ERR 09"
    .asciz "ERR 10"
    .asciz "ERR 11"
    .asciz "ERR 12"
    .asciz "ERR 13"
    .asciz "ERR 14"
    .asciz "ERR 15"
menu_main:
    .byte 8,255
    .word __c.3095
    .byte 32,0
    .word __c.3115
    .byte 48,1
    .word __c.3117
    .byte 64,2
    .word __c.3119
    .byte 88,255
    .word __c.3121
    .byte 255
    .section .text.menu_draw,"ax",@progbits
    .type menu_draw,@function
menu_draw:
    push r14
    push r15
    push r16
    push r17
    push r28
    lds r24,runtime_mode
    ldi r30,lo8(menu_connect)
    ldi r31,hi8(menu_connect)
    cpi r24,3
    breq .Lmenu_list
    tst r24
    breq .Lmenu_idle
    ldi r30,lo8(menu_clear)
    ldi r31,hi8(menu_clear)
    lds r24,jungle_game+328
    cpi r24,9
    breq .Lmenu_list
    ldi r30,lo8(menu_over)
    ldi r31,hi8(menu_over)
    rjmp .Lmenu_list
.Lmenu_idle:
    ldi r30,lo8(menu_stopped)
    ldi r31,hi8(menu_stopped)
    lds r24,network_error
    cpse r24,r1
    rjmp .Lmenu_list
    ldi r30,lo8(menu_main)
    ldi r31,hi8(menu_main)
.Lmenu_list:
    movw r14,r30
    ldi r28,0
.Lmenu_row:
    ldi r20,64
    ldi r21,0
    ldi r22,17
    ldi r23,0
    ldi r24,lo8(work)
    ldi r25,hi8(work)
    call memset
    movw r16,r14
.Lmenu_text:
    movw r30,r16
    lpm r22,Z+
    cpi r22,255
    breq .Lmenu_write
    lpm r18,Z+
    lpm r20,Z+
    lpm r21,Z+
    movw r16,r30
    mov r24,r28
    sub r24,r22
    cpi r24,7
    brsh .Lmenu_text
    lds r19,menu_choice
    eor r19,r18
    ldi r18,0
    brne .Lmenu_plain
    ldi r18,1
.Lmenu_plain:
    mov r24,r28
    call text_row.part.2
    rjmp .Lmenu_text
.Lmenu_write:
    rcall menu_err_row
    ldi r22,64
    ldi r23,0
    ldi r24,0
    mov r25,r28
    lds r18,back_buffer
    cpse r18,r1
    ori r25,128
    call write_stage_row.constprop.6
    lds r24,audio_due
    cpse r24,r1
    call refill_audio
    call NetworkPoll
    lds r24,projectile_due
    cpse r24,r1
    call service_projectiles
    inc r28
    cpi r28,112
    brne .Lmenu_row
    ldi r24,1
    ldi r25,0
    call WaitVsync
    ldi r24,0
    in r25,__SREG__
    cli
    lds r18,back_buffer
    cpse r18,r1
    ldi r24,128
    sts video_high,r24
    sts video_row_base,r24
    subi r24,-112
    sts video_row_limit,r24
    sts video_xbyte,r1
    out __SREG__,r25
    ldi r24,1
    eor r24,r18
    sts back_buffer,r24
    sts menu_changed,r1
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
    .size menu_draw,.-menu_draw
menu_err_row:
    ldi r18,lo8(menu_stopped)
    cp r14,r18
    brne 2f
    ldi r18,hi8(menu_stopped)
    cp r15,r18
    brne 2f
    mov r24,r28
    subi r24,64
    cpi r24,7
    brsh 2f
    lds r19,network_error
    cpi r19,16
    brlo 1f
    ldi r19,15
1:  ldi r18,7
    mul r19,r18
    movw r20,r0
    clr r1
    subi r20,lo8(-(menu_err_strings))
    sbci r21,hi8(-(menu_err_strings))
    ldi r22,64
    ldi r18,0
    mov r24,r28
    jmp text_row.part.2
2:  ret
	.section	.text.prepare_window.part.4,"ax",@progbits
	.type	prepare_window.part.4, @function
prepare_window.part.4:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r24	 ;  camera, camera
	ldi r24,lo8(1)	 ;  tmp146,
	sts jungle_loading,r24	 ;  jungle_loading, tmp146
	sts video_ready,__zero_reg__	 ;  video_ready,
	sts jungle_transition,r24	 ;  jungle_transition, tmp146
    /* floor(camera / 768) * 24; the low camera byte cannot affect it. */
    mov r18,r17
    clr r20
.Lprepare_base_column:
    cpi r18,3
    brlo .Lprepare_base_ready
    subi r18,3
    subi r20,-24
    rjmp .Lprepare_base_column
.Lprepare_base_ready:
	ldi r28,lo8(window_columns)	 ;  ivtmp.426,
	ldi r29,hi8(window_columns)	 ;  ivtmp.426,
	ldi r18,lo8(background_cache+168)	 ;  ivtmp.428,
	ldi r19,hi8(background_cache+168)	 ;  ivtmp.428,
	mov r25,r20	 ;  ivtmp.424, base
.L226:
	st Y+,r25	 ;  MEM[base: _17, offset: 0B], ivtmp.424
	movw r26,r18	 ;  ivtmp.414, ivtmp.428
	subi r26,-88	 ;  ivtmp.414,
	sbc r27,__zero_reg__	 ;  ivtmp.414
	mov r30,r25	 ;  D.4864, ivtmp.424
	ldi r31,0	 ;  D.4864
	subi r30,lo8(-(background_map))	 ;  ivtmp.416,
	sbci r31,hi8(-(background_map))	 ;  ivtmp.416,
	rjmp .L225	 ; 
.L254:
/* #APP */
 ;  329 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	lpm r24, Z	 ;  D.4861
	
 ;  0 "" 2
/* #NOAPP */
	st X,r24	 ;  MEM[base: _92, offset: 0B], D.4861
	adiw r26,24	 ;  ivtmp.414,
	subi r30,-104	 ;  ivtmp.416,
	sbci r31,-1	 ;  ivtmp.416,
	cp r18,r26	 ;  ivtmp.428, ivtmp.414
	cpc r19,r27	 ;  ivtmp.428, ivtmp.414
	breq .L253	 ; ,
.L225:
	cpi r25,lo8(104)	 ;  ivtmp.424,
	brlo .L254	 ; ,
	ldi r24,lo8(61)	 ;  D.4861,
	st X,r24	 ;  MEM[base: _92, offset: 0B], D.4861
	adiw r26,24	 ;  ivtmp.414,
	subi r30,-104	 ;  ivtmp.416,
	sbci r31,-1	 ;  ivtmp.416,
	cp r18,r26	 ;  ivtmp.428, ivtmp.414
	cpc r19,r27	 ;  ivtmp.428, ivtmp.414
	brne .L225	 ; ,
.L253:
	subi r25,lo8(-(1))	 ;  ivtmp.424,
	subi r18,-1	 ;  ivtmp.428,
	sbci r19,-1	 ;  ivtmp.428,
	ldi r24,hi8(window_columns+24)	 ; ,
	cpi r28,lo8(window_columns+24)	 ;  ivtmp.426,
	cpc r29,r24	 ;  ivtmp.426,
	brne .L226	 ; ,
	ldi r24,lo8(24)	 ;  D.4859,
	add r24,r20	 ;  D.4859, base
	sts jungle_stream_column,r24	 ;  jungle_stream_column, D.4859
	sts jungle_stream_slot,__zero_reg__	 ;  jungle_stream_slot,
	sts jungle_stream_row,__zero_reg__	 ;  jungle_stream_row,
	ldi r28,0	 ;  ivtmp.401
	ldi r29,0	 ;  ivtmp.401
	rjmp .L229	 ; 
.L227:
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.4859, projectile_due
	cpse r24,__zero_reg__	 ;  D.4859,
	rjmp .L255	 ; 
.L228:
	adiw r28,1	 ;  ivtmp.401,
	cpi r28,112	 ;  ivtmp.401,
	cpc r29,__zero_reg__	 ;  ivtmp.401
	breq .L256	 ; ,
.L229:
	ldi r20,0	 ; 
	ldi r21,lo8(1)	 ; ,
	ldi r22,0	 ; 
	mov r24,r28	 ; ,
	call background_restore	 ; 
	ldi r22,0	 ; 
	ldi r23,lo8(1)	 ; ,
	ldi r24,0	 ; 
	mov r25,r28	 ; ,
	call write_stage_row.constprop.6	 ; 
	ldi r22,0	 ; 
	ldi r23,lo8(1)	 ; ,
	ldi r24,0	 ; 
	mov r25,r28	 ; ,
	subi r25,lo8(-(-128))	 ; ,
	call write_stage_row.constprop.6	 ; 
	lds r24,audio_due	 ;  D.4859, audio_due
	tst r24	 ;  D.4859
	breq .L227	 ; ,
	call refill_audio	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.4859, projectile_due
	tst r24	 ;  D.4859
	breq .L228	 ; ,
.L255:
	call service_projectiles	 ; 
	adiw r28,1	 ;  ivtmp.401,
	cpi r28,112	 ;  ivtmp.401,
	cpc r29,__zero_reg__	 ;  ivtmp.401
	brne .L229	 ; ,
.L256:
	call ProjectilesReset	 ; 
	sts previous_count+1,__zero_reg__	 ;  previous_count,
	sts previous_count,__zero_reg__	 ;  previous_count,
	sts previous_baked_count+1,__zero_reg__	 ;  previous_baked_count,
	sts previous_baked_count,__zero_reg__	 ;  previous_baked_count,
	rjmp .L232	 ; 
.L231:
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.4859, projectile_due
	cpse r24,__zero_reg__	 ;  D.4859,
	rjmp .L257	 ; 
.L232:
	lds r24,sync_phase	 ;  D.4859, sync_phase
	tst r24	 ;  D.4859
	breq .L233	 ; ,
.L258:
	lds r24,sync_pulse	 ;  D.4859, sync_pulse
	cpi r24,lo8(8)	 ;  D.4859,
	brlo .L233	 ; ,
	lds r24,audio_due	 ;  D.4859, audio_due
	tst r24	 ;  D.4859
	breq .L231	 ; ,
	call refill_audio	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.4859, projectile_due
	tst r24	 ;  D.4859
	breq .L232	 ; ,
.L257:
	call service_projectiles	 ; 
	lds r24,sync_phase	 ;  D.4859, sync_phase
	cpse r24,__zero_reg__	 ;  D.4859,
	rjmp .L258	 ; 
.L233:
	in r30,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	movw r20,r16	 ;  D.4858, camera
	lsr r21	 ;  D.4858
	ror r20	 ;  D.4858
	lsr r21	 ;  D.4858
	ror r20	 ;  D.4858
.Lprepare_view_modulo:
    cpi r20,192
    cpc r21,r1
    brlo .Lprepare_view_ready
    subi r20,192
    sbci r21,0
    rjmp .Lprepare_view_modulo
.Lprepare_view_ready:
	sts video_xbyte,r20	 ;  video_xbyte, D.4858
	lds r24,video_high	 ;  D.4859, video_high
	sts video_row_base,r24	 ;  video_row_base, D.4859
	lds r24,video_high	 ;  D.4859, video_high
	subi r24,lo8(-(112))	 ;  D.4859,
	sts video_row_limit,r24	 ;  video_row_limit, D.4859
	ldi r24,lo8(1)	 ;  tmp168,
	sts video_ready,r24	 ;  video_ready, tmp168
	sts jungle_loading,__zero_reg__	 ;  jungle_loading,
	out __SREG__,r30	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	sts front_camera_world+1,r17	 ;  front_camera_world, camera
	sts front_camera_world,r16	 ;  front_camera_world, camera
	sts last_window_camera+1,r17	 ;  last_window_camera, camera
	sts last_window_camera,r16	 ;  last_window_camera, camera
	lds r24,jungle_stream_resets	 ;  D.4859, jungle_stream_resets
	subi r24,lo8(-(1))	 ;  D.4859,
	sts jungle_stream_resets,r24	 ;  jungle_stream_resets, D.4859
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	prepare_window.part.4, .-prepare_window.part.4
#include "renderer_compose.inc"
#include "stream_spare.inc"
	.section	.text.NetworkIdle,"ax",@progbits
.global	NetworkIdle
	.type	NetworkIdle, @function
NetworkIdle:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,audio_due	 ;  D.4978, audio_due
	cpse r24,__zero_reg__	 ;  D.4978,
	rjmp .L454	 ; 
	ret
.L454:
	jmp refill_audio	 ; 
	.size	NetworkIdle, .-NetworkIdle
	.section	.text.startup.main,"ax",@progbits
.global	main
	.type	main, @function
main:
	push r28	 ; 
	push r29	 ; 
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,11	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 11 */
/* stack size = 13 */
.L__stack_usage = 13
	ldi r24,lo8(2)	 ;  tmp417,
	sts jungle_draw_period,r24	 ;  jungle_draw_period, tmp417
	call JungleGameInit	 ; 
	ldi r30,lo8(window_columns)	 ;  ivtmp.576,
	ldi r31,hi8(window_columns)	 ;  ivtmp.576,
	ldi r24,0	 ;  i
.L478:
	st Z+,r24	 ;  MEM[base: _341, offset: 0B], i
	subi r24,lo8(-(1))	 ;  i,
	cpi r24,lo8(24)	 ;  i,
	brne .L478	 ; ,
	sts jungle_stream_column,r24	 ;  jungle_stream_column, i
	ldi r24,lo8(dirty_left)
	ldi r25,hi8(dirty_left)
	ldi r22,255
	clr r23
	ldi r20,lo8(672)
	ldi r21,hi8(672)
	call memset
	call ApuReset	 ; 
	ldi r18,lo8(pcm_ring)	 ; ,
	mov r2,r18	 ;  D.5095,
	ldi r18,hi8(pcm_ring)	 ; ,
	mov r3,r18	 ;  D.5095,
	sts pcm_tail+1,r3	 ;  pcm_tail, D.5095
	sts pcm_tail,r2	 ;  pcm_tail, D.5095
	ldi r24,lo8(-1)	 ;  tmp420,
	ldi r25,lo8(1)	 ; ,
	sts pcm_head+1,r25	 ;  pcm_head, tmp420
	sts pcm_head,r24	 ;  pcm_head, tmp420
	ldi r16,lo8(pcm_ring+511)	 ;  D.5095,
	ldi r17,hi8(pcm_ring+511)	 ;  D.5095,
	sts pcm_head_address+1,r17	 ;  pcm_head_address, D.5095
	sts pcm_head_address,r16	 ;  pcm_head_address, D.5095
    /* dirty_left..+672 is scratch until the first drawing: one SD sector. */
    ldi r24,lo8(dirty_left)
    ldi r25,hi8(dirty_left)
    call BundleLoadLevel
    lds r18,bundle_choice
    sts menu_choice,r18
.L480:
	sts jungle_error,r24	 ;  jungle_error, D.5094
	lds r24,jungle_error	 ;  D.5096, jungle_error
	tst r24	 ;  D.5096
	breq .L491	 ; ,
.L715:
	rjmp .L715	 ; 
.L491:
	ldi r24,lo8(1)	 ;  tmp426,
	sts audio_due,r24	 ;  audio_due, tmp426
	lds r24,audio_due	 ;  D.5096, audio_due
	cpse r24,__zero_reg__	 ;  D.5096
	call refill_audio	 ; 
.L493:
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	cpse r24,__zero_reg__	 ;  D.5096
	call service_projectiles	 ; 
.L494:
	ldi r24,lo8(gs(audio_tick))	 ; ,
	ldi r25,hi8(gs(audio_tick))	 ; ,
	call SetUserPostVsyncCallback	 ; 
.L496:
	lds r24,sync_phase	 ;  D.5096, sync_phase
	tst r24	 ;  D.5096
	breq .L495	 ; ,
	lds r24,sync_pulse	 ;  D.5096, sync_pulse
	cpi r24,lo8(8)	 ;  D.5096,
	brsh .L496	 ; ,
.L495:
	in r25,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts pcm_tail+1,r3	 ;  pcm_tail, D.5095
	sts pcm_tail,r2	 ;  pcm_tail, D.5095
	ldi r18,lo8(-1)	 ;  tmp428,
	ldi r19,lo8(1)	 ; ,
	sts pcm_head+1,r19	 ;  pcm_head, tmp428
	sts pcm_head,r18	 ;  pcm_head, tmp428
	sts pcm_head_address+1,r17	 ;  pcm_head_address, D.5095
	sts pcm_head_address,r16	 ;  pcm_head_address, D.5095
	sts pcm_underruns,__zero_reg__	 ;  pcm_underruns,
	sts video_high,__zero_reg__	 ;  video_high,
	sts video_row_base,__zero_reg__	 ;  video_row_base,
	ldi r24,lo8(112)	 ;  tmp429,
	sts video_row_limit,r24	 ;  video_row_limit, tmp429
	ldi r24,lo8(1)	 ;  tmp430,
	sts runtime_ready,r24	 ;  runtime_ready, tmp430
	sts video_ready,r24	 ;  video_ready, tmp430
	out __SREG__,r25	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	sts back_buffer,r24	 ;  back_buffer, tmp430
	mov r12,__zero_reg__	 ;  value
	mov r13,__zero_reg__	 ;  value
	clr r10	 ;  tmp653
	dec r10	 ;  tmp653
	mov r11,r10	 ; , tmp653
.L497:
	lds r24,audio_due	 ;  D.5096, audio_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L730	 ; 
.L498:
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L731	 ; 
.L499:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(3)	 ;  D.5096,
	brne .+2	 ; 
	rjmp .L732	 ; 
.L500:
	ldi r24,0	 ; 
	call GamePad
    lds r25,bundle_start
    sts bundle_start,r1
    or r24,r25
	mov r17,r24	 ;  pad,
	lds r14,old_pad	 ;  D.5095, old_pad
	ldi r25,0	 ;  pad
	sts old_pad+1,r25	 ;  old_pad, pad
	sts old_pad,r24	 ;  old_pad, pad
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(2)	 ;  D.5096,
	brne .+2	 ; 
	rjmp .L733	 ; 
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(1)	 ;  D.5096,
	brne .+2	 ; 
	rjmp .L734	 ; 
.L504:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	tst r24	 ;  D.5096
	brne .+2	 ; 
	rjmp .L505	 ; 
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(3)	 ;  D.5096,
	brne .+2	 ; 
	rjmp .L505	 ; 
.L506:
	lds r24,jungle_game+328	 ;  jungle_game.boss_phase, jungle_game.boss_phase
	cpi r24,lo8(9)	 ;  jungle_game.boss_phase,
	brne .+2	 ; 
	rjmp .L520	 ; 
	lds r24,jungle_game+13	 ;  jungle_game.player.state, jungle_game.player.state
	cpi r24,lo8(2)	 ;  jungle_game.player.state,
	brne .+2	 ; 
	rjmp .L735	 ; 
.L521:
	lds r24,result_screen	 ;  result_screen, result_screen
	tst r24	 ;  result_screen
	breq .L527	 ; ,
	sts result_screen,__zero_reg__	 ;  result_screen,
	sts last_window_camera+1,r11	 ;  last_window_camera, tmp653
	sts last_window_camera,r10	 ;  last_window_camera, tmp653
	lds r24,jungle_game+282	 ;  D.5095, jungle_game.camera
	lds r25,jungle_game+282+1	 ;  D.5095, jungle_game.camera
	cpi r24,-1	 ;  D.5095,
	ldi r30,-1	 ; ,
	cpc r25,r30	 ;  D.5095,
	breq .L527	 ; ,
	call prepare_window.part.4	 ; 
.L527:
	in r24,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r18,jungle_fields	 ; , jungle_fields
	lds r19,jungle_fields+1	 ; , jungle_fields
	std Y+8,r19	 ;  %sfp,
	std Y+7,r18	 ;  %sfp,
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	movw r24,r18	 ;  D.5095,
	sub r24,r12	 ;  D.5095, value
	sbc r25,r13	 ;  D.5095, value
	sts jungle_compose_fields+1,r25	 ;  jungle_compose_fields, D.5095
	sts jungle_compose_fields,r24	 ;  jungle_compose_fields, D.5095
	lds r18,jungle_compose_fields	 ;  D.5095, jungle_compose_fields
	lds r19,jungle_compose_fields+1	 ;  D.5095, jungle_compose_fields
	lds r24,jungle_max_compose_fields	 ;  D.5095, jungle_max_compose_fields
	lds r25,jungle_max_compose_fields+1	 ;  D.5095, jungle_max_compose_fields
	cp r24,r18	 ;  D.5095, D.5095
	cpc r25,r19	 ;  D.5095, D.5095
	brsh .L528	 ; ,
	lds r24,jungle_compose_fields	 ;  D.5095, jungle_compose_fields
	lds r25,jungle_compose_fields+1	 ;  D.5095, jungle_compose_fields
	sts jungle_max_compose_fields+1,r25	 ;  jungle_max_compose_fields, D.5095
	sts jungle_max_compose_fields,r24	 ;  jungle_max_compose_fields, D.5095
.L528:
	lds r24,audio_due	 ;  D.5096, audio_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L736	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L737	 ; 
.L530:
	ldi r26,lo8(-64)	 ; ,
	mov r2,r26	 ;  tmp638,
	ldi r27,lo8(jungle_game+128)	 ; ,
	mov r6,r27	 ;  D.5105,
	ldi r27,hi8(jungle_game+128)	 ; ,
	mov r7,r27	 ;  D.5105,
.L566:
	in r24,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r8,jungle_logic_ticks	 ;  before, jungle_logic_ticks
	lds r9,jungle_logic_ticks+1	 ;  before, jungle_logic_ticks
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	lds r12,jungle_game+282	 ;  draw_camera, jungle_game.camera
	lds r13,jungle_game+282+1	 ;  draw_camera, jungle_game.camera
	sts jungle_object_count,__zero_reg__	 ;  jungle_object_count,
	movw r20,r12	 ;  D.5095, draw_camera
	lsr r21	 ;  D.5095
	ror r20	 ;  D.5095
	lsr r21	 ;  D.5095
	ror r20	 ;  D.5095
    /* camera/4 is bounded to 0..768 for the 13-screen Jungle. */
.Lobject_view_modulo:
    cpi r20,192
    cpc r21,r1
    brlo .Lobject_view_ready
    subi r20,192
    sbci r21,0
    rjmp .Lobject_view_modulo
.Lobject_view_ready:
	sts draw_view_byte,r20	 ;  draw_view_byte, D.5095
	ldi r31,lo8(jungle_game+332)	 ; ,
	mov r14,r31	 ;  ivtmp.565,
	ldi r31,hi8(jungle_game+332)	 ; ,
	mov r15,r31	 ;  ivtmp.565,
	mov r5,__zero_reg__	 ;  b
.L532:
	movw r26,r14	 ; , ivtmp.565
	ld r24,X+	 ;  age, MEM[base: _642, offset: 0B]
	movw r14,r26	 ;  ivtmp.565,
	cpi r24,lo8(32)	 ;  age,
	brlo .L538	 ; ,
	ldi r25,0	 ;  D.5092
	sbiw r24,32	 ;  D.5092,
	asr r25	 ;  D.5092
	ror r24	 ;  D.5092
	asr r25	 ;  D.5092
	ror r24	 ;  D.5092
	asr r25	 ;  D.5092
	ror r24	 ;  D.5092
	asr r25	 ;  D.5092
	ror r24	 ;  D.5092
	asr r25	 ;  D.5092
	ror r24	 ;  D.5092
	clr r3	 ;  count
	inc r3	 ;  count
	add r3,r24	 ;  count, D.5092
	tst r5	 ;  b
	brne .+2	 ; 
	rjmp .L534	 ; 
	ldi r25,lo8(48)	 ;  D.5092,
	ldi r24,lo8(4)	 ;  D.5092,
.L535:
	mov r16,r25	 ;  ivtmp.556, D.5092
	mov r17,r24	 ;  ivtmp.556, D.5092
	mov r4,__zero_reg__	 ;  cell
	rjmp .L537	 ; 
.L536:
	inc r4	 ;  cell
	subi r16,-32	 ;  ivtmp.556,
	sbci r17,-1	 ;  ivtmp.556,
	cp r4,r3	 ;  cell, count
	brsh .L538	 ; ,
.L537:
	lds r24,jungle_object_count	 ;  D.5096, jungle_object_count
	cpi r24,lo8(16)	 ;  D.5096,
	brsh .L536	 ; ,
	ldi r18,0	 ; 
	ldi r20,lo8(-103)	 ; ,
	ldi r22,lo8(-128)	 ; ,
	ldi r23,0	 ; 
	movw r24,r16	 ; , ivtmp.556
	call add_actor.part.1	 ; 
	inc r4	 ;  cell
	subi r16,-32	 ;  ivtmp.556,
	sbci r17,-1	 ;  ivtmp.556,
	cp r4,r3	 ;  cell, count
	brlo .L537	 ; ,
.L538:
	inc r5	 ;  b
	ldi r27,lo8(2)	 ; ,
	cpse r5,r27	 ;  b,
	rjmp .L532	 ; 
	lds r24,jungle_game+328	 ;  jungle_game.boss_phase, jungle_game.boss_phase
	tst r24	 ;  jungle_game.boss_phase
	breq .L545	 ; ,
.L542:
	ldi r17,0	 ;  cell
.L543:
	lds r24,jungle_game+328	 ;  jungle_game.boss_phase, jungle_game.boss_phase
	cp r17,r24	 ;  cell, jungle_game.boss_phase
	brsh .L545	 ; ,
	lds r24,jungle_object_count	 ;  D.5096, jungle_object_count
	cpi r24,lo8(16)	 ;  D.5096,
	brsh .+2	 ; 
	rjmp .L740	 ; 
.L544:
	subi r17,lo8(-(1))	 ;  cell,
	cpi r17,lo8(8)	 ;  cell,
	brne .L543	 ; ,
.L545:
	ldi r16,lo8(jungle_game+23)	 ;  ivtmp.529,
	ldi r17,hi8(jungle_game+23)	 ;  ivtmp.529,
	movw r14,r16	 ;  ivtmp.545,
	rjmp .L540	 ; 
.L548:
	ldi r27,15	 ; ,
	add r14,r27	 ;  ivtmp.545,
	adc r15,__zero_reg__	 ;  ivtmp.545
	cp r6,r14	 ;  D.5105, ivtmp.545
	cpc r7,r15	 ;  D.5105, ivtmp.545
	breq .L741	 ; ,
.L540:
	movw r26,r14	 ; , ivtmp.545
	adiw r26,10	 ;  MEM[base: _362, offset: 10B]
	ld r24,X	 ;  MEM[base: _362, offset: 10B]
	tst r24	 ;  MEM[base: _362, offset: 10B]
	breq .L548	 ; ,
	movw r24,r14	 ; , ivtmp.545
	call JungleEnemyIsBackground	 ; 
	tst r24	 ; 
	breq .L548	 ; ,
	movw r30,r14	 ; , ivtmp.545
	ldd r24,Z+12	 ;  MEM[base: _362, offset: 12B], MEM[base: _362, offset: 12B]
	andi r24,lo8(-80)	 ;  D.5096,
	cpi r24,lo8(-80)	 ;  D.5096,
	breq .L548	 ; ,
	movw r24,r14	 ; , ivtmp.545
	call JungleEnemySprite	 ; 
	movw r26,r14	 ; , ivtmp.545
	adiw r26,12	 ;  MEM[base: _362, offset: 12B]
	ld r25,X	 ;  D.5096
	mov r18,r25	 ;  D.5096, D.5096
	andi r18,lo8(-80)	 ;  D.5096,
	cpi r18,lo8(-96)	 ;  D.5096,
	brne .+2	 ; 
	rjmp .L742	 ; 
.L605:
	ldi r30,0	 ;  D.5102
	ldi r31,0	 ;  D.5102
.L550:
	lds r25,jungle_object_count	 ;  D.5096, jungle_object_count
	cpi r25,lo8(16)	 ;  D.5096,
	brsh .L548	 ; ,
	movw r26,r14	 ; , ivtmp.545
	adiw r26,2	 ;  MEM[base: _362, offset: 2B]
	ld r22,X+	 ;  MEM[base: _362, offset: 2B]
	ld r23,X	 ;  MEM[base: _362, offset: 2B]
	sbiw r26,2+1	 ;  MEM[base: _362, offset: 2B]
	ld r4,X+	 ;  MEM[base: _362, offset: 0B]
	ld r5,X	 ;  MEM[base: _362, offset: 0B]
	ldi r18,0	 ; 
	mov r20,r24	 ; , D.5096
	movw r24,r4	 ; , MEM[base: _362, offset: 0B]
	sub r24,r30	 ; , D.5102
	sbc r25,r31	 ; , D.5102
	call add_actor.part.1	 ; 
	ldi r27,15	 ; ,
	add r14,r27	 ;  ivtmp.545,
	adc r15,__zero_reg__	 ;  ivtmp.545
	cp r6,r14	 ;  D.5105, ivtmp.545
	cpc r7,r15	 ;  D.5105, ivtmp.545
	brne .L540	 ; ,
.L741:
	lds r24,jungle_object_count	 ;  D.5096, jungle_object_count
	sts draw_opaque_count,r24	 ;  draw_opaque_count, D.5096
	lds r24,jungle_game+326	 ;  jungle_game.players, jungle_game.players
	tst r24	 ;  jungle_game.players
	brne .+2	 ; 
	rjmp .L553	 ; 
	mov r5,__zero_reg__	 ;  seat
	ldi r19,lo8(jungle_game)	 ; ,
	mov r14,r19	 ;  p,
	ldi r19,hi8(jungle_game)	 ; ,
	mov r15,r19	 ;  p,
.L552:
	movw r30,r14	 ; , p
	ldd r25,Z+13	 ;  p_344->state, p_344->state
	cpi r25,lo8(2)	 ;  p_344->state,
	breq .L556	 ; ,
.L744:
	ldd r25,Z+15	 ;  p_344->invincible, p_344->invincible
	tst r25	 ;  p_344->invincible
	breq .L557	 ; ,
	lds r25,jungle_game+284	 ;  jungle_game.ticks, jungle_game.ticks
	sbrc r25,2	 ;  jungle_game.ticks,
	rjmp .L556	 ; 
.L557:
	movw r26,r14	 ; , p
	adiw r26,10	 ;  p_344->facing
	ld r4,X	 ;  D.5096
	tst r5	 ;  seat
	brne .+2	 ; 
	rjmp .L559	 ; 
	lds r22,jungle_game+324	 ; , jungle_game.old_pad2
	movw r24,r14	 ; , p
	call JunglePlayerPose	 ; 
	ldi r20,lo8(-64)	 ;  D.5094,
	lds r25,jungle_object_count	 ;  D.5096, jungle_object_count
	cpi r25,lo8(16)	 ;  D.5096,
	brsh .+2	 ; 
	rjmp .L743	 ; 
.L718:
	lds r24,jungle_game+326	 ;  jungle_game.players, jungle_game.players
.L556:
	inc r5	 ;  seat
	cp r5,r24	 ;  seat, jungle_game.players
	brlo .+2	 ; 
	rjmp .L553	 ; 
	tst r5	 ;  seat
	brne .+2	 ; 
	rjmp .L606	 ; 
	ldi r18,lo8(jungle_game+301)	 ; ,
	mov r14,r18	 ;  p,
	ldi r18,hi8(jungle_game+301)	 ; ,
	mov r15,r18	 ;  p,
	movw r30,r14	 ; , p
	ldd r25,Z+13	 ;  p_344->state, p_344->state
	cpi r25,lo8(2)	 ;  p_344->state,
	brne .L744	 ; ,
	rjmp .L556	 ; 
.L505:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(3)	 ;  D.5096,
	brne .+2	 ; 
	rjmp .L746	 ; 
.L507:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L509	 ; 
	com r14	 ;  D.5096
	mov r18,r14	 ;  pressed, D.5096
	and r18,r17	 ;  pressed, pad
	lds r24,network_error	 ;  network_error, network_error
	tst r24	 ;  network_error
	brne .+2	 ; 
	rjmp .L510	 ; 
	sbrs r18,4	 ;  pressed,
	rjmp .L509	 ; 
	sts network_error,__zero_reg__	 ;  network_error,
	ldi r24,lo8(1)	 ;  tmp446,
	sts menu_changed,r24	 ;  menu_changed, tmp446
.L511:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L515	 ; 
.L516:
    /* A level started by the launcher has no menu of its own. */
    ldi r24,lo8(dirty_left)
    ldi r25,hi8(dirty_left)
    call BundleReturn
	call menu_draw	 ; 
.L517:
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call WaitVsync	 ; 
	lds r24,audio_due	 ;  D.5096, audio_due
	tst r24	 ;  D.5096
	brne .+2	 ; 
	rjmp .L498	 ; 
.L730:
	call refill_audio	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	tst r24	 ;  D.5096
	brne .+2	 ; 
	rjmp .L499	 ; 
.L731:
	call service_projectiles	 ; 
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(3)	 ;  D.5096,
	breq .+2	 ; 
	rjmp .L500	 ; 
.L732:
	lds r24,network_phase	 ;  D.5096, network_phase
	cpi r24,lo8(4)	 ;  D.5096,
	brsh .+2	 ; 
	rjmp .L500	 ; 
	lds r24,network_phase	 ;  D.5096, network_phase
	cpi r24,lo8(8)	 ;  D.5096,
	brlo .+2	 ; 
	rjmp .L500	 ; 
	ldi r24,lo8(2)	 ;  tmp434,
	sts runtime_mode,r24	 ;  runtime_mode, tmp434
	sts last_window_camera+1,r11	 ;  last_window_camera, tmp653
	sts last_window_camera,r10	 ;  last_window_camera, tmp653
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	call prepare_window.part.4	 ; 
	rjmp .L500	 ; 
.L735:
	lds r24,jungle_game+326	 ;  jungle_game.players, jungle_game.players
	cpi r24,lo8(1)	 ;  jungle_game.players,
	breq .L520	 ; ,
	lds r24,jungle_game+314	 ;  jungle_game.player2.state, jungle_game.player2.state
	cpi r24,lo8(2)	 ;  jungle_game.player2.state,
	breq .+2	 ; 
	rjmp .L521	 ; 
.L520:
	lds r24,result_screen	 ;  result_screen, result_screen
	tst r24	 ;  result_screen
	brne .+2	 ; 
	rjmp .L747	 ; 
.L594:
	in r24,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r14,jungle_fields	 ;  value, jungle_fields
	lds r15,jungle_fields+1	 ;  value, jungle_fields
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg_save
.L524:
	in r18,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r24,jungle_fields	 ;  value, jungle_fields
	lds r25,jungle_fields+1	 ;  value, jungle_fields
	out __SREG__,r18	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	cp r14,r24	 ;  value, value
	cpc r15,r25	 ;  value, value
	breq .+2	 ; 
	rjmp .L497	 ; 
	lds r24,audio_due	 ;  D.5096, audio_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L748	 ; 
.L523:
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	tst r24	 ;  D.5096
	breq .L524	 ; ,
	call service_projectiles	 ; 
	rjmp .L524	 ; 
.L748:
	call refill_audio	 ; 
	rjmp .L523	 ; 
.L749:
	ldi r17,lo8(1)	 ;  tmp457,
	sts jungle_loading,r17	 ;  jungle_loading, tmp457
	subi r24,lo8(-(1))	 ; ,
	call JungleGameStart	 ; 
	sts runtime_mode,r17	 ;  runtime_mode, tmp457
	sts last_window_camera+1,r11	 ;  last_window_camera, tmp653
	sts last_window_camera,r10	 ;  last_window_camera, tmp653
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	call prepare_window.part.4	 ; 
.L509:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L515	 ; 
.L518:
	lds r24,menu_changed	 ;  menu_changed, menu_changed
	tst r24	 ;  menu_changed
	brne .+2	 ; 
	rjmp .L517	 ; 
	rjmp .L516	 ; 
.L515:
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	cpi r24,lo8(3)	 ;  D.5096,
	breq .+2	 ; 
	rjmp .L506	 ; 
	rjmp .L518	 ; 
.L733:
	lds r24,network_phase	 ;  D.5096, network_phase
	cpi r24,lo8(8)	 ;  D.5096,
	brne .+2
	rjmp .L502
	mov r24,r17	 ;  D.5094, pad
	andi r24,lo8(48)	 ;  D.5094,
	cpi r24,lo8(48)	 ;  D.5094,
	brne .+2
	rjmp .L502
	lds r24,runtime_mode	 ;  D.5096, runtime_mode
	rjmp .L504	 ; 
.L734:
    /* A cleared level leaves by itself; the launcher goes on with the next. */
    lds r25,jungle_game+328
    cpi r25,9
    breq .Lleave_level
	mov r25,r17	 ;  D.5094, pad
	andi r25,lo8(48)	 ;  D.5094,
	cpi r25,lo8(48)	 ;  D.5094,
	breq .+2	 ; 
	rjmp .L504	 ; 
.Lleave_level:
	sts runtime_mode,__zero_reg__	 ;  runtime_mode,
	sts menu_changed,r24	 ;  menu_changed, D.5096
    /* Start and Select together must not also count as a menu press. */
    ldi r24,255
    mov r14,r24
	rjmp .L504	 ; 
.L746:
	sbrc r17,5	 ;  pad,
	rjmp .L508	 ; 
	lds r24,network_phase	 ;  D.5096, network_phase
	cpi r24,lo8(8)	 ;  D.5096,
	breq .+2	 ; 
	rjmp .L507	 ; 
.L508:
	sts runtime_mode,__zero_reg__	 ;  runtime_mode,
	call NetworkClose	 ; 
	ldi r24,lo8(1)	 ;  tmp442,
	sts menu_changed,r24	 ;  menu_changed, tmp442
    /* Start and Select together must not also count as a menu press. */
    ldi r24,255
    mov r14,r24
	rjmp .L507	 ; 
.L747:
	ldi r24,lo8(1)	 ;  tmp475,
	sts result_screen,r24	 ;  result_screen, tmp475
	call menu_draw	 ; 
	rjmp .L594	 ; 
.L510:
	mov r24,r18	 ;  D.5094, pressed
	andi r24,lo8(12)	 ;  D.5094,
	breq .L512	 ; ,
	lds r24,menu_choice	 ;  menu_choice, menu_choice
	ldi r25,0	 ;  D.5092
	sbrs r18,2	 ;  pressed,
	rjmp .L603	 ; 
	ldi r18,lo8(1)	 ;  D.5092,
	ldi r19,0	 ;  D.5092
.L513:
	add r24,r18	 ;  D.5092, D.5092
	adc r25,r19	 ;  D.5092, D.5092
	ldi r22,lo8(3)	 ; ,
	ldi r23,0	 ; 
	call __divmodhi4
	sts menu_choice,r24	 ;  menu_choice, D.5092
	ldi r24,lo8(1)	 ;  tmp455,
	sts menu_changed,r24	 ;  menu_changed, tmp455
	rjmp .L511	 ; 
.L502:
	sts runtime_mode,__zero_reg__	 ;  runtime_mode,
	call NetworkClose	 ; 
	ldi r24,lo8(1)	 ;  tmp438,
	sts menu_changed,r24	 ;  menu_changed, tmp438
    /* Start and Select together must not also count as a menu press. */
    ldi r24,255
    mov r14,r24
	rjmp .L504	 ; 
.L512:
	sbrs r18,4	 ;  pressed,
	rjmp .L509	 ; 
	lds r24,menu_choice	 ;  D.5096, menu_choice
	cpi r24,lo8(2)	 ;  D.5096,
	brsh .+2	 ; 
	rjmp .L749	 ; 
	ldi r24,lo8(3)	 ;  tmp461,
	sts runtime_mode,r24	 ;  runtime_mode, tmp461
	call menu_draw	 ; 
	call NetworkJoin	 ; 
	ldi r24,lo8(1)	 ;  tmp462,
	sts menu_changed,r24	 ;  menu_changed, tmp462
	rjmp .L511	 ; 
.L603:
	ldi r18,lo8(2)	 ;  D.5092,
	ldi r19,0	 ;  D.5092
	rjmp .L513	 ; 
.L751:
	movw r24,r16	 ; , ivtmp.529
	call JungleEnemyIsBackground	 ; 
	mov r15,r24	 ;  D.5096,
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L563	 ; 
	movw r30,r16	 ; , ivtmp.529
	ldd r24,Z+12	 ;  MEM[base: _284, offset: 12B], MEM[base: _284, offset: 12B]
	andi r24,lo8(-80)	 ;  D.5096,
	cpi r24,lo8(-112)	 ;  D.5096,
	breq .L565	 ; ,
	ldd r15,Z+5	 ;  MEM[base: _284, offset: 4B], MEM[base: _284, offset: 4B]
	rol r15	 ;  D.5096
	clr r15	 ;  D.5096
	rol r15	 ;  D.5096
.L565:
	movw r24,r16	 ; , ivtmp.529
	call JungleEnemySprite	 ; 
	lds r25,jungle_object_count	 ;  D.5096, jungle_object_count
	cpi r25,lo8(16)	 ;  D.5096,
	brsh .L563	 ; ,
	movw r26,r16	 ; , ivtmp.529
	adiw r26,2	 ;  MEM[base: _284, offset: 2B]
	ld r22,X+	 ;  MEM[base: _284, offset: 2B]
	ld r23,X	 ;  MEM[base: _284, offset: 2B]
	sbiw r26,2+1	 ;  MEM[base: _284, offset: 2B]
	mov r18,r15	 ; , D.5096
	mov r20,r24	 ; , D.5096
	ld r24,X+	 ; 
	ld r25,X	 ; 
	call add_actor.part.1	 ; 
.L563:
	subi r16,-15	 ;  ivtmp.529,
	sbci r17,-1	 ;  ivtmp.529,
	ldi r27,hi8(jungle_game+128)	 ; ,
	cpi r16,lo8(jungle_game+128)	 ;  ivtmp.529,
	cpc r17,r27	 ;  ivtmp.529,
	breq .L750	 ; ,
.L553:
	movw r26,r16	 ; , ivtmp.529
	adiw r26,10	 ;  MEM[base: _284, offset: 10B]
	ld r24,X	 ;  MEM[base: _284, offset: 10B]
	cpse r24,__zero_reg__	 ;  MEM[base: _284, offset: 10B],
	rjmp .L751	 ; 
	subi r16,-15	 ;  ivtmp.529,
	sbci r17,-1	 ;  ivtmp.529,
	ldi r27,hi8(jungle_game+128)	 ; ,
	cpi r16,lo8(jungle_game+128)	 ;  ivtmp.529,
	cpc r17,r27	 ;  ivtmp.529,
	brne .L553	 ; ,
.L750:
    call add_lasers
	lds r24,jungle_object_count	 ;  D.5096, jungle_object_count
	sts draw_actor_count,r24	 ;  draw_actor_count, D.5096
	sts jungle_actor_count,r24	 ;  jungle_actor_count, D.5096
	in r18,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r24,jungle_logic_ticks	 ;  after, jungle_logic_ticks
	lds r25,jungle_logic_ticks+1	 ;  after, jungle_logic_ticks
	out __SREG__,r18	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	cp r8,r24	 ;  before, after
	cpc r9,r25	 ;  before, after
	breq .+2	 ; 
	rjmp .L566	 ; 
	lsr r13	 ;  D.5095
	ror r12	 ;  D.5095
	movw r30,r12	 ; , D.5095
	andi r30,254	 ; ,
	std Y+6,r31	 ;  %sfp,
	std Y+5,r30	 ;  %sfp,
	movw r14,r30	 ;  D.5095,
	lsl r14	 ;  D.5095
	rol r15	 ;  D.5095
	lds r24,last_window_camera	 ;  D.5095, last_window_camera
	lds r25,last_window_camera+1	 ;  D.5095, last_window_camera
	cp r14,r24	 ;  D.5095, D.5095
	cpc r15,r25	 ;  D.5095, D.5095
	brsh .+2	 ; 
	rjmp .L567	 ; 
	movw r18,r14	 ; , D.5095
	sub r18,r24	 ; , D.5095
	sbc r19,r25	 ; , D.5095
	cpi r18,33	 ;  D.5095,
	cpc r19,__zero_reg__	 ;  D.5095
	brlo .+2	 ; 
	rjmp .L567	 ; 
	sts last_window_camera+1,r15	 ;  last_window_camera, D.5095
	sts last_window_camera,r14	 ;  last_window_camera, D.5095
.L568:
	lds r22,draw_view_byte	 ; , draw_view_byte
	lds r24,back_buffer	 ; , back_buffer
	call ProjectilesErase	 ; 
	rjmp .L570
.L606:
	ldi r25,lo8(jungle_game)	 ; ,
	mov r14,r25	 ;  p,
	ldi r25,hi8(jungle_game)	 ; ,
	mov r15,r25	 ;  p,
	rjmp .L552	 ; 
.L559:
	lds r22,jungle_game+292	 ; , jungle_game.old_pad
	movw r24,r14	 ; , p
	call JunglePlayerPose	 ; 
	ldi r20,0	 ;  D.5094
	lds r25,jungle_object_count	 ;  D.5096, jungle_object_count
	cpi r25,lo8(16)	 ;  D.5096,
	brlo .+2	 ; 
	rjmp .L718	 ; 
.L743:
	add r20,r24	 ;  D.5096, D.5096
	movw r30,r14	 ; , p
	ldd r22,Z+2	 ;  p_344->y, p_344->y
	ldd r23,Z+3	 ;  p_344->y, p_344->y
	mov r18,r4	 ; , D.5096
	ld r24,Z	 ; , p_344->x
	ldd r25,Z+1	 ; , p_344->x
	call add_actor.part.1	 ; 
	rjmp .L718	 ; 
.L570:
/* #APP */
 ;  701 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	.global JungleComposeStart
JungleComposeStart:
    sts back_overlay_ready,r1
 ;  0 "" 2
/* #NOAPP */
	lds r24,draw_opaque_count	 ;  draw_opaque_count, draw_opaque_count
	cpse r24,__zero_reg__	 ;  draw_opaque_count,
	rjmp .L582	 ; 
	lds r30,back_buffer	 ;  back_buffer, back_buffer
	ldi r31,0	 ;  D.5092
	subi r30,lo8(-(previous_baked_count))	 ;  tmp594,
	sbci r31,hi8(-(previous_baked_count))	 ;  tmp594,
	ld r24,Z	 ;  tmp595, previous_baked_count
	tst r24	 ;  tmp595
	brne .+2	 ; 
	rjmp .L583	 ; 
.L582:
	call compose_layered	 ; 
.L590:
	lds r24,audio_due	 ;  D.5096, audio_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L756	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L757	 ; 
.L589:
    lds r24,back_overlay_ready
    tst r24
    brne .Lback_overlay_done
    in r0,__SREG__
    cli
    lds r18,jungle_fields
    lds r19,jungle_fields+1
    lds r20,projectile_due
    out __SREG__,r0
    lds r24,last_present
    lds r25,last_present+1
    sub r18,r24
    sbc r19,r25
    or r18,r19
    breq .Lback_overlay_done
    tst r20
    breq .Lback_overlay_snapshot_ready
    call service_projectiles
.Lback_overlay_snapshot_ready:
    movw r22,r14
    lds r24,back_buffer
    call ProjectilesDraw
    ldi r24,1
    sts back_overlay_ready,r24
.Lback_overlay_done:
	call stream_spare
	in r24,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r18,jungle_fields	 ;  value, jungle_fields
	lds r19,jungle_fields+1	 ;  value, jungle_fields
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg_save
	lds r24,jungle_draw_period	 ;  D.5096, jungle_draw_period
	lds r20,last_present	 ;  last_present, last_present
	lds r21,last_present+1	 ;  last_present, last_present
	sub r18,r20	 ;  D.5095, last_present
	sbc r19,r21	 ;  D.5095, last_present
	ldi r25,0	 ;  D.5095
	cp r18,r24	 ;  D.5095, D.5095
	cpc r19,r25	 ;  D.5095, D.5095
	brlo .L590	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call WaitVsync	 ; 
	in r30,__SREG__	 ;  sreg_save, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts video_bank,__zero_reg__	 ;  video_bank,
	lds r24,back_buffer	 ;  back_buffer, back_buffer
	tst r24	 ;  back_buffer
	brne .+2	 ; 
	rjmp .L609	 ; 
	ldi r24,lo8(-128)	 ;  D.5093,
.L591:
	sts video_high,r24	 ;  video_high, D.5093
	lds r24,video_high	 ;  D.5096, video_high
	sts video_row_base,r24	 ;  video_row_base, D.5096
	lds r24,video_high	 ;  D.5096, video_high
	subi r24,lo8(-(112))	 ;  D.5096,
	sts video_row_limit,r24	 ;  video_row_limit, D.5096
	ldd r20,Y+5	 ;  D.5095, %sfp
	ldd r21,Y+6	 ;  D.5095, %sfp
	lsr r21	 ;  D.5095
	ror r20	 ;  D.5095
.Lpresent_view_modulo:
    cpi r20,192
    cpc r21,r1
    brlo .Lpresent_view_ready
    subi r20,192
    sbci r21,0
    rjmp .Lpresent_view_modulo
.Lpresent_view_ready:
	sts video_xbyte,r20	 ;  video_xbyte, D.5095
	sts front_camera_world+1,r15	 ;  front_camera_world, D.5095
	sts front_camera_world,r14	 ;  front_camera_world, D.5095
	lds r24,jungle_presented	 ;  D.5095, jungle_presented
	lds r25,jungle_presented+1	 ;  D.5095, jungle_presented
	adiw r24,1	 ;  D.5095,
	sts jungle_presented+1,r25	 ;  jungle_presented, D.5095
	sts jungle_presented,r24	 ;  jungle_presented, D.5095
	lds r18,jungle_fields	 ;  D.5095, jungle_fields
	lds r19,jungle_fields+1	 ;  D.5095, jungle_fields
	lds r24,last_present	 ;  last_present, last_present
	lds r25,last_present+1	 ;  last_present, last_present
	sub r18,r24	 ;  elapsed, last_present
	sbc r19,r25	 ;  elapsed, last_present
	lds r24,jungle_transition	 ;  D.5096, jungle_transition
	cpse r24,__zero_reg__	 ;  D.5096,
	rjmp .L592	 ; 
	lds r24,jungle_draw_period	 ;  D.5096, jungle_draw_period
	ldi r25,0	 ;  D.5095
	cp r24,r18	 ;  D.5095, elapsed
	cpc r25,r19	 ;  D.5095, elapsed
	brsh .L592	 ; ,
	lds r24,jungle_late_draws	 ;  D.5095, jungle_late_draws
	lds r25,jungle_late_draws+1	 ;  D.5095, jungle_late_draws
	adiw r24,1	 ;  D.5095,
	sts jungle_late_draws+1,r25	 ;  jungle_late_draws, D.5095
	sts jungle_late_draws,r24	 ;  jungle_late_draws, D.5095
.L592:
	sts jungle_transition,__zero_reg__	 ;  jungle_transition,
	lds r24,jungle_fields	 ;  D.5095, jungle_fields
	lds r25,jungle_fields+1	 ;  D.5095, jungle_fields
	sts last_present+1,r25	 ;  last_present, D.5095
	sts last_present,r24	 ;  last_present, D.5095
	out __SREG__,r30	 ;  MEM[(volatile uint8_t *)95B], sreg_save
/* #APP */
 ;  717 "/home/datastream/dev/uzebox-master/demos/Contra/src/jungle.c" 1
	.global JunglePresented
JunglePresented:
 ;  0 "" 2
/* #NOAPP */
	lds r25,back_buffer	 ;  back_buffer, back_buffer
	ldi r24,lo8(1)	 ;  tmp614,
	eor r24,r25	 ;  D.5096, back_buffer
	sts back_buffer,r24	 ;  back_buffer, D.5096
	ldd r12,Y+7	 ;  value, %sfp
	ldd r13,Y+8	 ;  value, %sfp
	rjmp .L497	 ; 
.L756:
	call refill_audio	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	tst r24	 ;  D.5096
	brne .+2	 ; 
	rjmp .L589	 ; 
.L757:
	call service_projectiles	 ; 
	rjmp .L589	 ; 
.L609:
	ldi r24,0	 ;  D.5093
	rjmp .L591	 ; 
.L567:
	movw r24,r14	 ; , D.5095
	call prepare_window.part.4	 ; 
	rjmp .L568	 ; 
.L740:
	mov r24,r17	 ;  D.5096, cell
	lsr r24	 ;  D.5096
	ldi r20,lo8(-98)	 ;  D.5096,
	add r20,r24	 ;  D.5096, D.5096
	mov r22,r17	 ;  D.5096, cell
	andi r22,lo8(1)	 ;  D.5096,
	mov r25,r22	 ;  D.5096, D.5096
	lsl r25	 ;  D.5096
	lsl r25	 ;  D.5096
	add r20,r25	 ;  D.5096, D.5096
	ldi r23,0	 ;  D.5092
	subi r22,-5	 ;  D.5092,
	sbci r23,-1	 ;  D.5092,
	lsl r22	 ;  D.5092
	rol r23	 ;  D.5092
	swap r22	 ;  D.5092
	swap r23	 ;  D.5092
	andi r23,0xf0	 ;  D.5092
	eor r23,r22	 ;  D.5092
	andi r22,0xf0	 ;  D.5092
	eor r23,r22	 ;  D.5092
	ldi r30,lo8(32)	 ; ,
	mul r24,r30	 ;  D.5096,
	movw r24,r0	 ;  D.5092
	clr __zero_reg__
	ldi r18,0	 ; 
	subi r24,112	 ; ,
	sbci r25,-13	 ; ,
	call add_actor.part.1	 ; 
	rjmp .L544	 ; 
.L534:
	ldi r25,lo8(16)	 ;  D.5092,
	ldi r24,lo8(3)	 ;  D.5092,
	rjmp .L535	 ; 
.L583:
	call compose_mobile	 ; 
	rjmp .L590	 ; 
.L736:
	call refill_audio	 ; 
	call NetworkPoll	 ; 
	lds r24,projectile_due	 ;  D.5096, projectile_due
	tst r24	 ;  D.5096
	brne .+2	 ; 
	rjmp .L530	 ; 
.L737:
	call service_projectiles	 ; 
	rjmp .L530	 ; 
.L742:
	sbrs r25,0	 ;  D.5096,
	rjmp .L605	 ; 
	ldi r30,lo8(8)	 ;  D.5102,
	ldi r31,0	 ;  D.5102
	rjmp .L550	 ; 
	.size	main, .-main

.global runtime_ready
#include "runtime_data.inc"
