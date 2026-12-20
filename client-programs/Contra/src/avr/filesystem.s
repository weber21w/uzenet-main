/* AVR assembly baseline derived from petitfatfs/pff.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"pff.c"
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
 ;  /home/datastream/dev/uzebox-master/kernel/petitfatfs/pff.c -mn-flash=1
 ;  -mno-skip-bug -mmcu=avr5 -auxbase-strip src/avr/filesystem.s -Os -Wall
 ;  -Wextra -std=gnu99 -fno-common -ffunction-sections -fdata-sections
 ;  -fverbose-asm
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
 ;  -finline-atomics -finline-functions -finline-functions-called-once
 ;  -finline-small-functions -fipa-cp -fipa-cp-alignment -fipa-icf
 ;  -fipa-icf-functions -fipa-icf-variables -fipa-profile -fipa-pure-const
 ;  -fipa-ra -fipa-reference -fipa-sra -fira-hoist-pressure
 ;  -fira-share-save-slots -fira-share-spill-slots
 ;  -fisolate-erroneous-paths-dereference -fivopts -fkeep-static-consts
 ;  -fleading-underscore -flifetime-dse -flra-remat -flto-odr-type-merging
 ;  -fmath-errno -fmerge-constants -fmerge-debug-strings
 ;  -fmove-loop-invariants -fomit-frame-pointer -foptimize-sibling-calls
 ;  -fpartial-inlining -fpeephole -fpeephole2 -fprefetch-loop-arrays
 ;  -freg-struct-return -freorder-blocks -freorder-functions
 ;  -frerun-cse-after-loop -fsched-critical-path-heuristic
 ;  -fsched-dep-count-heuristic -fsched-group-heuristic -fsched-interblock
 ;  -fsched-last-insn-heuristic -fsched-rank-heuristic -fsched-spec
 ;  -fsched-spec-insn-heuristic -fsched-stalled-insns-dep -fschedule-fusion
 ;  -fsemantic-interposition -fshow-column -fshrink-wrap -fsigned-zeros
 ;  -fsplit-ivs-in-unroller -fsplit-wide-types -fssa-phiopt -fstdarg-opt
 ;  -fstrict-aliasing -fstrict-overflow -fstrict-volatile-bitfields
 ;  -fsync-libcalls -fthread-jumps -ftoplevel-reorder -ftrapping-math
 ;  -ftree-bit-ccp -ftree-builtin-call-dce -ftree-ccp -ftree-ch
 ;  -ftree-coalesce-vars -ftree-copy-prop -ftree-copyrename -ftree-dce
 ;  -ftree-dominator-opts -ftree-dse -ftree-forwprop -ftree-fre
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-loop-optimize -ftree-parallelize-loops= -ftree-phiprop
 ;  -ftree-pre -ftree-pta -ftree-reassoc -ftree-scev-cprop -ftree-sink
 ;  -ftree-slsr -ftree-sra -ftree-switch-conversion -ftree-tail-merge
 ;  -ftree-ter -ftree-vrp -funit-at-a-time -fverbose-asm
 ;  -fzero-initialized-in-bss

	.section	.text.ld_dword,"ax",@progbits
	.type	ld_dword, @function
ld_dword:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24	 ;  ptr, ptr
	ldd r22,Z+2	 ;  MEM[(const BYTE *)ptr_1(D) + 2B], MEM[(const BYTE *)ptr_1(D) + 2B]
	ldd r23,Z+3	 ;  MEM[(const BYTE *)ptr_1(D) + 2B], MEM[(const BYTE *)ptr_1(D) + 2B]
	movw r24,r22	 ;  rv, MEM[(const BYTE *)ptr_1(D) + 2B]
	ldi r26,0	 ;  rv
	ldi r27,0	 ;  rv
	mov r27,r26	 ;  D.2364, rv
	mov r26,r25	 ;  D.2364, rv
	mov r25,r24	 ;  D.2364, rv
	clr r24	 ;  D.2364
	ldd r18,Z+1	 ;  MEM[(const BYTE *)ptr_1(D) + 1B], MEM[(const BYTE *)ptr_1(D) + 1B]
	or r24,r18	 ;  rv, MEM[(const BYTE *)ptr_1(D) + 1B]
	mov r27,r26	 ;  D.2364, rv
	mov r26,r25	 ;  D.2364, rv
	mov r25,r24	 ;  D.2364, rv
	clr r24	 ;  D.2364
	ld r18,Z	 ;  *ptr_1(D), *ptr_1(D)
	movw r22,r24	 ;  rv, D.2364
	movw r24,r26	 ;  rv, D.2364
	or r22,r18	 ;  rv, *ptr_1(D)
	ret
	.size	ld_dword, .-ld_dword
	.section	.text.clust2sect,"ax",@progbits
	.type	clust2sect, @function
clust2sect:
	push r16	 ; 
	push r17	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	lds r30,FatFs	 ;  fs, FatFs
	lds r31,FatFs+1	 ;  fs, FatFs
	movw r18,r22	 ;  clst, clst
	movw r20,r24	 ;  clst, clst
	subi r18,2	 ;  clst,
	sbc r19,__zero_reg__	 ;  clst
	sbc r20,__zero_reg__	 ;  clst
	sbc r21,__zero_reg__	 ;  clst
	ldd r24,Z+6	 ;  fs_3->n_fatent, fs_3->n_fatent
	ldd r25,Z+7	 ;  fs_3->n_fatent, fs_3->n_fatent
	ldd r26,Z+8	 ;  fs_3->n_fatent, fs_3->n_fatent
	ldd r27,Z+9	 ;  fs_3->n_fatent, fs_3->n_fatent
	sbiw r24,2	 ;  D.2370,
	sbc r26,__zero_reg__	 ;  D.2370
	sbc r27,__zero_reg__	 ;  D.2370
	cp r18,r24	 ;  clst, D.2370
	cpc r19,r25	 ;  clst, D.2370
	cpc r20,r26	 ;  clst, D.2370
	cpc r21,r27	 ;  clst, D.2370
	brsh .L4	 ; ,
	ldd r26,Z+2	 ;  fs_3->csize, fs_3->csize
	ldi r27,0	 ; 
	call __muluhisi3
	ldd r16,Z+18	 ;  fs_3->database, fs_3->database
	ldd r17,Z+19	 ;  fs_3->database, fs_3->database
	ldd r18,Z+20	 ;  fs_3->database, fs_3->database
	ldd r19,Z+21	 ;  fs_3->database, fs_3->database
	add r22,r16	 ;  D.2369, fs_3->database
	adc r23,r17	 ;  D.2369, fs_3->database
	adc r24,r18	 ;  D.2369, fs_3->database
	adc r25,r19	 ;  D.2369, fs_3->database
	rjmp .L3	 ; 
.L4:
	ldi r22,0	 ;  D.2369
	ldi r23,0	 ;  D.2369
	movw r24,r22	 ;  D.2369
.L3:
/* epilogue start */
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	clust2sect, .-clust2sect
	.section	.text.dir_rewind,"ax",@progbits
	.type	dir_rewind, @function
dir_rewind:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r26,r24	 ;  dj, dj
	lds r30,FatFs	 ;  fs, FatFs
	lds r31,FatFs+1	 ;  fs, FatFs
	adiw r26,1
	st X,__zero_reg__	 ; 
	st -X,__zero_reg__	 ; 
	adiw r26,4	 ;  dj_7(D)->sclust
	ld r22,X+	 ;  clst
	ld r23,X+	 ;  clst
	ld r24,X+	 ;  clst
	ld r25,X	 ;  clst
	sbiw r26,4+3	 ;  dj_7(D)->sclust
	cpi r22,1	 ;  clst,
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	breq .L12	 ; ,
	ldd r16,Z+6	 ;  fs_6->n_fatent, fs_6->n_fatent
	ldd r17,Z+7	 ;  fs_6->n_fatent, fs_6->n_fatent
	ldd r18,Z+8	 ;  fs_6->n_fatent, fs_6->n_fatent
	ldd r19,Z+9	 ;  fs_6->n_fatent, fs_6->n_fatent
	cp r22,r16	 ;  clst, fs_6->n_fatent
	cpc r23,r17	 ;  clst, fs_6->n_fatent
	cpc r24,r18	 ;  clst, fs_6->n_fatent
	cpc r25,r19	 ;  clst, fs_6->n_fatent
	brsh .L12	 ; ,
	cp r22,__zero_reg__	 ;  clst
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	brne .L8	 ; ,
	ld r18,Z	 ;  fs_6->fs_type, fs_6->fs_type
	cpi r18,lo8(3)	 ;  fs_6->fs_type,
	brne .L8	 ; ,
	ldd r22,Z+14	 ;  clst, fs_6->dirbase
	ldd r23,Z+15	 ;  clst, fs_6->dirbase
	ldd r24,Z+16	 ;  clst, fs_6->dirbase
	ldd r25,Z+17	 ;  clst, fs_6->dirbase
.L8:
	movw r28,r26	 ;  dj, dj
	std Y+8,r22	 ;  dj_7(D)->clust, clst
	std Y+9,r23	 ;  dj_7(D)->clust, clst
	std Y+10,r24	 ;  dj_7(D)->clust, clst
	std Y+11,r25	 ;  dj_7(D)->clust, clst
	cp r22,__zero_reg__	 ;  clst
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	breq .L9	 ; ,
	call clust2sect	 ; 
	rjmp .L10	 ; 
.L9:
	ldd r22,Z+14	 ;  D.2375, fs_6->dirbase
	ldd r23,Z+15	 ;  D.2375, fs_6->dirbase
	ldd r24,Z+16	 ;  D.2375, fs_6->dirbase
	ldd r25,Z+17	 ;  D.2375, fs_6->dirbase
.L10:
	std Y+12,r22	 ;  dj_7(D)->sect, D.2375
	std Y+13,r23	 ;  dj_7(D)->sect, D.2375
	std Y+14,r24	 ;  dj_7(D)->sect, D.2375
	std Y+15,r25	 ;  dj_7(D)->sect, D.2375
	ldi r24,0	 ;  D.2374
	ldi r25,0	 ;  D.2374
	rjmp .L7	 ; 
.L12:
	ldi r24,lo8(1)	 ;  D.2374,
	ldi r25,0	 ;  D.2374
.L7:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	dir_rewind, .-dir_rewind
	.section	.text.get_fat,"ax",@progbits
	.type	get_fat, @function
get_fat:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	 ; SP -= 4	 ; 
	rcall .
	rcall .
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 4 */
/* stack size = 8 */
.L__stack_usage = 8
	cpi r22,2	 ;  clst,
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	brsh .+2	 ; 
	rjmp .L20	 ; 
	lds r30,FatFs	 ;  fs, FatFs
	lds r31,FatFs+1	 ;  fs, FatFs
	ldd r16,Z+6	 ;  fs_4->n_fatent, fs_4->n_fatent
	ldd r17,Z+7	 ;  fs_4->n_fatent, fs_4->n_fatent
	ldd r18,Z+8	 ;  fs_4->n_fatent, fs_4->n_fatent
	ldd r19,Z+9	 ;  fs_4->n_fatent, fs_4->n_fatent
	cp r22,r16	 ;  clst, fs_4->n_fatent
	cpc r23,r17	 ;  clst, fs_4->n_fatent
	cpc r24,r18	 ;  clst, fs_4->n_fatent
	cpc r25,r19	 ;  clst, fs_4->n_fatent
	brlo .+2	 ; 
	rjmp .L20	 ; 
	movw r20,r22	 ;  clst, clst
	movw r22,r24	 ;  clst, clst
	ld r24,Z	 ;  D.2384, fs_4->fs_type
	cpi r24,lo8(2)	 ;  D.2384,
	breq .L17	 ; ,
	cpi r24,lo8(3)	 ;  D.2384,
	breq .L18	 ; ,
	rjmp .L20	 ; 
.L17:
	movw r18,r20	 ;  D.2385,
	clr r19	 ;  D.2385
	lsl r18	 ;  D.2385
	rol r19	 ;  D.2385
	mov r20,r21	 ;  D.2383, clst
	mov r21,r22	 ;  D.2383, clst
	mov r22,r23	 ;  D.2383, clst
	clr r23	 ;  D.2383
	ldd r24,Z+10	 ;  fs_4->fatbase, fs_4->fatbase
	ldd r25,Z+11	 ;  fs_4->fatbase, fs_4->fatbase
	ldd r26,Z+12	 ;  fs_4->fatbase, fs_4->fatbase
	ldd r27,Z+13	 ;  fs_4->fatbase, fs_4->fatbase
	add r20,r24	 ;  D.2383, fs_4->fatbase
	adc r21,r25	 ;  D.2383, fs_4->fatbase
	adc r22,r26	 ;  D.2383, fs_4->fatbase
	adc r23,r27	 ;  D.2383, fs_4->fatbase
	ldi r16,lo8(2)	 ; ,
	ldi r17,0	 ; 
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call disk_readp	 ; 
	or r24,r25	 ; 
	brne .L20	 ; ,
	ldd r22,Y+1	 ;  MEM[(const BYTE *)&buf], MEM[(const BYTE *)&buf]
	ldd r23,Y+2	 ;  MEM[(const BYTE *)&buf], MEM[(const BYTE *)&buf]
	ldi r24,0	 ;  D.2382
	ldi r25,0	 ;  D.2382
	rjmp .L15	 ; 
.L18:
	movw r18,r20	 ;  D.2385,
	andi r18,127	 ;  D.2385,
	clr r19	 ;  D.2385
	lsl r18	 ;  D.2385
	rol r19	 ;  D.2385
	lsl r18	 ;  D.2385
	rol r19	 ;  D.2385
	ldi r25,7	 ; ,
	1:
	lsr r23	 ;  D.2383
	ror r22	 ;  D.2383
	ror r21	 ;  D.2383
	ror r20	 ;  D.2383
	dec r25	 ; 
	brne 1b
	ldd r24,Z+10	 ;  fs_4->fatbase, fs_4->fatbase
	ldd r25,Z+11	 ;  fs_4->fatbase, fs_4->fatbase
	ldd r26,Z+12	 ;  fs_4->fatbase, fs_4->fatbase
	ldd r27,Z+13	 ;  fs_4->fatbase, fs_4->fatbase
	add r20,r24	 ;  D.2383, fs_4->fatbase
	adc r21,r25	 ;  D.2383, fs_4->fatbase
	adc r22,r26	 ;  D.2383, fs_4->fatbase
	adc r23,r27	 ;  D.2383, fs_4->fatbase
	ldi r16,lo8(4)	 ; ,
	ldi r17,0	 ; 
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call disk_readp	 ; 
	or r24,r25	 ; 
	brne .L20	 ; ,
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call ld_dword	 ; 
	andi r25,15	 ;  D.2382,
	rjmp .L15	 ; 
.L20:
	ldi r22,lo8(1)	 ;  D.2382,
	ldi r23,0	 ;  D.2382
	ldi r24,0	 ;  D.2382
	ldi r25,0	 ;  D.2382
.L15:
/* epilogue start */
	 ; SP += 4	 ; 
	pop __tmp_reg__
	pop __tmp_reg__
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	get_fat, .-get_fat
	.section	.text.open_file_entry.part.1,"ax",@progbits
	.type	open_file_entry.part.1, @function
open_file_entry.part.1:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24	 ;  fs, fs
	movw r30,r22	 ;  dir, dir
	lds r26,FatFs	 ;  FatFs, FatFs
	lds r27,FatFs+1	 ;  FatFs, FatFs
	ld r24,X	 ;  fs_12->fs_type, fs_12->fs_type
	cpi r24,lo8(3)	 ;  fs_12->fs_type,
	brne .L23	 ; ,
	ldd r20,Z+20	 ;  MEM[(const BYTE *)dir_1(D) + 20B], MEM[(const BYTE *)dir_1(D) + 20B]
	ldd r21,Z+21	 ;  MEM[(const BYTE *)dir_1(D) + 20B], MEM[(const BYTE *)dir_1(D) + 20B]
	ldi r22,0	 ;  clst
	ldi r23,0	 ;  clst
	movw r22,r20	 ;  clst, clst
	clr r21	 ;  clst
	clr r20	 ;  clst
	rjmp .L22	 ; 
.L23:
	ldi r20,0	 ;  clst
	ldi r21,0	 ;  clst
	movw r22,r20	 ;  clst
.L22:
	ldd r24,Z+26	 ;  MEM[(const BYTE *)dir_1(D) + 26B], MEM[(const BYTE *)dir_1(D) + 26B]
	ldd r25,Z+27	 ;  MEM[(const BYTE *)dir_1(D) + 26B], MEM[(const BYTE *)dir_1(D) + 26B]
	ldi r26,0	 ;  D.2396
	ldi r27,0	 ;  D.2396
	or r20,r24	 ;  clst, D.2396
	or r21,r25	 ;  clst, D.2396
	or r22,r26	 ;  clst, D.2396
	or r23,r27	 ;  clst, D.2396
	std Y+30,r20	 ;  fs_3(D)->org_clust, clst
	std Y+31,r21	 ;  fs_3(D)->org_clust, clst
	std Y+32,r22	 ;  fs_3(D)->org_clust, clst
	std Y+33,r23	 ;  fs_3(D)->org_clust, clst
	movw r24,r30	 ; , dir
	adiw r24,28	 ; ,
	call ld_dword	 ; 
	std Y+26,r22	 ;  fs_3(D)->fsize, D.2396
	std Y+27,r23	 ;  fs_3(D)->fsize, D.2396
	std Y+28,r24	 ;  fs_3(D)->fsize, D.2396
	std Y+29,r25	 ;  fs_3(D)->fsize, D.2396
	std Y+22,__zero_reg__	 ;  fs_3(D)->fptr,
	std Y+23,__zero_reg__	 ;  fs_3(D)->fptr,
	std Y+24,__zero_reg__	 ;  fs_3(D)->fptr,
	std Y+25,__zero_reg__	 ;  fs_3(D)->fptr,
	ldi r24,lo8(1)	 ;  tmp62,
	std Y+1,r24	 ;  fs_3(D)->flag, tmp62
	ldi r24,0	 ; 
	ldi r25,0	 ; 
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	open_file_entry.part.1, .-open_file_entry.part.1
	.section	.text.check_fs,"ax",@progbits
	.type	check_fs, @function
check_fs:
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
	movw r28,r24	 ;  buf, buf
	movw r12,r20	 ;  sect, sect
	movw r14,r22	 ;  sect, sect
	ldi r16,lo8(2)	 ; ,
	ldi r17,0	 ; 
	ldi r18,lo8(-2)	 ; ,
	ldi r19,lo8(1)	 ; ,
	call disk_readp	 ; 
	or r24,r25	 ; 
	brne .L28	 ; ,
	ld r24,Y	 ;  MEM[(const BYTE *)buf_4(D)], MEM[(const BYTE *)buf_4(D)]
	ldd r25,Y+1	 ;  MEM[(const BYTE *)buf_4(D)], MEM[(const BYTE *)buf_4(D)]
	cpi r24,85	 ;  MEM[(const BYTE *)buf_4(D)],
	sbci r25,-86	 ;  MEM[(const BYTE *)buf_4(D)],
	brne .L29	 ; ,
	ldi r18,lo8(54)	 ; ,
	ldi r19,0	 ; 
	movw r22,r14	 ; , sect
	movw r20,r12	 ; , sect
	movw r24,r28	 ; , buf
	call disk_readp	 ; 
	or r24,r25	 ; 
	brne .L26	 ; ,
	ld r24,Y	 ;  MEM[(const BYTE *)buf_4(D)], MEM[(const BYTE *)buf_4(D)]
	ldd r25,Y+1	 ;  MEM[(const BYTE *)buf_4(D)], MEM[(const BYTE *)buf_4(D)]
	cpi r24,70	 ;  MEM[(const BYTE *)buf_4(D)],
	sbci r25,65	 ;  MEM[(const BYTE *)buf_4(D)],
	breq .L30	 ; ,
.L26:
	ldi r16,lo8(2)	 ; ,
	ldi r17,0	 ; 
	ldi r18,lo8(82)	 ; ,
	ldi r19,0	 ; 
	movw r22,r14	 ; , sect
	movw r20,r12	 ; , sect
	movw r24,r28	 ; , buf
	call disk_readp	 ; 
	or r24,r25	 ; 
	brne .L31	 ; ,
	ldi r24,lo8(1)	 ;  D.2409,
	ld r18,Y	 ;  MEM[(const BYTE *)buf_4(D)], MEM[(const BYTE *)buf_4(D)]
	ldd r19,Y+1	 ;  MEM[(const BYTE *)buf_4(D)], MEM[(const BYTE *)buf_4(D)]
	cpi r18,70	 ;  MEM[(const BYTE *)buf_4(D)],
	sbci r19,65	 ;  MEM[(const BYTE *)buf_4(D)],
	brne .L25	 ; ,
	rjmp .L30	 ; 
.L28:
	ldi r24,lo8(3)	 ;  D.2409,
	rjmp .L25	 ; 
.L29:
	ldi r24,lo8(2)	 ;  D.2409,
	rjmp .L25	 ; 
.L30:
	ldi r24,0	 ;  D.2409
	rjmp .L25	 ; 
.L31:
	ldi r24,lo8(1)	 ;  D.2409,
.L25:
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
	.size	check_fs, .-check_fs
	.section	.text.dir_find.part.3,"ax",@progbits
	.type	dir_find.part.3, @function
dir_find.part.3:
	push r8	 ; 
	push r9	 ; 
	push r10	 ; 
	push r11	 ; 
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
/* stack size = 12 */
.L__stack_usage = 12
	movw r28,r24	 ;  dj, dj
	movw r14,r22	 ;  dir, dir
	movw r12,r22	 ;  D.2447, dir
	ldi r24,11	 ; ,
	add r12,r24	 ;  D.2447,
	adc r13,__zero_reg__	 ;  D.2447
.L43:
	ld r18,Y	 ;  dj_1(D)->index, dj_1(D)->index
	ldd r19,Y+1	 ;  dj_1(D)->index, dj_1(D)->index
	andi r18,15	 ;  D.2438,
	clr r19	 ;  D.2438
	ldi r31,5	 ; ,
	1:
	lsl r18	 ;  D.2438
	rol r19	 ;  D.2438
	dec r31	 ; 
	brne 1b
	ldd r20,Y+12	 ;  dj_1(D)->sect, dj_1(D)->sect
	ldd r21,Y+13	 ;  dj_1(D)->sect, dj_1(D)->sect
	ldd r22,Y+14	 ;  dj_1(D)->sect, dj_1(D)->sect
	ldd r23,Y+15	 ;  dj_1(D)->sect, dj_1(D)->sect
	ldi r16,lo8(32)	 ; ,
	ldi r17,0	 ; 
	movw r24,r14	 ; , dir
	call disk_readp	 ; 
	movw r18,r24	 ;  D.2440,
	ldi r24,lo8(1)	 ;  D.2441,
	ldi r25,0	 ;  D.2441
	cp r18,__zero_reg__	 ;  D.2440
	cpc r19,__zero_reg__	 ;  D.2440
	brne .L33	 ; ,
	ldi r24,0	 ;  D.2441
.L33:
	or r18,r19	 ;  D.2440
	breq .+2	 ; 
	rjmp .L55	 ; 
	movw r30,r14	 ; , dir
	ld r18,Z	 ;  *dir_6(D), *dir_6(D)
	tst r18	 ;  *dir_6(D)
	brne .+2	 ; 
	rjmp .L37	 ; 
	ldd r18,Z+11	 ;  MEM[(BYTE *)dir_6(D) + 11B], MEM[(BYTE *)dir_6(D) + 11B]
	sbrc r18,3	 ;  MEM[(BYTE *)dir_6(D) + 11B],
	rjmp .L35	 ; 
	ldd r26,Y+2	 ;  ivtmp.60, dj_1(D)->fn
	ldd r27,Y+3	 ;  ivtmp.60, dj_1(D)->fn
.L36:
	cp r12,r30	 ;  D.2447, ivtmp.58
	cpc r13,r31	 ;  D.2447, ivtmp.58
	brne .+2	 ; 
	rjmp .L55	 ; 
	ld r19,Z+	 ;  D.2445, MEM[base: _14, offset: 0B]
	ld r18,X+	 ;  D.2445, MEM[base: _54, offset: 0B]
	cp r19,r18	 ;  D.2445, D.2445
	breq .L36	 ; ,
.L35:
	ld r16,Y	 ;  dj_1(D)->index, dj_1(D)->index
	ldd r17,Y+1	 ;  dj_1(D)->index, dj_1(D)->index
	subi r16,-1	 ;  i,
	sbci r17,-1	 ;  i,
	brne .+2	 ; 
	rjmp .L37	 ; 
	ldd r24,Y+12	 ;  D.2439, dj_1(D)->sect
	ldd r25,Y+13	 ;  D.2439, dj_1(D)->sect
	ldd r26,Y+14	 ;  D.2439, dj_1(D)->sect
	ldd r27,Y+15	 ;  D.2439, dj_1(D)->sect
	sbiw r24,0	 ;  D.2439,
	cpc r26,__zero_reg__	 ;  D.2439
	cpc r27,__zero_reg__	 ;  D.2439
	brne .+2	 ; 
	rjmp .L37	 ; 
	movw r18,r16	 ;  D.2438, i
	andi r18,15	 ;  D.2438,
	clr r19	 ;  D.2438
	or r18,r19	 ;  D.2438
	breq .+2	 ; 
	rjmp .L39	 ; 
	lds r10,FatFs	 ;  fs, FatFs
	lds r11,FatFs+1	 ;  fs, FatFs
	adiw r24,1	 ;  D.2439,
	adc r26,__zero_reg__	 ;  D.2439
	adc r27,__zero_reg__	 ;  D.2439
	std Y+12,r24	 ;  dj_1(D)->sect, D.2439
	std Y+13,r25	 ;  dj_1(D)->sect, D.2439
	std Y+14,r26	 ;  dj_1(D)->sect, D.2439
	std Y+15,r27	 ;  dj_1(D)->sect, D.2439
	ldd r22,Y+8	 ;  D.2439, dj_1(D)->clust
	ldd r23,Y+9	 ;  D.2439, dj_1(D)->clust
	ldd r24,Y+10	 ;  D.2439, dj_1(D)->clust
	ldd r25,Y+11	 ;  D.2439, dj_1(D)->clust
	movw r30,r10	 ; , fs
	cp r22,__zero_reg__	 ;  D.2439
	cpc r23,__zero_reg__	 ;  D.2439
	cpc r24,__zero_reg__	 ;  D.2439
	cpc r25,__zero_reg__	 ;  D.2439
	brne .L40	 ; ,
	ldd r24,Z+4	 ;  fs_35->n_rootdir, fs_35->n_rootdir
	ldd r25,Z+5	 ;  fs_35->n_rootdir, fs_35->n_rootdir
	cp r16,r24	 ;  i, fs_35->n_rootdir
	cpc r17,r25	 ;  i, fs_35->n_rootdir
	brsh .L37	 ; ,
	rjmp .L39	 ; 
.L40:
	ldd r18,Z+2	 ;  fs_35->csize, fs_35->csize
	ldi r19,0	 ;  D.2446
	movw r20,r18	 ;  D.2446, D.2446
	subi r20,1	 ;  D.2446,
	sbc r21,__zero_reg__	 ;  D.2446
	movw r18,r16	 ;  D.2438, i
	ldi r30,4	 ; ,
	1:
	lsr r19	 ;  D.2438
	ror r18	 ;  D.2438
	dec r30	 ; 
	brne 1b
	and r18,r20	 ;  D.2438, D.2446
	and r19,r21	 ;  D.2438, D.2446
	or r18,r19	 ;  D.2438
	brne .L39	 ; ,
	call get_fat	 ; 
	cpi r22,2	 ;  clst,
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	brlo .L47	 ; ,
	movw r30,r10	 ; , fs
	ldd r8,Z+6	 ;  fs_35->n_fatent, fs_35->n_fatent
	ldd r9,Z+7	 ;  fs_35->n_fatent, fs_35->n_fatent
	ldd r10,Z+8	 ;  fs_35->n_fatent, fs_35->n_fatent
	ldd r11,Z+9	 ;  fs_35->n_fatent, fs_35->n_fatent
	cp r22,r8	 ;  clst, fs_35->n_fatent
	cpc r23,r9	 ;  clst, fs_35->n_fatent
	cpc r24,r10	 ;  clst, fs_35->n_fatent
	cpc r25,r11	 ;  clst, fs_35->n_fatent
	brsh .L37	 ; ,
	std Y+8,r22	 ;  dj_1(D)->clust, clst
	std Y+9,r23	 ;  dj_1(D)->clust, clst
	std Y+10,r24	 ;  dj_1(D)->clust, clst
	std Y+11,r25	 ;  dj_1(D)->clust, clst
	call clust2sect	 ; 
	std Y+12,r22	 ;  dj_1(D)->sect, D.2439
	std Y+13,r23	 ;  dj_1(D)->sect, D.2439
	std Y+14,r24	 ;  dj_1(D)->sect, D.2439
	std Y+15,r25	 ;  dj_1(D)->sect, D.2439
.L39:
	std Y+1,r17	 ;  dj_1(D)->index, i
	st Y,r16	 ;  dj_1(D)->index, i
	rjmp .L43	 ; 
.L37:
	ldi r24,lo8(3)	 ;  D.2444,
	rjmp .L56	 ; 
.L47:
	ldi r24,lo8(1)	 ;  D.2444,
.L56:
	ldi r25,0	 ;  D.2444
.L55:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	pop r11	 ; 
	pop r10	 ; 
	pop r9	 ; 
	pop r8	 ; 
	ret
	.size	dir_find.part.3, .-dir_find.part.3
	.section	.text.pf_mount,"ax",@progbits
.global	pf_mount
	.type	pf_mount, @function
pf_mount:
	push r4	 ; 
	push r5	 ; 
	push r6	 ; 
	push r7	 ; 
	push r9	 ; 
	push r10	 ; 
	push r11	 ; 
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,44	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 44 */
/* stack size = 59 */
.L__stack_usage = 59
	movw r10,r24	 ;  fs, fs
	sts FatFs+1,__zero_reg__	 ;  FatFs,
	sts FatFs,__zero_reg__	 ;  FatFs,
	call disk_initialize	 ; 
	sbrc r24,0	 ; ,
	rjmp .L73	 ; 
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call check_fs	 ; 
	cpi r24,lo8(1)	 ;  fmt,
	brne .L74	 ; ,
	ldi r16,lo8(16)	 ; ,
	ldi r17,0	 ; 
	ldi r18,lo8(-66)	 ; ,
	ldi r19,lo8(1)	 ; ,
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call disk_readp	 ; 
	or r24,r25	 ; 
	breq .L60	 ; ,
.L62:
	ldi r24,lo8(1)	 ;  D.2451,
	ldi r25,0	 ;  D.2451
	rjmp .L78	 ; 
.L60:
	ldd r24,Y+5	 ;  buf, buf
	cpse r24,__zero_reg__	 ;  buf,
	rjmp .L61	 ; 
.L63:
	ldi r24,lo8(6)	 ;  D.2451,
	ldi r25,0	 ;  D.2451
	rjmp .L78	 ; 
.L61:
	movw r24,r28	 ; ,
	adiw r24,9	 ; ,
	call ld_dword	 ; 
	movw r12,r22	 ;  bsect,
	movw r14,r24	 ;  bsect,
	movw r20,r22	 ; , bsect
	movw r22,r24	 ; , bsect
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call check_fs	 ; 
	rjmp .L59	 ; 
.L74:
	mov r12,__zero_reg__	 ;  bsect
	mov r13,__zero_reg__	 ;  bsect
	movw r14,r12	 ;  bsect
.L59:
	cpi r24,lo8(3)	 ;  fmt,
	breq .L62	 ; ,
	cpse r24,__zero_reg__	 ;  fmt,
	rjmp .L63	 ; 
	ldi r16,lo8(36)	 ; ,
	ldi r17,0	 ; 
	ldi r18,lo8(13)	 ; ,
	ldi r19,0	 ; 
	movw r22,r14	 ; , bsect
	movw r20,r12	 ; , bsect
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call disk_readp	 ; 
	or r24,r25	 ; 
	brne .L62	 ; ,
	ldd r18,Y+10	 ;  rv, MEM[(const BYTE *)&buf + 9B]
	ldd r19,Y+11	 ;  rv, MEM[(const BYTE *)&buf + 9B]
	cp r18,__zero_reg__	 ;  rv
	cpc r19,__zero_reg__	 ;  rv
	breq .L64	 ; ,
	ldi r20,0	 ;  fsize
	ldi r21,0	 ;  fsize
	rjmp .L65	 ; 
.L64:
	movw r24,r28	 ; ,
	adiw r24,24	 ; ,
	call ld_dword	 ; 
	movw r18,r22	 ;  fsize,
	movw r20,r24	 ;  fsize,
.L65:
	ldd r26,Y+4	 ;  buf, buf
	ldi r27,0	 ; 
	call __muluhisi3
	std Y+37,r22	 ;  %sfp,
	std Y+38,r23	 ;  %sfp,
	std Y+39,r24	 ;  %sfp,
	std Y+40,r25	 ;  %sfp,
	ldd r4,Y+2	 ;  MEM[(const BYTE *)&buf + 1B], MEM[(const BYTE *)&buf + 1B]
	ldd r5,Y+3	 ;  MEM[(const BYTE *)&buf + 1B], MEM[(const BYTE *)&buf + 1B]
	mov r6,__zero_reg__	 ;  D.2454
	mov r7,__zero_reg__	 ;  D.2454
	add r12,r4	 ;  D.2454, D.2454
	adc r13,r5	 ;  D.2454, D.2454
	adc r14,r6	 ;  D.2454, D.2454
	adc r15,r7	 ;  D.2454, D.2454
	movw r26,r10	 ; , fs
	adiw r26,10	 ;  fs_37(D)->fatbase
	st X+,r12	 ;  D.2454
	st X+,r13	 ;  D.2454
	st X+,r14	 ;  D.2454
	st X,r15	 ;  D.2454
	sbiw r26,10+3	 ;  fs_37(D)->fatbase
	ldd r9,Y+1	 ;  D.2452, buf
	adiw r26,2	 ;  fs_37(D)->csize
	st X,r9	 ;  D.2452
	sbiw r26,2	 ;  fs_37(D)->csize
	ldd r16,Y+5	 ;  rv, MEM[(const BYTE *)&buf + 4B]
	ldd r17,Y+6	 ;  rv, MEM[(const BYTE *)&buf + 4B]
	adiw r26,4+1	 ;  fs_37(D)->n_rootdir
	st X,r17	 ;  rv
	st -X,r16	 ;  rv
	sbiw r26,4	 ;  fs_37(D)->n_rootdir
	ldd r22,Y+7	 ;  rv, MEM[(const BYTE *)&buf + 6B]
	ldd r23,Y+8	 ;  rv, MEM[(const BYTE *)&buf + 6B]
	cp r22,__zero_reg__	 ;  rv
	cpc r23,__zero_reg__	 ;  rv
	breq .L66	 ; ,
	ldi r24,0	 ;  tsect
	ldi r25,0	 ;  tsect
	rjmp .L67	 ; 
.L66:
	movw r24,r28	 ; ,
	adiw r24,20	 ; ,
	call ld_dword	 ; 
.L67:
	ldi r18,4	 ; ,
	1:
	lsr r17	 ;  D.2455
	ror r16	 ;  D.2455
	dec r18	 ; 
	brne 1b
	movw r18,r16	 ; , D.2455
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	std Y+41,r18	 ;  %sfp,
	std Y+42,r19	 ;  %sfp,
	std Y+43,r20	 ;  %sfp,
	std Y+44,r21	 ;  %sfp,
	movw r26,r24	 ;  D.2454, tsect
	movw r24,r22	 ;  D.2454, tsect
	sub r24,r4	 ;  D.2454, D.2454
	sbc r25,r5	 ;  D.2454, D.2454
	sbc r26,r6	 ;  D.2454, D.2454
	sbc r27,r7	 ;  D.2454, D.2454
	ldd r18,Y+37	 ; , %sfp
	ldd r19,Y+38	 ; , %sfp
	ldd r20,Y+39	 ; , %sfp
	ldd r21,Y+40	 ; , %sfp
	sub r24,r18	 ;  D.2454,
	sbc r25,r19	 ;  D.2454,
	sbc r26,r20	 ;  D.2454,
	sbc r27,r21	 ;  D.2454,
	movw r22,r24	 ;  D.2454, D.2454
	movw r24,r26	 ;  D.2454, D.2454
	ldd r18,Y+41	 ; , %sfp
	ldd r19,Y+42	 ; , %sfp
	ldd r20,Y+43	 ; , %sfp
	ldd r21,Y+44	 ; , %sfp
	sub r22,r18	 ;  D.2454,
	sbc r23,r19	 ;  D.2454,
	sbc r24,r20	 ;  D.2454,
	sbc r25,r21	 ;  D.2454,
	mov r18,r9	 ;  D.2454, D.2452
	ldi r19,0	 ;  D.2454
	ldi r20,0	 ;  D.2454
	ldi r21,0	 ;  D.2454
	call __udivmodsi4
	movw r26,r20	 ;  mclst, tmp90
	movw r24,r18	 ;  mclst, tmp90
	adiw r24,2	 ;  mclst,
	adc r26,__zero_reg__	 ;  mclst
	adc r27,__zero_reg__	 ;  mclst
	movw r30,r10	 ; , fs
	std Z+6,r24	 ;  fs_37(D)->n_fatent, mclst
	std Z+7,r25	 ;  fs_37(D)->n_fatent, mclst
	std Z+8,r26	 ;  fs_37(D)->n_fatent, mclst
	std Z+9,r27	 ;  fs_37(D)->n_fatent, mclst
	movw r22,r20	 ;  D.2454, tmp90
	movw r20,r18	 ;  D.2454, tmp90
	subi r20,-10	 ;  D.2454,
	sbci r21,15	 ;  D.2454,
	sbc r22,__zero_reg__	 ;  D.2454
	sbc r23,__zero_reg__	 ;  D.2454
	cpi r20,-1	 ;  D.2454,
	sbci r21,-17	 ;  D.2454,
	cpc r22,__zero_reg__	 ;  D.2454
	cpc r23,__zero_reg__	 ;  D.2454
	brlo .L68	 ; ,
	rjmp .L81	 ; 
.L73:
	ldi r24,lo8(2)	 ;  D.2451,
	ldi r25,0	 ;  D.2451
	rjmp .L78	 ; 
.L81:
	cpi r24,-9	 ;  mclst,
	sbci r25,-1	 ;  mclst,
	cpc r26,__zero_reg__	 ;  mclst
	cpc r27,__zero_reg__	 ;  mclst
	brsh .+2	 ; 
	rjmp .L63	 ; 
.L71:
	ldi r24,lo8(3)	 ;  tmp96,
	movw r30,r10	 ; , fs
	st Z,r24	 ;  fs_37(D)->fs_type, tmp96
	movw r24,r28	 ; ,
	adiw r24,32	 ; ,
	call ld_dword	 ; 
	movw r26,r10	 ; , fs
	adiw r26,14	 ;  fs_37(D)->dirbase
	st X+,r22	 ;  D.2454
	st X+,r23	 ;  D.2454
	st X+,r24	 ;  D.2454
	st X,r25	 ;  D.2454
	sbiw r26,14+3	 ;  fs_37(D)->dirbase
.L70:
	ldd r18,Y+41	 ; , %sfp
	ldd r19,Y+42	 ; , %sfp
	ldd r20,Y+43	 ; , %sfp
	ldd r21,Y+44	 ; , %sfp
	add r12,r18	 ;  D.2454,
	adc r13,r19	 ;  D.2454,
	adc r14,r20	 ;  D.2454,
	adc r15,r21	 ;  D.2454,
	ldd r24,Y+37	 ; , %sfp
	ldd r25,Y+38	 ; , %sfp
	ldd r26,Y+39	 ; , %sfp
	ldd r27,Y+40	 ; , %sfp
	add r12,r24	 ;  D.2454,
	adc r13,r25	 ;  D.2454,
	adc r14,r26	 ;  D.2454,
	adc r15,r27	 ;  D.2454,
	movw r26,r10	 ; , fs
	adiw r26,18	 ;  fs_37(D)->database
	st X+,r12	 ;  D.2454
	st X+,r13	 ;  D.2454
	st X+,r14	 ;  D.2454
	st X,r15	 ;  D.2454
	sbiw r26,18+3	 ;  fs_37(D)->database
	adiw r26,1	 ;  fs_37(D)->flag
	st X,__zero_reg__	 ; 
	sts FatFs+1,r11	 ;  FatFs, fs
	sts FatFs,r10	 ;  FatFs, fs
	ldi r24,0	 ;  D.2451
	ldi r25,0	 ;  D.2451
	rjmp .L78	 ; 
.L68:
	cpi r24,-9	 ;  mclst,
	sbci r25,-1	 ;  mclst,
	cpc r26,__zero_reg__	 ;  mclst
	cpc r27,__zero_reg__	 ;  mclst
	brsh .L71	 ; ,
	ldi r24,lo8(2)	 ;  tmp98,
	movw r30,r10	 ; , fs
	st Z,r24	 ;  fs_37(D)->fs_type, tmp98
	ldd r24,Y+37	 ;  D.2454, %sfp
	ldd r25,Y+38	 ;  D.2454, %sfp
	ldd r26,Y+39	 ;  D.2454, %sfp
	ldd r27,Y+40	 ;  D.2454, %sfp
	add r24,r12	 ;  D.2454, D.2454
	adc r25,r13	 ;  D.2454, D.2454
	adc r26,r14	 ;  D.2454, D.2454
	adc r27,r15	 ;  D.2454, D.2454
	std Z+14,r24	 ;  fs_37(D)->dirbase, D.2454
	std Z+15,r25	 ;  fs_37(D)->dirbase, D.2454
	std Z+16,r26	 ;  fs_37(D)->dirbase, D.2454
	std Z+17,r27	 ;  fs_37(D)->dirbase, D.2454
	rjmp .L70	 ; 
.L78:
/* epilogue start */
	adiw r28,44	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	pop r11	 ; 
	pop r10	 ; 
	pop r9	 ; 
	pop r7	 ; 
	pop r6	 ; 
	pop r5	 ; 
	pop r4	 ; 
	ret
	.size	pf_mount, .-pf_mount
	.section	.text.pf_open,"ax",@progbits
.global	pf_open
	.type	pf_open, @function
pf_open:
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,60	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 60 */
/* stack size = 67 */
.L__stack_usage = 67
	lds r14,FatFs	 ;  fs, FatFs
	lds r15,FatFs+1	 ;  fs, FatFs
	cp r14,__zero_reg__	 ;  fs
	cpc r15,__zero_reg__	 ;  fs
	brne .+2	 ; 
	rjmp .L98	 ; 
	movw r30,r14	 ; , fs
	std Z+1,__zero_reg__	 ;  fs_4->flag,
	movw r18,r28	 ;  tmp88,
	subi r18,-49	 ;  tmp88,
	sbci r19,-1	 ; ,
	std Y+36,r19	 ;  dj.fn, tmp88
	std Y+35,r18	 ;  dj.fn, tmp88
	movw r18,r24	 ; ,
.L84:
	movw r16,r18	 ;  path, ivtmp.92
	movw r30,r18	 ; , path
	ld r24,Z	 ;  D.2517, MEM[base: path_99, offset: 0B]
	subi r18,-1	 ;  ivtmp.92,
	sbci r19,-1	 ;  ivtmp.92,
	cpi r24,lo8(32)	 ;  D.2517,
	breq .L84	 ; ,
	cpi r24,lo8(47)	 ;  D.2517,
	brne .L85	 ; ,
	movw r16,r18	 ;  path, ivtmp.92
.L85:
	std Y+37,__zero_reg__	 ;  dj.sclust,
	std Y+38,__zero_reg__	 ;  dj.sclust,
	std Y+39,__zero_reg__	 ;  dj.sclust,
	std Y+40,__zero_reg__	 ;  dj.sclust,
	movw r30,r16	 ; , path
	ld r24,Z	 ;  *path_93, *path_93
	cpi r24,lo8(32)	 ;  *path_93,
	brlo .L86	 ; ,
	ldi r19,lo8(32)	 ; ,
	mov r13,r19	 ;  tmp119,
	rjmp .L87	 ; 
.L86:
	movw r24,r28	 ; ,
	adiw r24,33	 ; ,
	call dir_rewind	 ; 
	std Y+1,__zero_reg__	 ;  MEM[(BYTE *)&dir],
	sbiw r24,0	 ;  res,
	breq .+2	 ; 
	rjmp .L96	 ; 
	rjmp .L88	 ; 
.L114:
	ldi r24,0	 ;  i
	ldi r25,0	 ;  i
	ldi r18,lo8(8)	 ;  ni,
.L91:
	ldi r19,lo8(1)	 ;  i,
	add r19,r25	 ;  i, i
	movw r26,r16	 ;  tmp93, path
	add r26,r25	 ;  tmp93, i
	adc r27,__zero_reg__	 ;  tmp93
	ld r25,X	 ;  c, *_36
	cpi r25,lo8(33)	 ;  c,
	brlo .+2	 ; 
	rjmp .L113	 ; 
.L92:
	add r16,r19	 ;  path, i
	adc r17,__zero_reg__	 ;  path
	ldi r24,lo8(1)	 ;  D.2522,
	cpi r25,lo8(33)	 ;  c,
	brlo .L95	 ; ,
	ldi r24,0	 ;  D.2522
.L95:
	std Z+11,r24	 ;  MEM[(BYTE *)dst_23 + 11B], D.2522
	movw r24,r28	 ; ,
	adiw r24,33	 ; ,
	call dir_rewind	 ; 
	sbiw r24,0	 ;  res,
	breq .+2	 ; 
	rjmp .L96	 ; 
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	movw r24,r28	 ; ,
	adiw r24,33	 ; ,
	call dir_find.part.3	 ; 
	sbiw r24,0	 ;  res,
	breq .+2	 ; 
	rjmp .L96	 ; 
	ldd r30,Y+35	 ;  dj.fn, dj.fn
	ldd r31,Y+36	 ;  dj.fn, dj.fn
	ldd r24,Z+11	 ;  MEM[(BYTE *)_26 + 11B], MEM[(BYTE *)_26 + 11B]
	cpse r24,__zero_reg__	 ;  MEM[(BYTE *)_26 + 11B],
	rjmp .L88	 ; 
	ldd r24,Y+12	 ;  MEM[(BYTE *)&dir + 11B], MEM[(BYTE *)&dir + 11B]
	sbrs r24,4	 ;  MEM[(BYTE *)&dir + 11B],
	rjmp .L99	 ; 
	lds r30,FatFs	 ;  FatFs, FatFs
	lds r31,FatFs+1	 ;  FatFs, FatFs
	ld r24,Z	 ;  fs_59->fs_type, fs_59->fs_type
	cpi r24,lo8(3)	 ;  fs_59->fs_type,
	brne .L100	 ; ,
	ldd r24,Y+21	 ;  MEM[(const BYTE *)&dir + 20B], MEM[(const BYTE *)&dir + 20B]
	ldd r25,Y+22	 ;  MEM[(const BYTE *)&dir + 20B], MEM[(const BYTE *)&dir + 20B]
	ldi r26,0	 ;  clst
	ldi r27,0	 ;  clst
	movw r26,r24	 ;  clst, clst
	clr r25	 ;  clst
	clr r24	 ;  clst
.L97:
	ldd r20,Y+27	 ;  MEM[(const BYTE *)&dir + 26B], MEM[(const BYTE *)&dir + 26B]
	ldd r21,Y+28	 ;  MEM[(const BYTE *)&dir + 26B], MEM[(const BYTE *)&dir + 26B]
	ldi r22,0	 ;  D.2525
	ldi r23,0	 ;  D.2525
	or r24,r20	 ;  clst, D.2525
	or r25,r21	 ;  clst, D.2525
	or r26,r22	 ;  clst, D.2525
	or r27,r23	 ;  clst, D.2525
	std Y+37,r24	 ;  dj.sclust, clst
	std Y+38,r25	 ;  dj.sclust, clst
	std Y+39,r26	 ;  dj.sclust, clst
	std Y+40,r27	 ;  dj.sclust, clst
.L87:
	ldd r30,Y+35	 ;  dst, MEM[(BYTE * *)&dj + 2B]
	ldd r31,Y+36	 ;  dst, MEM[(BYTE * *)&dj + 2B]
	movw r26,r30	 ;  ivtmp.84, dst
	movw r24,r30	 ;  D.2524, dst
	adiw r24,11	 ;  D.2524,
.L89:
	cp r26,r24	 ;  ivtmp.84, D.2524
	cpc r27,r25	 ;  ivtmp.84, D.2524
	brne .+2	 ; 
	rjmp .L114	 ; 
	st X+,r13	 ;  MEM[base: _61, offset: 0B], tmp119
	rjmp .L89	 ; 
.L113:
	cpi r25,lo8(47)	 ;  c,
	brne .+2	 ; 
	rjmp .L92	 ; 
	cpi r25,lo8(46)	 ;  c,
	breq .L93	 ; ,
	cp r24,r18	 ;  i, ni
	brlo .+2	 ; 
	rjmp .L92	 ; 
	movw r26,r30	 ;  tmp95, dst
	add r26,r24	 ;  tmp95, i
	adc r27,__zero_reg__	 ;  tmp95
	st X,r25	 ;  *_43, c
	subi r24,lo8(-(1))	 ;  i,
.L94:
	mov r25,r19	 ;  i, i
	rjmp .L91	 ; 
.L100:
	ldi r24,0	 ;  clst
	ldi r25,0	 ;  clst
	movw r26,r24	 ;  clst
	rjmp .L97	 ; 
.L88:
	ldd r24,Y+1	 ;  MEM[(BYTE *)&dir], MEM[(BYTE *)&dir]
	tst r24	 ;  MEM[(BYTE *)&dir]
	breq .L102	 ; ,
	ldd r24,Y+12	 ;  MEM[(BYTE *)&dir + 11B], MEM[(BYTE *)&dir + 11B]
	sbrc r24,4	 ;  MEM[(BYTE *)&dir + 11B],
	rjmp .L102	 ; 
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	movw r24,r14	 ; , fs
	call open_file_entry.part.1	 ; 
	rjmp .L96	 ; 
.L98:
	ldi r18,lo8(5)	 ;  D.2516,
	rjmp .L112	 ; 
.L102:
	ldi r18,lo8(3)	 ;  D.2516,
.L112:
	ldi r25,0	 ;  D.2516
	rjmp .L111	 ; 
.L99:
	ldi r24,lo8(3)	 ;  res,
	ldi r25,0	 ;  res
.L96:
	mov r18,r24	 ;  D.2516, res
	rjmp .L111	 ; 
.L93:
	cpi r18,lo8(8)	 ;  ni,
	breq .+2	 ; 
	rjmp .L92	 ; 
	ldi r24,lo8(8)	 ;  i,
	ldi r18,lo8(11)	 ;  ni,
	rjmp .L94	 ; 
.L111:
	mov r24,r18	 ; , D.2516
/* epilogue start */
	adiw r28,60	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	ret
	.size	pf_open, .-pf_open
	.section	.text.pf_open_root_sfn,"ax",@progbits
.global	pf_open_root_sfn
	.type	pf_open_root_sfn, @function
pf_open_root_sfn:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,48	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 48 */
/* stack size = 52 */
.L__stack_usage = 52
	lds r16,FatFs	 ;  fs, FatFs
	lds r17,FatFs+1	 ;  fs, FatFs
	cp r16,__zero_reg__	 ;  fs
	cpc r17,__zero_reg__	 ;  fs
	breq .L117	 ; ,
	movw r30,r16	 ; , fs
	std Z+1,__zero_reg__	 ;  fs_4->flag,
	std Y+37,__zero_reg__	 ;  dj.sclust,
	std Y+38,__zero_reg__	 ;  dj.sclust,
	std Y+39,__zero_reg__	 ;  dj.sclust,
	std Y+40,__zero_reg__	 ;  dj.sclust,
	std Y+36,r25	 ;  dj.fn, name
	std Y+35,r24	 ;  dj.fn, name
	movw r24,r28	 ; ,
	adiw r24,33	 ; ,
	call dir_rewind	 ; 
	sbiw r24,0	 ;  res,
	brne .L116	 ; ,
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	movw r24,r28	 ; ,
	adiw r24,33	 ; ,
	call dir_find.part.3	 ; 
	sbiw r24,0	 ;  D.2535,
	brne .L116	 ; ,
	ldd r24,Y+1	 ;  MEM[(BYTE *)&dir], MEM[(BYTE *)&dir]
	tst r24	 ;  MEM[(BYTE *)&dir]
	breq .L120	 ; ,
	ldd r24,Y+12	 ;  MEM[(BYTE *)&dir + 11B], MEM[(BYTE *)&dir + 11B]
	sbrc r24,4	 ;  MEM[(BYTE *)&dir + 11B],
	rjmp .L120	 ; 
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	movw r24,r16	 ; , fs
	call open_file_entry.part.1	 ; 
	rjmp .L116	 ; 
.L117:
	ldi r24,lo8(5)	 ;  D.2535,
	ldi r25,0	 ;  D.2535
	rjmp .L116	 ; 
.L120:
	ldi r24,lo8(3)	 ;  D.2535,
	ldi r25,0	 ;  D.2535
.L116:
/* epilogue start */
	adiw r28,48	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	pf_open_root_sfn, .-pf_open_root_sfn
	.section	.text.pf_read,"ax",@progbits
.global	pf_read
	.type	pf_read, @function
pf_read:
	push r6	 ; 
	push r7	 ; 
	push r8	 ; 
	push r9	 ; 
	push r10	 ; 
	push r11	 ; 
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
/* stack size = 14 */
.L__stack_usage = 14
	movw r10,r24	 ;  buff, buff
	movw r14,r22	 ;  btr, btr
	movw r8,r20	 ;  br, br
	lds r28,FatFs	 ;  fs, FatFs
	lds r29,FatFs+1	 ;  fs, FatFs
	movw r30,r20	 ; , br
	std Z+1,__zero_reg__	 ;  *br_15(D),
	st Z,__zero_reg__	 ;  *br_15(D),
	sbiw r28,0	 ;  fs,
	brne .+2	 ; 
	rjmp .L135	 ; 
	ldd r24,Y+1	 ;  fs_14->flag, fs_14->flag
	sbrs r24,0	 ;  fs_14->flag,
	rjmp .L136	 ; 
	ldd r24,Y+26	 ;  fs_14->fsize, fs_14->fsize
	ldd r25,Y+27	 ;  fs_14->fsize, fs_14->fsize
	ldd r26,Y+28	 ;  fs_14->fsize, fs_14->fsize
	ldd r27,Y+29	 ;  fs_14->fsize, fs_14->fsize
	ldd r20,Y+22	 ;  fs_14->fptr, fs_14->fptr
	ldd r21,Y+23	 ;  fs_14->fptr, fs_14->fptr
	ldd r22,Y+24	 ;  fs_14->fptr, fs_14->fptr
	ldd r23,Y+25	 ;  fs_14->fptr, fs_14->fptr
	sub r24,r20	 ;  remain, fs_14->fptr
	sbc r25,r21	 ;  remain, fs_14->fptr
	sbc r26,r22	 ;  remain, fs_14->fptr
	sbc r27,r23	 ;  remain, fs_14->fptr
	movw r20,r14	 ;  D.2541, btr
	ldi r22,0	 ;  D.2541
	ldi r23,0	 ;  D.2541
	cp r24,r20	 ;  remain, D.2541
	cpc r25,r21	 ;  remain, D.2541
	cpc r26,r22	 ;  remain, D.2541
	cpc r27,r23	 ;  remain, D.2541
	brsh .L123	 ; ,
	movw r14,r24	 ;  btr, remain
.L123:
	mov r6,__zero_reg__	 ;  tmp101
	ldi r19,lo8(2)	 ; ,
	mov r7,r19	 ; ,
.L124:
	cp r14,__zero_reg__	 ;  btr
	cpc r15,__zero_reg__	 ;  btr
	brne .+2	 ; 
	rjmp .L141	 ; 
	ldd r24,Y+22	 ;  D.2541, fs_14->fptr
	ldd r25,Y+23	 ;  D.2541, fs_14->fptr
	ldd r26,Y+24	 ;  D.2541, fs_14->fptr
	ldd r27,Y+25	 ;  D.2541, fs_14->fptr
	movw r20,r24	 ;  D.2541, D.2541
	movw r22,r26	 ;  D.2541, D.2541
	andi r21,1	 ;  D.2541,
	clr r22	 ;  D.2541
	clr r23	 ;  D.2541
	or r20,r21	 ;  D.2541
	or r20,r22	 ;  D.2541
	or r20,r23	 ;  D.2541
	brne .L125	 ; ,
	ldd r13,Y+2	 ;  fs_14->csize, fs_14->csize
	dec r13	 ;  D.2540
	movw r20,r24	 ;  D.2541, D.2541
	movw r22,r26	 ;  D.2541, D.2541
	ldi r18,9	 ; ,
	1:
	lsr r23	 ;  D.2541
	ror r22	 ;  D.2541
	ror r21	 ;  D.2541
	ror r20	 ;  D.2541
	dec r18	 ; 
	brne 1b
	and r13,r20	 ;  cs, D.2541
	brne .L126	 ; ,
	or r24,r25	 ;  D.2541
	or r24,r26	 ;  D.2541
	or r24,r27	 ;  D.2541
	brne .L127	 ; ,
	ldd r22,Y+30	 ;  clst, fs_14->org_clust
	ldd r23,Y+31	 ;  clst, fs_14->org_clust
	ldd r24,Y+32	 ;  clst, fs_14->org_clust
	ldd r25,Y+33	 ;  clst, fs_14->org_clust
	rjmp .L128	 ; 
.L127:
	ldd r22,Y+34	 ;  fs_14->curr_clust, fs_14->curr_clust
	ldd r23,Y+35	 ;  fs_14->curr_clust, fs_14->curr_clust
	ldd r24,Y+36	 ;  fs_14->curr_clust, fs_14->curr_clust
	ldd r25,Y+37	 ;  fs_14->curr_clust, fs_14->curr_clust
	call get_fat	 ; 
.L128:
	cpi r22,2	 ;  clst,
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	brlo .L140	 ; ,
	std Y+34,r22	 ;  fs_14->curr_clust, clst
	std Y+35,r23	 ;  fs_14->curr_clust, clst
	std Y+36,r24	 ;  fs_14->curr_clust, clst
	std Y+37,r25	 ;  fs_14->curr_clust, clst
.L126:
	ldd r22,Y+34	 ;  fs_14->curr_clust, fs_14->curr_clust
	ldd r23,Y+35	 ;  fs_14->curr_clust, fs_14->curr_clust
	ldd r24,Y+36	 ;  fs_14->curr_clust, fs_14->curr_clust
	ldd r25,Y+37	 ;  fs_14->curr_clust, fs_14->curr_clust
	call clust2sect	 ; 
	cp r22,__zero_reg__	 ;  sect
	cpc r23,__zero_reg__	 ;  sect
	cpc r24,__zero_reg__	 ;  sect
	cpc r25,__zero_reg__	 ;  sect
	breq .L140	 ; ,
	movw r26,r24	 ;  D.2541, sect
	movw r24,r22	 ;  D.2541, sect
	add r24,r13	 ;  D.2541, cs
	adc r25,__zero_reg__	 ;  D.2541
	adc r26,__zero_reg__	 ;  D.2541
	adc r27,__zero_reg__	 ;  D.2541
	std Y+38,r24	 ;  fs_14->dsect, D.2541
	std Y+39,r25	 ;  fs_14->dsect, D.2541
	std Y+40,r26	 ;  fs_14->dsect, D.2541
	std Y+41,r27	 ;  fs_14->dsect, D.2541
.L125:
	ldd r18,Y+22	 ;  fs_14->fptr, fs_14->fptr
	ldd r19,Y+23	 ;  fs_14->fptr, fs_14->fptr
	andi r19,1	 ;  D.2542,
	movw r24,r6	 ;  btr, tmp101
	sub r24,r18	 ;  btr, D.2542
	sbc r25,r19	 ;  btr, D.2542
	movw r12,r14	 ;  btr, btr
	cp r24,r14	 ;  btr, btr
	cpc r25,r15	 ;  btr, btr
	brsh .L131	 ; ,
	movw r12,r24	 ;  btr, btr
.L131:
	ldd r20,Y+38	 ;  fs_14->dsect, fs_14->dsect
	ldd r21,Y+39	 ;  fs_14->dsect, fs_14->dsect
	ldd r22,Y+40	 ;  fs_14->dsect, fs_14->dsect
	ldd r23,Y+41	 ;  fs_14->dsect, fs_14->dsect
	movw r16,r12	 ; , btr
	movw r24,r10	 ; , buff
	call disk_readp	 ; 
	or r24,r25	 ; 
	breq .L132	 ; ,
.L140:
	std Y+1,__zero_reg__	 ;  fs_14->flag,
	ldi r24,lo8(1)	 ;  D.2539,
	ldi r25,0	 ;  D.2539
	rjmp .L122	 ; 
.L132:
	ldd r24,Y+22	 ;  fs_14->fptr, fs_14->fptr
	ldd r25,Y+23	 ;  fs_14->fptr, fs_14->fptr
	ldd r26,Y+24	 ;  fs_14->fptr, fs_14->fptr
	ldd r27,Y+25	 ;  fs_14->fptr, fs_14->fptr
	add r24,r12	 ;  D.2541, btr
	adc r25,r13	 ;  D.2541, btr
	adc r26,__zero_reg__	 ;  D.2541
	adc r27,__zero_reg__	 ;  D.2541
	std Y+22,r24	 ;  fs_14->fptr, D.2541
	std Y+23,r25	 ;  fs_14->fptr, D.2541
	std Y+24,r26	 ;  fs_14->fptr, D.2541
	std Y+25,r27	 ;  fs_14->fptr, D.2541
	sub r14,r12	 ;  btr, btr
	sbc r15,r13	 ;  btr, btr
	movw r30,r8	 ; , br
	ld r24,Z	 ;  *br_15(D), *br_15(D)
	ldd r25,Z+1	 ;  *br_15(D), *br_15(D)
	add r24,r12	 ;  D.2542, btr
	adc r25,r13	 ;  D.2542, btr
	std Z+1,r25	 ;  *br_15(D), D.2542
	st Z,r24	 ;  *br_15(D), D.2542
	cp r10,__zero_reg__	 ;  buff
	cpc r11,__zero_reg__	 ;  buff
	brne .+2	 ; 
	rjmp .L124	 ; 
	add r10,r12	 ;  buff, btr
	adc r11,r13	 ;  buff, btr
	rjmp .L124	 ; 
.L141:
	ldi r24,0	 ;  D.2539
	ldi r25,0	 ;  D.2539
	rjmp .L122	 ; 
.L135:
	ldi r24,lo8(5)	 ;  D.2539,
	ldi r25,0	 ;  D.2539
	rjmp .L122	 ; 
.L136:
	ldi r24,lo8(4)	 ;  D.2539,
	ldi r25,0	 ;  D.2539
.L122:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	pop r11	 ; 
	pop r10	 ; 
	pop r9	 ; 
	pop r8	 ; 
	pop r7	 ; 
	pop r6	 ; 
	ret
	.size	pf_read, .-pf_read
	.section	.text.pf_lseek,"ax",@progbits
.global	pf_lseek
	.type	pf_lseek, @function
pf_lseek:
	push r8	 ; 
	push r9	 ; 
	push r10	 ; 
	push r11	 ; 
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
/* stack size = 12 */
.L__stack_usage = 12
	lds r28,FatFs	 ;  fs, FatFs
	lds r29,FatFs+1	 ;  fs, FatFs
	sbiw r28,0	 ;  fs,
	brne .+2	 ; 
	rjmp .L152	 ; 
	ldd r18,Y+1	 ;  fs_9->flag, fs_9->flag
	sbrs r18,0	 ;  fs_9->flag,
	rjmp .L153	 ; 
	ldd r12,Y+26	 ;  ofs, fs_9->fsize
	ldd r13,Y+27	 ;  ofs, fs_9->fsize
	ldd r14,Y+28	 ;  ofs, fs_9->fsize
	ldd r15,Y+29	 ;  ofs, fs_9->fsize
	cp r22,r12	 ;  ofs, ofs
	cpc r23,r13	 ;  ofs, ofs
	cpc r24,r14	 ;  ofs, ofs
	cpc r25,r15	 ;  ofs, ofs
	brsh .L144	 ; ,
	movw r12,r22	 ;  ofs, ofs
	movw r14,r24	 ;  ofs, ofs
.L144:
	ldd r24,Y+22	 ;  ifptr, fs_9->fptr
	ldd r25,Y+23	 ;  ifptr, fs_9->fptr
	ldd r26,Y+24	 ;  ifptr, fs_9->fptr
	ldd r27,Y+25	 ;  ifptr, fs_9->fptr
	std Y+22,__zero_reg__	 ;  fs_9->fptr,
	std Y+23,__zero_reg__	 ;  fs_9->fptr,
	std Y+24,__zero_reg__	 ;  fs_9->fptr,
	std Y+25,__zero_reg__	 ;  fs_9->fptr,
	cp r12,__zero_reg__	 ;  ofs
	cpc r13,__zero_reg__	 ;  ofs
	cpc r14,__zero_reg__	 ;  ofs
	cpc r15,__zero_reg__	 ;  ofs
	brne .+2	 ; 
	rjmp .L154	 ; 
	ldd r8,Y+2	 ;  fs_9->csize, fs_9->csize
	mov r9,__zero_reg__	 ;  D.2556
	mov r10,__zero_reg__	 ;  D.2556
	mov r11,__zero_reg__	 ;  D.2556
	ldi r21,9	 ; ,
	1:
	lsl r8	 ;  bcs
	rol r9	 ;  bcs
	rol r10	 ;  bcs
	rol r11	 ;  bcs
	dec r21	 ; 
	brne 1b
	sbiw r24,0	 ;  ifptr,
	cpc r26,__zero_reg__	 ;  ifptr
	cpc r27,__zero_reg__	 ;  ifptr
	breq .L145	 ; ,
	sbiw r24,1	 ;  D.2556,
	sbc r26,__zero_reg__	 ;  D.2556
	sbc r27,__zero_reg__	 ;  D.2556
	clr r20	 ;  D.2556
	clr r21	 ;  D.2556
	movw r22,r20	 ;  D.2556
	sub r20,r8	 ;  D.2556, bcs
	sbc r21,r9	 ;  D.2556, bcs
	sbc r22,r10	 ;  D.2556, bcs
	sbc r23,r11	 ;  D.2556, bcs
	and r24,r20	 ;  current_base, D.2556
	and r25,r21	 ;  current_base, D.2556
	and r26,r22	 ;  current_base, D.2556
	and r27,r23	 ;  current_base, D.2556
	cp r24,r12	 ;  current_base, ofs
	cpc r25,r13	 ;  current_base, ofs
	cpc r26,r14	 ;  current_base, ofs
	cpc r27,r15	 ;  current_base, ofs
	brsh .L145	 ; ,
	std Y+22,r24	 ;  fs_9->fptr, current_base
	std Y+23,r25	 ;  fs_9->fptr, current_base
	std Y+24,r26	 ;  fs_9->fptr, current_base
	std Y+25,r27	 ;  fs_9->fptr, current_base
	sub r12,r24	 ;  ofs, current_base
	sbc r13,r25	 ;  ofs, current_base
	sbc r14,r26	 ;  ofs, current_base
	sbc r15,r27	 ;  ofs, current_base
	ldd r22,Y+34	 ;  clst, fs_9->curr_clust
	ldd r23,Y+35	 ;  clst, fs_9->curr_clust
	ldd r24,Y+36	 ;  clst, fs_9->curr_clust
	ldd r25,Y+37	 ;  clst, fs_9->curr_clust
	rjmp .L147	 ; 
.L145:
	ldd r22,Y+30	 ;  clst, fs_9->org_clust
	ldd r23,Y+31	 ;  clst, fs_9->org_clust
	ldd r24,Y+32	 ;  clst, fs_9->org_clust
	ldd r25,Y+33	 ;  clst, fs_9->org_clust
	std Y+34,r22	 ;  fs_9->curr_clust, clst
	std Y+35,r23	 ;  fs_9->curr_clust, clst
	std Y+36,r24	 ;  fs_9->curr_clust, clst
	std Y+37,r25	 ;  fs_9->curr_clust, clst
	rjmp .L147	 ; 
.L150:
	call get_fat	 ; 
	cpi r22,2	 ;  clst,
	cpc r23,__zero_reg__	 ;  clst
	cpc r24,__zero_reg__	 ;  clst
	cpc r25,__zero_reg__	 ;  clst
	brlo .L158	 ; ,
	ldd r16,Y+6	 ;  fs_9->n_fatent, fs_9->n_fatent
	ldd r17,Y+7	 ;  fs_9->n_fatent, fs_9->n_fatent
	ldd r18,Y+8	 ;  fs_9->n_fatent, fs_9->n_fatent
	ldd r19,Y+9	 ;  fs_9->n_fatent, fs_9->n_fatent
	cp r22,r16	 ;  clst, fs_9->n_fatent
	cpc r23,r17	 ;  clst, fs_9->n_fatent
	cpc r24,r18	 ;  clst, fs_9->n_fatent
	cpc r25,r19	 ;  clst, fs_9->n_fatent
	brsh .L158	 ; ,
	std Y+34,r22	 ;  fs_9->curr_clust, clst
	std Y+35,r23	 ;  fs_9->curr_clust, clst
	std Y+36,r24	 ;  fs_9->curr_clust, clst
	std Y+37,r25	 ;  fs_9->curr_clust, clst
	ldd r16,Y+22	 ;  fs_9->fptr, fs_9->fptr
	ldd r17,Y+23	 ;  fs_9->fptr, fs_9->fptr
	ldd r18,Y+24	 ;  fs_9->fptr, fs_9->fptr
	ldd r19,Y+25	 ;  fs_9->fptr, fs_9->fptr
	add r16,r8	 ;  D.2556, bcs
	adc r17,r9	 ;  D.2556, bcs
	adc r18,r10	 ;  D.2556, bcs
	adc r19,r11	 ;  D.2556, bcs
	std Y+22,r16	 ;  fs_9->fptr, D.2556
	std Y+23,r17	 ;  fs_9->fptr, D.2556
	std Y+24,r18	 ;  fs_9->fptr, D.2556
	std Y+25,r19	 ;  fs_9->fptr, D.2556
	sub r12,r8	 ;  ofs, bcs
	sbc r13,r9	 ;  ofs, bcs
	sbc r14,r10	 ;  ofs, bcs
	sbc r15,r11	 ;  ofs, bcs
.L147:
	cp r8,r12	 ;  bcs, ofs
	cpc r9,r13	 ;  bcs, ofs
	cpc r10,r14	 ;  bcs, ofs
	cpc r11,r15	 ;  bcs, ofs
	brlo .L150	 ; ,
	ldd r16,Y+22	 ;  fs_9->fptr, fs_9->fptr
	ldd r17,Y+23	 ;  fs_9->fptr, fs_9->fptr
	ldd r18,Y+24	 ;  fs_9->fptr, fs_9->fptr
	ldd r19,Y+25	 ;  fs_9->fptr, fs_9->fptr
	add r12,r16	 ;  D.2556, fs_9->fptr
	adc r13,r17	 ;  D.2556, fs_9->fptr
	adc r14,r18	 ;  D.2556, fs_9->fptr
	adc r15,r19	 ;  D.2556, fs_9->fptr
	std Y+22,r12	 ;  fs_9->fptr, D.2556
	std Y+23,r13	 ;  fs_9->fptr, D.2556
	std Y+24,r14	 ;  fs_9->fptr, D.2556
	std Y+25,r15	 ;  fs_9->fptr, D.2556
	call clust2sect	 ; 
	cp r22,__zero_reg__	 ;  sect
	cpc r23,__zero_reg__	 ;  sect
	cpc r24,__zero_reg__	 ;  sect
	cpc r25,__zero_reg__	 ;  sect
	brne .L151	 ; ,
.L158:
	std Y+1,__zero_reg__	 ;  fs_9->flag,
	ldi r24,lo8(1)	 ;  D.2554,
	ldi r25,0	 ;  D.2554
	rjmp .L143	 ; 
.L151:
	ldd r18,Y+2	 ;  fs_9->csize, fs_9->csize
	ldi r19,0	 ;  D.2557
	subi r18,1	 ;  D.2557,
	sbc r19,__zero_reg__	 ;  D.2557
	movw r16,r18	 ;  D.2556, D.2557
	lsl r19	 ; 
	sbc r18,r18	 ; 
	sbc r19,r19	 ; 
	ldi r20,9	 ; ,
	1:
	lsr r15	 ;  D.2556
	ror r14	 ;  D.2556
	ror r13	 ;  D.2556
	ror r12	 ;  D.2556
	dec r20	 ; 
	brne 1b
	and r16,r12	 ;  D.2556, D.2556
	and r17,r13	 ;  D.2556, D.2556
	and r18,r14	 ;  D.2556, D.2556
	and r19,r15	 ;  D.2556, D.2556
	movw r26,r24	 ;  D.2556, sect
	movw r24,r22	 ;  D.2556, sect
	add r24,r16	 ;  D.2556, D.2556
	adc r25,r17	 ;  D.2556, D.2556
	adc r26,r18	 ;  D.2556, D.2556
	adc r27,r19	 ;  D.2556, D.2556
	std Y+38,r24	 ;  fs_9->dsect, D.2556
	std Y+39,r25	 ;  fs_9->dsect, D.2556
	std Y+40,r26	 ;  fs_9->dsect, D.2556
	std Y+41,r27	 ;  fs_9->dsect, D.2556
	rjmp .L154	 ; 
.L152:
	ldi r24,lo8(5)	 ;  D.2554,
	ldi r25,0	 ;  D.2554
	rjmp .L143	 ; 
.L153:
	ldi r24,lo8(4)	 ;  D.2554,
	ldi r25,0	 ;  D.2554
	rjmp .L143	 ; 
.L154:
	ldi r24,0	 ;  D.2554
	ldi r25,0	 ;  D.2554
.L143:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	pop r11	 ; 
	pop r10	 ; 
	pop r9	 ; 
	pop r8	 ; 
	ret
	.size	pf_lseek, .-pf_lseek
	.section	.bss.FatFs,"aw",@nobits
	.type	FatFs, @object
	.size	FatFs, 2
FatFs:
	.zero	2
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
