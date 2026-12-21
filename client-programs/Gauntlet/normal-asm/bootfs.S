/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from bootfs.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"bootfs.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
 ;  GNU C99 (GCC) version 5.4.0 (avr)
 ; 	compiled by GNU C version 11.2.0, GMP version 6.2.1, MPFR version 4.1.0, MPC version 1.2.1
 ;  GGC heuristics: --param ggc-min-expand=100 --param ggc-min-heapsize=131072
 ;  options passed:  -I ../kernel -I ../videoMode14 -I ..
 ;  -I /home/datastream/dev/uzenet-master/custom-firmware/include
 ;  -I /home/datastream/dev/uzenet-master/custom-firmware/client
 ;  -imultilib avr5 -D__AVR_ATmega644__ -D__AVR_DEVICE_NAME__=atmega644
 ;  -D F_CPU=28636360UL -D VIDEO_MODE=0
 ;  -D VIDEO_MODE_PATH=/home/datastream/dev/uzebox-master/demos/Gauntlet/videoMode14
 ;  -D INTRO_LOGO=0 -D GAUNTLET_STREAM=1 -D VM14_SCROLL240=2
 ;  -D SCREEN_TILES_V=24 -D GAUNTLET_UZENET=1 -D GAUNTLET_LINK_CABLE=0
 ;  -D GAUNTLET_LOCAL_PREVIEW=1 -D GAUNTLET_TEST_PRESET=0 -D GAUNTLET_BL5=1
 ;  -D NO_EEPROM_FORMAT=1 -D GAUNTLET_TAS_COMPAT=0
 ;  -D GAUNTLET_DIAGNOSTICS=0 -D GAUNTLET_PASSWORDS=0
 ;  -D GAUNTLET_WRAP_RENDERER=1 -D SOUND_MIXER=3 -D ENABLE_MIXER=0
 ;  -D APU_MIXER_ENABLE=1 -D AUDIO_OUT_HSYNC_CYCLES=187
 ;  -D AUDIO_OUT_VSYNC_CYCLES=66 -D SPRITES_AUTO_PROCESS=0
 ;  -D SPRITES_VSYNC_PROCESS=0 -D VM14_RUNTIME_PALETTE=0 -D MAX_SPRITES=0
 ;  -D RAM_TILES_COUNT=1 -D SCROLLING=0 -D VRAM_TILES_H=30
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../bootfs.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/bootfs.S
 ;  -g0 -Os -Wall -Wextra -std=gnu99 -fsigned-char -ffunction-sections
 ;  -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion
 ;  -fno-strict-aliasing -fno-common -fno-move-loop-invariants
 ;  -fno-tree-loop-optimize -fira-algorithm=priority
 ;  -fno-guess-branch-probability -fverbose-asm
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
 ;  -fhoist-adjacent-loads -fident -fif-conversion -fif-conversion2
 ;  -findirect-inlining -finline -finline-atomics -finline-functions
 ;  -finline-functions-called-once -finline-small-functions -fipa-cp
 ;  -fipa-cp-alignment -fipa-icf -fipa-icf-functions -fipa-icf-variables
 ;  -fipa-profile -fipa-pure-const -fipa-ra -fipa-reference -fipa-sra
 ;  -fira-hoist-pressure -fira-share-save-slots -fira-share-spill-slots
 ;  -fisolate-erroneous-paths-dereference -fivopts -fkeep-static-consts
 ;  -fleading-underscore -flifetime-dse -flra-remat -flto-odr-type-merging
 ;  -fmath-errno -fmerge-constants -fmerge-debug-strings
 ;  -fomit-frame-pointer -foptimize-sibling-calls -fpartial-inlining
 ;  -fpeephole -fpeephole2 -fprefetch-loop-arrays -freg-struct-return
 ;  -freorder-blocks -freorder-functions -frerun-cse-after-loop
 ;  -fsched-critical-path-heuristic -fsched-dep-count-heuristic
 ;  -fsched-group-heuristic -fsched-interblock -fsched-last-insn-heuristic
 ;  -fsched-rank-heuristic -fsched-spec -fsched-spec-insn-heuristic
 ;  -fsched-stalled-insns-dep -fschedule-fusion -fsemantic-interposition
 ;  -fshow-column -fshrink-wrap -fsigned-zeros -fsplit-ivs-in-unroller
 ;  -fsplit-wide-types -fssa-phiopt -fstdarg-opt -fstrict-overflow
 ;  -fstrict-volatile-bitfields -fsync-libcalls -fthread-jumps
 ;  -ftrapping-math -ftree-bit-ccp -ftree-builtin-call-dce -ftree-ccp
 ;  -ftree-ch -ftree-coalesce-vars -ftree-copy-prop -ftree-copyrename
 ;  -ftree-dce -ftree-dominator-opts -ftree-dse -ftree-forwprop -ftree-fre
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-parallelize-loops= -ftree-phiprop -ftree-pre -ftree-pta
 ;  -ftree-reassoc -ftree-scev-cprop -ftree-sink -ftree-slsr -ftree-sra
 ;  -ftree-tail-merge -ftree-ter -ftree-vrp -funit-at-a-time -fverbose-asm
 ;  -fzero-initialized-in-bss -mcall-prologues -mstrict-X

.global	FatFs
	.section	.bss.FatFs,"aw",@nobits
	.type	FatFs, @object
	.size	FatFs, 2
FatFs:
	.zero	2
	.section	.text.pf_mount,"ax",@progbits
.global	pf_mount
	.type	pf_mount, @function
pf_mount:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 8) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 8 */
.L__stack_usage = 8
	movw r28,r24	 ;  fs, fs
	sts FatFs+1,r25	 ;  FatFs, fs
	sts FatFs,r24	 ;  FatFs, fs
	call BootFsAvailable	 ; 
	tst r24	 ; 
	brne .+2	 ; 
	rjmp .L8	 ; 
	ldi r24,lo8(41)	 ;  tmp61,
	movw r30,r28	 ; , fs
	0:
	st Z+,__zero_reg__	 ; 
	dec r24	 ;  tmp61
	brne 0b
	ldi r24,lo8(s240_lut)	 ;  tmp63,
	ldi r25,hi8(s240_lut)	 ; ,
	std Y+2,r25	 ;  fs_8(D)->sd.bufp, tmp63
	std Y+1,r24	 ;  fs_8(D)->sd.bufp, tmp63
	lds r15,render_lines_count	 ;  lines, render_lines_count
	lds r16,first_render_line	 ;  first, first_render_line
	ldi r22,lo8(-64)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	ldi r24,lo8(14)	 ; ,
	call BootFsInvoke	 ; 
	mov r17,r24	 ;  result,
	mov r22,r15	 ; , lines
	mov r24,r16	 ; , first
	call SetRenderingParameters	 ; 
	cpse r17,__zero_reg__	 ;  result,
	rjmp .L9	 ; 
	ldi r24,lo8(20)	 ; ,
	call BootFsInvoke	 ; 
.L7:
	ldi r24,lo8(16)	 ; ,
	call BootFsInvoke	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L10	 ; 
	ldi r16,0	 ;  i
.L5:
	ldd r14,Y+1	 ;  fs_8(D)->sd.bufp, fs_8(D)->sd.bufp
	ldd r15,Y+2	 ;  fs_8(D)->sd.bufp, fs_8(D)->sd.bufp
	ldi r31,lo8(32)	 ; ,
	mul r16,r31	 ;  i,
	add r14,r0	 ;  entry
	adc r15,r1	 ;  entry
	clr __zero_reg__
	movw r30,r14	 ; , entry
	ld r24,Z	 ;  D.2262, *entry_26
	cpse r24,__zero_reg__	 ;  D.2262,
	rjmp .L3	 ; 
.L6:
	ldi r17,lo8(3)	 ;  D.2261,
	rjmp .L2	 ; 
.L3:
	cpi r24,lo8(-27)	 ;  D.2262,
	breq .L4	 ; ,
	movw r30,r14	 ; , entry
	ldd r17,Z+11	 ;  MEM[(uint8_t *)entry_26 + 11B], MEM[(uint8_t *)entry_26 + 11B]
	andi r17,lo8(24)	 ;  D.2261,
	brne .L4	 ; ,
	ldi r20,lo8(11)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(__c.2040)	 ; ,
	ldi r23,hi8(__c.2040)	 ; ,
	movw r24,r14	 ; , entry
	call memcmp_P	 ; 
	or r24,r25	 ; 
	brne .L4	 ; ,
	movw r22,r14	 ; , entry
	movw r24,r28	 ; , fs
	ldi r30,lo8(22)	 ; ,
	ldi r31,lo8(120)	 ; ,
	icall
	movw r12,r22	 ;  cluster,
	movw r14,r24	 ;  cluster,
	or r22,r23	 ;  cluster
	or r22,r24	 ;  cluster
	or r22,r25	 ;  cluster
	breq .L4	 ; ,
	ldi r24,lo8(1)	 ; ,
	call BootFsSpiSpeed	 ; 
	movw r22,r14	 ; , cluster
	movw r20,r12	 ; , cluster
	movw r24,r28	 ; , fs
	ldi r30,lo8(21)	 ; ,
	ldi r31,lo8(120)	 ; ,
	icall
	ldi r24,0	 ; 
	call BootFsSpiSpeed	 ; 
	rjmp .L2	 ; 
.L4:
	subi r16,lo8(-(1))	 ;  i,
	cpi r16,lo8(16)	 ;  i,
	brne .L5	 ; ,
	ldi r24,lo8(18)	 ; ,
	call BootFsInvoke	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L6	 ; 
	rjmp .L7	 ; 
.L8:
	ldi r17,lo8(2)	 ;  D.2261,
	rjmp .L2	 ; 
.L9:
	ldi r17,lo8(6)	 ;  D.2261,
	rjmp .L2	 ; 
.L10:
	ldi r17,lo8(1)	 ;  D.2261,
.L2:
	mov r24,r17	 ; , D.2261
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(8)	 ; 
	jmp __epilogue_restores__ + ((18 - 8) * 2)	 ; 
	.size	pf_mount, .-pf_mount
	.section	.text.BootFsOpen,"ax",@progbits
.global	BootFsOpen
	.type	BootFsOpen, @function
BootFsOpen:
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	lds r28,FatFs	 ;  fs, FatFs
	lds r29,FatFs+1	 ;  fs, FatFs
	std Y+39,__zero_reg__	 ;  fs_6->valid,
	std Y+40,__zero_reg__	 ;  fs_6->opened,
	ldi r25,lo8(-1)	 ;  D.2270,
	add r25,r24	 ;  D.2270, index
	cpi r25,lo8(11)	 ;  D.2270,
	brsh .L23	 ; ,
	mov r15,r24	 ;  index, index
	ldi r24,lo8(19)	 ; ,
	call BootFsInvoke	 ; 
	std Y+36,__zero_reg__	 ;  fs_6->sector,
	std Y+35,__zero_reg__	 ;  fs_6->sector,
	ldi r17,lo8(121)	 ;  n,
.L21:
	call Advance	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L20	 ; 
.L22:
	ldi r24,lo8(1)	 ;  D.2269,
	rjmp .L19	 ; 
.L20:
	subi r17,lo8(-(-1))	 ;  n,
	brne .L21	 ; ,
	ldi r24,lo8(16)	 ; ,
	call BootFsInvoke	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L22	 ; 
	ldd r16,Y+1	 ;  D.2272, fs_6->sd.bufp
	ldd r17,Y+2	 ;  D.2272, fs_6->sd.bufp
	ldi r20,lo8(4)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(__c.2064)	 ; ,
	ldi r23,hi8(__c.2064)	 ; ,
	movw r24,r16	 ; , D.2272
	call memcmp_P	 ; 
	or r24,r25	 ; 
	brne .L24	 ; ,
	movw r26,r28	 ;  tmp58, fs
	adiw r26,23	 ;  tmp58,
	ldi r24,lo8(32)	 ; ,
	mul r15,r24	 ;  index,
	add r16,r0	 ;  D.2271
	adc r17,r1	 ;  D.2271
	clr __zero_reg__
	movw r30,r16	 ;  D.2274, D.2271
	adiw r30,16	 ;  D.2274,
	ldi r24,lo8(8)	 ;  tmp63,
	0:
	ld r0,Z+	 ; 
	st X+,r0	 ; 
	dec r24	 ;  tmp63
	brne 0b
	ldi r24,lo8(1)	 ;  tmp64,
	std Y+40,r24	 ;  fs_6->opened, tmp64
	ldi r22,0	 ; 
	ldi r23,0	 ; 
	movw r24,r22	 ; 
	call pf_lseek	 ; 
	rjmp .L19	 ; 
.L23:
	ldi r24,lo8(3)	 ;  D.2269,
	rjmp .L19	 ; 
.L24:
	ldi r24,lo8(6)	 ;  D.2269,
.L19:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(5)	 ; 
	jmp __epilogue_restores__ + ((18 - 5) * 2)	 ; 
	.size	BootFsOpen, .-BootFsOpen
	.section	.text.pf_open,"ax",@progbits
.global	pf_open
	.type	pf_open, @function
pf_open:
	push r10	 ; 
	push r11	 ; 
	push r12	 ; 
	push r13	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 9 */
.L__stack_usage = 9
	movw r12,r24	 ;  path, path
	lds r28,FatFs	 ;  fs, FatFs
	lds r29,FatFs+1	 ;  fs, FatFs
	std Y+39,__zero_reg__	 ;  fs_8->valid,
	std Y+40,__zero_reg__	 ;  fs_8->opened,
	ldi r24,lo8(19)	 ; ,
	call BootFsInvoke	 ; 
	std Y+36,__zero_reg__	 ;  fs_8->sector,
	std Y+35,__zero_reg__	 ;  fs_8->sector,
.L26:
	ldd r24,Y+35	 ;  fs_8->sector, fs_8->sector
	ldd r25,Y+36	 ;  fs_8->sector, fs_8->sector
	cpi r24,121	 ;  fs_8->sector,
	cpc r25,__zero_reg__	 ;  fs_8->sector
	brsh .L45	 ; ,
	call Advance	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L26	 ; 
.L29:
	ldi r24,lo8(1)	 ;  D.2278,
	rjmp .L27	 ; 
.L45:
	clr r15	 ;  i
	inc r15	 ;  i
.L36:
	ldi r24,lo8(16)	 ; ,
	call BootFsInvoke	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L29	 ; 
	ldd r10,Y+1	 ;  fs_8->sd.bufp, fs_8->sd.bufp
	ldd r11,Y+2	 ;  fs_8->sd.bufp, fs_8->sd.bufp
	tst r15	 ;  i
	breq .L33	 ; ,
	ldi r20,lo8(4)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(__c.2075)	 ; ,
	ldi r23,hi8(__c.2075)	 ; ,
	movw r24,r10	 ; , fs_8->sd.bufp
	call memcmp_P	 ; 
	or r24,r25	 ; 
	brne .L37	 ; ,
	clr r15	 ;  i
	inc r15	 ;  i
.L33:
	movw r16,r10	 ;  entry, fs_8->sd.bufp
	ldi r24,lo8(32)	 ; ,
	mul r15,r24	 ;  i,
	add r16,r0	 ;  entry
	adc r17,r1	 ;  entry
	clr __zero_reg__
	movw r30,r16	 ; , entry
	ld r24,Z	 ;  *entry_25, *entry_25
	cpse r24,__zero_reg__	 ;  *entry_25,
	rjmp .L31	 ; 
.L35:
	ldi r24,lo8(3)	 ;  D.2278,
	rjmp .L27	 ; 
.L31:
	movw r22,r12	 ; , path
	movw r24,r16	 ; , entry
	call strcmp	 ; 
	or r24,r25	 ; 
	breq .L32	 ; ,
	inc r15	 ;  i
	ldi r31,lo8(16)	 ; ,
	cpse r15,r31	 ;  i,
	rjmp .L33	 ; 
	rjmp .L46	 ; 
.L32:
	movw r26,r28	 ;  tmp68, fs
	adiw r26,23	 ;  tmp68,
	movw r30,r16	 ;  D.2283, entry
	adiw r30,16	 ;  D.2283,
	ldi r24,lo8(8)	 ;  tmp70,
	0:
	ld r0,Z+	 ; 
	st X+,r0	 ; 
	dec r24	 ;  tmp70
	brne 0b
	ldi r24,lo8(1)	 ;  tmp71,
	std Y+40,r24	 ;  fs_8->opened, tmp71
	ldi r22,0	 ; 
	ldi r23,0	 ; 
	movw r24,r22	 ; 
	call pf_lseek	 ; 
	rjmp .L27	 ; 
.L46:
	call Advance	 ; 
	mov r15,__zero_reg__	 ;  i
	tst r24	 ; 
	breq .L35	 ; ,
	rjmp .L36	 ; 
.L37:
	ldi r24,lo8(6)	 ;  D.2278,
.L27:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r13	 ; 
	pop r12	 ; 
	pop r11	 ; 
	pop r10	 ; 
	ret
	.size	pf_open, .-pf_open
	.section	.text.pf_read,"ax",@progbits
.global	pf_read
	.type	pf_read, @function
pf_read:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 18 */
.L__stack_usage = 18
	movw r12,r24	 ;  buffer, buffer
	movw r16,r22	 ;  count, count
	movw r2,r20	 ;  read, read
	lds r28,FatFs	 ;  fs, FatFs
	lds r29,FatFs+1	 ;  fs, FatFs
	movw r30,r20	 ; , read
	std Z+1,__zero_reg__	 ;  *read_15(D),
	st Z,__zero_reg__	 ;  *read_15(D),
	ldd r24,Y+40	 ;  fs_12->opened, fs_12->opened
	tst r24	 ;  fs_12->opened
	brne .+2	 ; 
	rjmp .L58	 ; 
	ldd r20,Y+23	 ;  D.2289, fs_12->fsize
	ldd r21,Y+24	 ;  D.2289, fs_12->fsize
	ldd r22,Y+25	 ;  D.2289, fs_12->fsize
	ldd r23,Y+26	 ;  D.2289, fs_12->fsize
	ldd r24,Y+31	 ;  D.2289, fs_12->fptr
	ldd r25,Y+32	 ;  D.2289, fs_12->fptr
	ldd r26,Y+33	 ;  D.2289, fs_12->fptr
	ldd r27,Y+34	 ;  D.2289, fs_12->fptr
	movw r4,r16	 ;  D.2289, count
	mov r6,__zero_reg__	 ;  D.2289
	mov r7,__zero_reg__	 ;  D.2289
	movw r8,r20	 ;  D.2289, D.2289
	movw r10,r22	 ;  D.2289, D.2289
	sub r8,r24	 ;  D.2289, D.2289
	sbc r9,r25	 ;  D.2289, D.2289
	sbc r10,r26	 ;  D.2289, D.2289
	sbc r11,r27	 ;  D.2289, D.2289
	cp r8,r4	 ;  D.2289, D.2289
	cpc r9,r5	 ;  D.2289, D.2289
	cpc r10,r6	 ;  D.2289, D.2289
	cpc r11,r7	 ;  D.2289, D.2289
	brsh .L50	 ; ,
	movw r16,r20	 ;  count,
	sub r16,r24	 ;  count, D.2289
	sbc r17,r25	 ;  count, D.2289
	rjmp .L50	 ; 
.L52:
	call Advance	 ; 
	tst r24	 ; 
	breq .L56	 ; ,
.L51:
	ldd r18,Y+35	 ;  fs_12->sector, fs_12->sector
	ldd r19,Y+36	 ;  fs_12->sector, fs_12->sector
	cp r18,r14	 ;  fs_12->sector, sector
	cpc r19,r15	 ;  fs_12->sector, sector
	brlo .L52	 ; ,
	ldd r22,Y+31	 ;  fs_12->fptr, fs_12->fptr
	ldd r23,Y+32	 ;  fs_12->fptr, fs_12->fptr
	movw r10,r22	 ;  offset, fs_12->fptr
	ldi r31,1	 ; ,
	and r11,r31	 ;  offset,
	ldi r24,0	 ;  tmp84
	ldi r25,lo8(2)	 ; ,
	sub r24,r10	 ;  count, offset
	sbc r25,r11	 ;  count, offset
	movw r14,r16	 ;  count, count
	cp r24,r16	 ;  count, count
	cpc r25,r17	 ;  count, count
	brsh .L53	 ; ,
	movw r14,r24	 ;  count, count
.L53:
	cp r12,__zero_reg__	 ;  buffer
	cpc r13,__zero_reg__	 ;  buffer
	brne .L62	 ; ,
.L54:
	ldd r24,Y+31	 ;  fs_12->fptr, fs_12->fptr
	ldd r25,Y+32	 ;  fs_12->fptr, fs_12->fptr
	ldd r26,Y+33	 ;  fs_12->fptr, fs_12->fptr
	ldd r27,Y+34	 ;  fs_12->fptr, fs_12->fptr
	add r24,r14	 ;  D.2289, count
	adc r25,r15	 ;  D.2289, count
	adc r26,__zero_reg__	 ;  D.2289
	adc r27,__zero_reg__	 ;  D.2289
	std Y+31,r24	 ;  fs_12->fptr, D.2289
	std Y+32,r25	 ;  fs_12->fptr, D.2289
	std Y+33,r26	 ;  fs_12->fptr, D.2289
	std Y+34,r27	 ;  fs_12->fptr, D.2289
	movw r30,r2	 ; , read
	ld r24,Z	 ;  *read_15(D), *read_15(D)
	ldd r25,Z+1	 ;  *read_15(D), *read_15(D)
	add r24,r14	 ;  D.2290, count
	adc r25,r15	 ;  D.2290, count
	std Z+1,r25	 ;  *read_15(D), D.2290
	st Z,r24	 ;  *read_15(D), D.2290
	sub r16,r14	 ;  count, count
	sbc r17,r15	 ;  count, count
.L50:
	cp r16,__zero_reg__	 ;  count
	cpc r17,__zero_reg__	 ;  count
	breq .L63	 ; ,
	ldd r24,Y+31	 ;  fs_12->fptr, fs_12->fptr
	ldd r25,Y+32	 ;  fs_12->fptr, fs_12->fptr
	ldd r26,Y+33	 ;  fs_12->fptr, fs_12->fptr
	ldd r27,Y+34	 ;  fs_12->fptr, fs_12->fptr
	ldi r18,9	 ; ,
	1:
	lsr r27	 ;  D.2289
	ror r26	 ;  D.2289
	ror r25	 ;  D.2289
	ror r24	 ;  D.2289
	dec r18	 ; 
	brne 1b
	ldd r14,Y+27	 ;  fs_12->base, fs_12->base
	ldd r15,Y+28	 ;  fs_12->base, fs_12->base
	add r14,r24	 ;  sector, D.2289
	adc r15,r25	 ;  sector, D.2289
	rjmp .L51	 ; 
.L56:
	ldi r24,lo8(1)	 ;  D.2287,
	rjmp .L48	 ; 
.L62:
	ldd r24,Y+39	 ;  fs_12->valid, fs_12->valid
	cpse r24,__zero_reg__	 ;  fs_12->valid,
	rjmp .L55	 ; 
	ldi r24,lo8(16)	 ; ,
	call BootFsInvoke	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L56	 ; 
	ldi r24,lo8(1)	 ;  tmp86,
	std Y+39,r24	 ;  fs_12->valid, tmp86
.L55:
	ldd r22,Y+1	 ;  fs_12->sd.bufp, fs_12->sd.bufp
	ldd r23,Y+2	 ;  fs_12->sd.bufp, fs_12->sd.bufp
	add r22,r10	 ;  D.2292, offset
	adc r23,r11	 ;  D.2292, offset
	movw r20,r14	 ; , count
	movw r24,r12	 ; , buffer
	call memmove	 ; 
	add r12,r14	 ;  buffer, count
	adc r13,r15	 ;  buffer, count
	rjmp .L54	 ; 
.L63:
	ldi r24,0	 ;  D.2287
	rjmp .L48	 ; 
.L58:
	ldi r24,lo8(4)	 ;  D.2287,
.L48:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(18)	 ; 
	jmp __epilogue_restores__ + ((18 - 18) * 2)	 ; 
	.size	pf_read, .-pf_read
	.section	.text.pf_lseek,"ax",@progbits
.global	pf_lseek
	.type	pf_lseek, @function
pf_lseek:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 8) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 8 */
.L__stack_usage = 8
	lds r28,FatFs	 ;  fs, FatFs
	lds r29,FatFs+1	 ;  fs, FatFs
	ldd r18,Y+40	 ;  fs_7->opened, fs_7->opened
	tst r18	 ;  fs_7->opened
	brne .+2	 ; 
	rjmp .L72	 ; 
	ldd r16,Y+23	 ;  offset, fs_7->fsize
	ldd r17,Y+24	 ;  offset, fs_7->fsize
	ldd r18,Y+25	 ;  offset, fs_7->fsize
	ldd r19,Y+26	 ;  offset, fs_7->fsize
	movw r12,r16	 ;  offset, offset
	movw r14,r18	 ;  offset, offset
	cp r22,r16	 ;  offset, offset
	cpc r23,r17	 ;  offset, offset
	cpc r24,r18	 ;  offset, offset
	cpc r25,r19	 ;  offset, offset
	brsh .L66	 ; ,
	movw r12,r22	 ;  offset, offset
	movw r14,r24	 ;  offset, offset
.L66:
	ldd r20,Y+27	 ;  D.2299, fs_7->base
	ldd r21,Y+28	 ;  D.2299, fs_7->base
	movw r26,r14	 ;  D.2300, offset
	movw r24,r12	 ;  D.2300, offset
	cp r16,r12	 ;  offset, offset
	cpc r17,r13	 ;  offset, offset
	cpc r18,r14	 ;  offset, offset
	cpc r19,r15	 ;  offset, offset
	brne .L67	 ; ,
	cp r12,__zero_reg__	 ;  offset
	cpc r13,__zero_reg__	 ;  offset
	cpc r14,__zero_reg__	 ;  offset
	cpc r15,__zero_reg__	 ;  offset
	breq .L67	 ; ,
	sbiw r24,1	 ;  D.2300,
	sbc r26,__zero_reg__	 ;  D.2300
	sbc r27,__zero_reg__	 ;  D.2300
.L67:
	ldi r18,9	 ; ,
	1:
	lsr r27	 ;  D.2300
	ror r26	 ;  D.2300
	ror r25	 ;  D.2300
	ror r24	 ;  D.2300
	dec r18	 ; 
	brne 1b
	movw r16,r24	 ;  sector, D.2297
	add r16,r20	 ;  sector, D.2299
	adc r17,r21	 ;  sector, D.2299
	ldd r24,Y+35	 ;  fs_7->sector, fs_7->sector
	ldd r25,Y+36	 ;  fs_7->sector, fs_7->sector
	cp r16,r24	 ;  sector, fs_7->sector
	cpc r17,r25	 ;  sector, fs_7->sector
	brsh .L70	 ; ,
	ldi r24,lo8(19)	 ; ,
	call BootFsInvoke	 ; 
	std Y+36,__zero_reg__	 ;  fs_7->sector,
	std Y+35,__zero_reg__	 ;  fs_7->sector,
	std Y+39,__zero_reg__	 ;  fs_7->valid,
.L70:
	ldd r24,Y+35	 ;  fs_7->sector, fs_7->sector
	ldd r25,Y+36	 ;  fs_7->sector, fs_7->sector
	cp r24,r16	 ;  fs_7->sector, sector
	cpc r25,r17	 ;  fs_7->sector, sector
	brsh .L77	 ; ,
	call Advance	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L70	 ; 
	ldi r24,lo8(1)	 ;  D.2296,
	rjmp .L65	 ; 
.L77:
	std Y+31,r12	 ;  fs_7->fptr, offset
	std Y+32,r13	 ;  fs_7->fptr, offset
	std Y+33,r14	 ;  fs_7->fptr, offset
	std Y+34,r15	 ;  fs_7->fptr, offset
	ldi r24,0	 ;  D.2296
	rjmp .L65	 ; 
.L72:
	ldi r24,lo8(4)	 ;  D.2296,
.L65:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(8)	 ; 
	jmp __epilogue_restores__ + ((18 - 8) * 2)	 ; 
	.size	pf_lseek, .-pf_lseek
	.section	.progmem.data.__c.2040,"a",@progbits
	.type	__c.2040, @object
	.size	__c.2040, 12
__c.2040:
	.string	"GAUNT128UZE"
	.section	.progmem.data.__c.2064,"a",@progbits
	.type	__c.2064, @object
	.size	__c.2064, 5
__c.2064:
	.string	"GAF2"
	.section	.progmem.data.__c.2075,"a",@progbits
	.type	__c.2075, @object
	.size	__c.2075, 5
__c.2075:
	.string	"GAF2"
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
