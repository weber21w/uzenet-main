/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from link.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"link.c"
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
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../link.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/link.S
 ;  -g0 -Os -Wall -Wextra -std=gnu99 -fsigned-char -ffunction-sections
 ;  -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion
 ;  -fno-strict-aliasing -fno-common -fno-move-loop-invariants
 ;  -fno-tree-loop-optimize -fira-algorithm=priority -fno-tree-dce
 ;  -fira-algorithm=CB -fno-tree-ter -fno-inline -fverbose-asm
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
 ;  -fif-conversion -fif-conversion2 -findirect-inlining -finline-atomics
 ;  -finline-functions -finline-functions-called-once
 ;  -finline-small-functions -fipa-cp -fipa-cp-alignment -fipa-icf
 ;  -fipa-icf-functions -fipa-icf-variables -fipa-profile -fipa-pure-const
 ;  -fipa-ra -fipa-reference -fipa-sra -fira-hoist-pressure
 ;  -fira-share-save-slots -fira-share-spill-slots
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
 ;  -ftree-dominator-opts -ftree-dse -ftree-forwprop -ftree-fre
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-parallelize-loops= -ftree-phiprop -ftree-pre -ftree-pta
 ;  -ftree-reassoc -ftree-scev-cprop -ftree-sink -ftree-slsr -ftree-sra
 ;  -ftree-tail-merge -ftree-vrp -funit-at-a-time -fverbose-asm
 ;  -fzero-initialized-in-bss -mcall-prologues -mstrict-X

/* #APP */
	.global gauntlet_link_cable
.set gauntlet_link_cable,0
/* #NOAPP */
	.section	.progmem.data.state_magic,"a",@progbits
	.type	state_magic, @object
	.size	state_magic, 5
state_magic:
	.string	"GND3"
	.section	.bss.serial,"aw",@nobits
	.type	serial, @object
	.size	serial, 42
serial:
	.zero	42
/* #APP */
	.global serial
/* #NOAPP */
.global	link_state
	.section	.bss.link_state,"aw",@nobits
	.type	link_state, @object
	.size	link_state, 1
link_state:
	.zero	1
.global	link_error
	.section	.bss.link_error,"aw",@nobits
	.type	link_error, @object
	.size	link_error, 1
link_error:
	.zero	1
.global	link_frame
	.section	.bss.link_frame,"aw",@nobits
	.type	link_frame, @object
	.size	link_frame, 2
link_frame:
	.zero	2
.global	link_retries
	.section	.bss.link_retries,"aw",@nobits
	.type	link_retries, @object
	.size	link_retries, 2
link_retries:
	.zero	2
.global	local_input
	.section	.bss.local_input,"aw",@nobits
	.type	local_input, @object
	.size	local_input, 6
local_input:
	.zero	6
.global	input_latched
	.section	.bss.input_latched,"aw",@nobits
	.type	input_latched, @object
	.size	input_latched, 1
input_latched:
	.zero	1
	.section	.text.Now,"ax",@progbits
	.type	Now, @function
Now:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call GetVsyncCounter	 ; 
	ldi r18,lo8(17)	 ;  tmp45,
	movw r20,r24	 ; ,
	mul r18,r20	 ;  tmp45,
	movw r24,r0	 ; 
	mul r18,r21	 ;  tmp45,
	add r25,r0	 ; 
	clr __zero_reg__
	ret
	.size	Now, .-Now
	.section	.text.Idle,"ax",@progbits
	.type	Idle, @function
Idle:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,serial+39	 ;  D.3205, serial.pending
	lds r24,serial+40	 ;  D.3205, serial.length
	or r25,r24	 ;  D.3205, D.3205
	ldi r24,lo8(1)	 ;  D.3206,
	breq .L3	 ; ,
	ldi r24,0	 ;  D.3206
.L3:
	ret
	.size	Idle, .-Idle
	.section	.text.Fail,"ax",@progbits
	.type	Fail, @function
Fail:
    /* Online selection never silently degrades into offline play. Query the
     * coprocessor UM_STATUS_TEXT helper while UM_READY is still live, then
     * abort UART and show either the diagnostic text or ERR LINK fallback. */
    sts link_error,r24
    sts s240_enabled,r1
    clr r26
    clr r27
    ldi r30,lo8(gs(1f))
    ldi r31,hi8(gs(1f))
    jmp __prologue_saves__+24
1:  ldi r28,lo8(serial)
    ldi r29,hi8(serial)
    clr r16
    ldd r24,Y+34
    cpi r24,6
    brne .Lfail_stop_near
    ldd r24,Y+39
    ldd r25,Y+40
    or r24,r25
    brne .Lfail_stop_near
    call Now
    movw r14,r24
.Lfail_req:
    ldi r24,43
    std Y+2,r24
    ldi r24,28
    std Y+3,r24
    ldi r24,2
    std Y+4,r24
    std Y+5,r1
    std Y+6,r16
    movw r24,r28
    movw r22,r28
    ldi r20,4
    call um_request
    tst r24
    brne .Lfail_wait
.Lfail_stop_near:
    rjmp .Lfail_stop
.Lfail_wait:
    call Now
    movw r22,r24
    sub r24,r14
    sbc r25,r15
    cpi r25,2
    brsh .Lfail_stop
    rcall LinkPollByte
    ldd r25,Y+34
    cpi r25,7
    breq .Lfail_stop
    tst r24
    breq .Lfail_wait
    mov r17,r24
    cpi r17,8
    brlo .Lfail_stop
    ld r24,Y
    cpi r24,0xb1
    brne .Lfail_stop
    ldd r24,Y+2
    sbrs r24,7
    rjmp .Lfail_stop
    ldd r24,Y+6
    cp r24,r16
    brne .Lfail_stop
    ldd r25,Y+5
    cpi r25,28
    brlo 1f
    ldi r25,28
1:  subi r17,7
    ldi r26,lo8(s240_hud_map+1)
    ldi r27,hi8(s240_hud_map+1)
    add r26,r16
    adc r27,r1
    movw r30,r28
    adiw r30,7
2:  cp r16,r25
    brsh .Lfail_stop
    ld r24,Z+
    st X+,r24
    inc r16
    dec r17
    brne 2b
    cp r16,r25
    brsh .Lfail_stop
    rjmp .Lfail_req
.Lfail_stop:
    sts s240_hud_map,r16
    movw r24,r28
    call um_abort
    call GnUartStop
    ldi r24,14
    sts s240_workspace+1117,r24
    ldi r24,4
    sts link_state,r24
    ldi r24,10
    tst r16
    breq 3f
    ldi r24,255
3:  call GameError
    in r28,__SP_L__
    in r29,__SP_H__
    ldi r30,6
    jmp __epilogue_restores__+24
	.size	Fail, .-Fail
.global	LinkPollByte
	.type	LinkPollByte, @function
/* Shared UART service step: Y=&serial, r22:r23=now. Returns um_byte() length. */
LinkPollByte:
    push r22
    push r23
    movw r24,r28
    call GnUartFlow
    pop r23
    pop r22
    movw r24,r28
    ldi r20,8
    call um_poll
    ldd r24,Y+40
    tst r24
    brne 1f
    call GnUartRead
    sbrc r25,7
    rjmp 1f
    mov r22,r24
    movw r24,r28
    jmp um_byte
1:  clr r24
    ret
	.size	LinkPollByte, .-LinkPollByte
	.section	.text.Baud,"ax",@progbits
	.type	Baud, @function
Baud:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	jmp GnUartInit	 ; 
	.size	Baud, .-Baud
	.section	.text.Pump,"ax",@progbits
	.type	Pump, @function
Pump:
    lds r24,s240_workspace+1117
    cpi r24,1
    brne 1f
    jmp Bootstrap
1:  tst r24
    breq .Lpump_empty
    cpi r24,14
    brne 2f
.Lpump_empty:
    ret
2:  clr r26
    clr r27
    ldi r30,lo8(pm(.Lpump_body))
    ldi r31,hi8(pm(.Lpump_body))
    jmp __prologue_saves__+24
.Lpump_body:
    ldi r28,lo8(serial)
    ldi r29,hi8(serial)
    call Now
    movw r16,r24
    ldi r24,lo8(300)
    ldi r25,hi8(300)
    movw r14,r24
.Lpump_loop:
    lds r18,s240_workspace+1118
    tst r18
    breq 3f
    movw r24,r28
    clr r22
    call um_flow
    movw r24,r28
    movw r22,r16
    ldi r20,8
    call um_poll
    rjmp .Lpump_complete
3:  movw r22,r16
    call LinkPollByte
    tst r24
    breq .Lpump_next
    sts s240_workspace+1118,r24
    sts s240_workspace+1885,r16
    sts s240_workspace+1886,r17
.Lpump_complete:
    ldd r24,Y+40
    tst r24
    breq .Lpump_flow
.Lpump_next:
    ldi r24,1
    sub r14,r24
    sbc r15,r1
    brne .Lpump_loop
    lds r24,s240_workspace+1118
    tst r24
    breq .Lpump_fault
.Lpump_flow:
    movw r24,r28
    clr r22
    call um_flow
.Lpump_fault:
    ldd r24,Y+34
    cpi r24,7
    breq .Lpump_fail_one
    ldd r24,Y+39
    tst r24
    breq .Lpump_age
    ldd r24,Y+40
    tst r24
    brne .Lpump_age
    ldd r24,Y+32
    ldd r25,Y+33
    movw r18,r16
    sub r18,r24
    sbc r19,r25
    cpi r18,250
    cpc r19,r1
    brlo .Lpump_age
    std Y+39,r1
    ldd r24,Y+38
    dec r24
    std Y+38,r24
    std Y+27,r1
    std Y+26,r1
    lds r24,s240_workspace+1535
    call SendOperation
.Lpump_age:
    lds r24,s240_workspace+1885
    lds r25,s240_workspace+1886
    sub r16,r24
    sbc r17,r25
    cpi r16,lo8(30001)
    sbci r17,hi8(30001)
    brlo .Lpump_exit
    ldi r24,2
    rjmp .Lpump_fail
.Lpump_fail_one:
    ldi r24,1
.Lpump_fail:
    call Fail
.Lpump_exit:
    in r28,__SP_L__
    in r29,__SP_H__
    ldi r30,lo8(6)
    jmp __epilogue_restores__+24
	.size	Pump, .-Pump
	.section	.text.Blank,"ax",@progbits
	.type	Blank, @function
Blank:
    sts s240_enabled,r1
    ldi r24,36
    clr r22
    call SetRenderingParameters
    sts s240_busy,r1
    /* Only field change matters. An atomic byte poll needs no saved frame. */
    lds r24,vsync_counter
1:  lds r18,vsync_counter
    cp r24,r18
    breq 1b
    ret
	.size	Blank, .-Blank
	.section	.text.JoinStreamRead,"ax",@progbits
	.type	JoinStreamRead, @function
JoinStreamRead:
    tst r20
    breq .LJoinStreamRead_empty
    rcall .LJoinStreamAddr
    call SpiReadSmall
    sts s240_busy,r1
.LJoinStreamRead_empty:
    ret
.LJoinStreamAddr:
    mov r18,r20
    movw r20,r22
    subi r24,lo8(-47104)
    sbci r25,hi8(-47104)
    ldi r19,1
    sts s240_busy,r19
    sbci r19,0
    movw r22,r24
    mov r24,r19
    ret
	.size	JoinStreamRead, .-JoinStreamRead
	.section	.text.JoinStreamWrite,"ax",@progbits
	.type	JoinStreamWrite, @function
JoinStreamWrite:
    tst r20
    breq .LJoinStreamWrite_empty
    call .LJoinStreamAddr
    call SpiWriteSmall
    sts s240_busy,r1
.LJoinStreamWrite_empty:
    ret
	.size	JoinStreamWrite, .-JoinStreamWrite
	.section	.text.JoinBaseline,"ax",@progbits
	.type	JoinBaseline, @function
JoinBaseline:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	call LinkBaseline	 ; 
	tst r24	 ;  D.3232
	breq .L63	 ; ,
	ldi r28,0	 ;  block
.L67:
	ldi r24,lo8(-128)	 ; ,
	mul r28,r24	 ;  block,
	movw r16,r0	 ;  offset
	clr __zero_reg__
	cpi r28,lo8(-19)	 ;  block,
	brsh .L64	 ; ,
	cpi r28,lo8(60)	 ;  block,
	brlo .L68	 ; ,
	cpi r28,lo8(93)	 ;  block,
	brlo .L69	 ; ,
	ldi r24,lo8(-128)	 ;  D.3233,
	ldi r25,lo8(81)	 ;  D.3233,
	rjmp .L65	 ; 
.L68:
	ldi r24,lo8(32)	 ;  D.3233,
	ldi r25,lo8(80)	 ;  D.3233,
	rjmp .L65	 ; 
.L69:
	ldi r24,lo8(64)	 ;  D.3233,
	ldi r25,lo8(80)	 ;  D.3233,
.L65:
	ldi r20,lo8(-128)	 ; ,
	ldi r22,lo8(s240_workspace+41)	 ; ,
	ldi r23,hi8(s240_workspace+41)	 ; ,
	add r24,r16	 ; , offset
	adc r25,r17	 ; , offset
	call SpiReadSmall0	 ; 
	rjmp .L66	 ; 
.L64:
	ldi r24,lo8(-128)	 ;  tmp52,
	ldi r26,lo8(s240_workspace+41)	 ;  tmp51,
	ldi r27,hi8(s240_workspace+41)	 ; ,
	0:
	st X+,__zero_reg__	 ; 
	dec r24	 ;  tmp52
	brne 0b
.L66:
	ldi r20,lo8(-128)	 ; ,
	ldi r22,lo8(s240_workspace+41)	 ; ,
	ldi r23,hi8(s240_workspace+41)	 ; ,
	movw r24,r16	 ; , offset
	subi r25,-64	 ; ,
	call SpiWriteSmall0	 ; 
	subi r28,lo8(-(1))	 ;  block,
	cpi r28,lo8(-16)	 ;  240 blocks (30720B)
	brne .L67	 ; ,
	ldi r24,lo8(1)	 ;  D.3232,
.L63:
/* epilogue start */
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	JoinBaseline, .-JoinBaseline
/* #APP */
	.global JoinStreamRead,JoinStreamWrite
/* #NOAPP */
	.section	.text.JoinBegin,"ax",@progbits
	.type	JoinBegin, @function
JoinBegin:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(2)	 ;  tmp42,
	sts link_state,r24	 ;  link_state, tmp42
	sts s240_workspace+1629+1,__zero_reg__	 ;  MEM[(u16 *)&s240_workspace + 1629B],
	sts s240_workspace+1629,__zero_reg__	 ;  MEM[(u16 *)&s240_workspace + 1629B],
	sts input_latched,__zero_reg__	 ;  input_latched,
	sts s240_workspace+1279,r24	 ;  s240_workspace, tmp42
	ldi r24,lo8(1)	 ;  tmp50,
	sts s240_workspace+1374,r24	 ;  s240_workspace, tmp50
	call ApuSilence	 ; 
	sts SpeechEnabled,__zero_reg__	 ;  SpeechEnabled,
	ldi r24,lo8(18)	 ;  tmp53,
	sts s240_workspace+1117,r24	 ;  s240_workspace, tmp53
	ret
	.size	JoinBegin, .-JoinBegin
	.section	.text.JoinRead,"ax",@progbits
	.type	JoinRead, @function
JoinRead:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	lds r24,s240_workspace+1629	 ;  D.3240, MEM[(u16 *)&s240_workspace + 1629B]
	lds r25,s240_workspace+1629+1	 ;  D.3240, MEM[(u16 *)&s240_workspace + 1629B]
	sbiw r24,0	 ;  D.3240,
	breq 1f
	rjmp .L75	 ; ,
1:	ldi r20,lo8(4)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(state_magic)	 ; ,
	ldi r23,hi8(state_magic)	 ; ,
	ldi r24,lo8(serial+3)	 ; ,
	ldi r25,hi8(serial+3)	 ; ,
	call memcmp_P	 ; 
	or r24,r25	 ; 
	breq .L76	 ; ,
.L78:
	ldi r24,0	 ;  D.3239
	rjmp .L77	 ; 
.L76:
	ldi r30,lo8(serial)	 ;  &serial
	ldi r31,hi8(serial)	 ; 
	ldd r28,Z+7	 ;  D.3242, MEM[(u8 *)&serial + 7B]
	cpi r28,lo8(101)	 ;  D.3242,
	brsh .L78	 ; ,
	ldd r24,Z+10	 ;  D.3240, MEM[(u8 *)&serial + 10B]
	ldd r25,Z+11	 ;  D.3240, MEM[(u8 *)&serial + 11B]
	ldd r18,Z+12	 ;  D.3240, MEM[(u8 *)&serial + 12B]
	ldd r19,Z+13	 ;  D.3240, MEM[(u8 *)&serial + 13B]
	ldi r26,lo8(local_input+2)	 ;  &local_input[1]
	ldi r27,hi8(local_input+2)	 ; 
	st X+,r18	 ;  local_input[1]
	st X+,r19	 ; 
	st X+,r24	 ;  local_input[2]
	st X,r25	 ; 
	movw r18,r24	 ;  D.3240, D.3240
	subi r18,32	 ;  D.3240,
	sbc r19,__zero_reg__	 ;  D.3240
	cpi r18,lo8(32641)	 ;  NET_STATE_MAX(32672) - 32 + 1
	ldi r25,hi8(32641)
	cpc r19,r25	 ;  D.3240,
	brsh .L78	 ; ,
	andi r24,15	 ;  D.3240,
	brne .L78	 ; ,
	/* Extract gn_new_mask from GND3 header byte 11 (serial+14) into SEATS high nibble. */
	ldd r24,Z+14
	andi r24,14
	swap r24
	lds r25,s240_workspace+1791
	andi r25,15
	or r24,r25
	sts s240_workspace+1791,r24
	ldd r16,Z+8	 ;  crc, MEM[(u8 *)&serial + 8B]
	ldd r17,Z+9	 ;  crc, MEM[(u8 *)&serial + 9B]
	call Blank	 ; 
	movw r22,r16	 ; , crc
	mov r24,r28	 ; , D.3242
	call LinkLoadLevel	 ; 
	tst r24	 ; 
	breq .L78	 ; ,
	call JoinBaseline	 ; 
	tst r24	 ; 
	breq .L78	 ; ,
	call LinkJoinScreen	 ; 
	rjmp .L85	 ; 
.L75:
	ldi r20,lo8(16)	 ; ,
	ldi r22,lo8(serial+3)	 ; ,
	ldi r23,hi8(serial+3)	 ; ,
	call JoinStreamWrite	 ; 
.L85:
	ldi r24,lo8(1)	 ;  D.3239,
.L77:
/* epilogue start */
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	JoinRead, .-JoinRead
	.section	.text.JoinWrite,"ax",@progbits
	.type	JoinWrite, @function
JoinWrite:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,lo8(16)	 ; ,
	ldi r22,lo8(serial+5)	 ; ,
	ldi r23,hi8(serial+5)	 ; ,
	lds r24,s240_workspace+1629	 ; , MEM[(u16 *)&s240_workspace + 1629B]
	lds r25,s240_workspace+1629+1	 ; , MEM[(u16 *)&s240_workspace + 1629B]
	jmp JoinStreamRead	 ; 
	.size	JoinWrite, .-JoinWrite
	.section	.text.JoinAdvance,"ax",@progbits
	.type	JoinAdvance, @function
JoinAdvance:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r18,s240_workspace+1629	 ;  D.3248, MEM[(u16 *)&s240_workspace + 1629B]
	lds r19,s240_workspace+1629+1	 ;  D.3248, MEM[(u16 *)&s240_workspace + 1629B]
	subi r18,-16	 ;  D.3248,
	sbci r19,-1	 ;  D.3248,
	sts s240_workspace+1629+1,r19	 ;  MEM[(u16 *)&s240_workspace + 1629B], D.3248
	sts s240_workspace+1629,r18	 ;  MEM[(u16 *)&s240_workspace + 1629B], D.3248
	cpse r18,__zero_reg__	 ;  D.3248,
	rjmp .L88	 ; 
	lds r24,local_input+4	 ;  D.3248, local_input
	lds r25,local_input+4+1	 ;  D.3248, local_input
	ldi r22,lo8(99)	 ; ,
	ldi r23,0	 ; 
	call __udivmodhi4
	subi r22,-1	 ;  D.3248,
	sbci r23,-1	 ;  D.3248,
	movw r24,r18	 ; , D.3248
	call __udivmodhi4
	mov r24,r22	 ;  tmp71,
	call LinkJoinProgress	 ; 
.L88:
	lds r20,s240_workspace+1629	 ;  D.3248, MEM[(u16 *)&s240_workspace + 1629B]
	lds r21,s240_workspace+1629+1	 ;  D.3248, MEM[(u16 *)&s240_workspace + 1629B]
	lds r18,local_input+4	 ;  D.3248, local_input
	lds r19,local_input+4+1	 ;  D.3248, local_input
	ldi r24,lo8(1)	 ;  D.3250,
	cp r20,r18	 ;  D.3248, D.3248
	cpc r21,r19	 ;  D.3248, D.3248
	breq .L89	 ; ,
	ldi r24,0	 ;  D.3250
.L89:
	ret
	.size	JoinAdvance, .-JoinAdvance
	.section	.text.DropSample,"ax",@progbits
	.type	DropSample, @function
DropSample:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,s240_workspace+1279	 ;  D.3255, s240_workspace
	tst r24	 ;  D.3255
	breq .L91	 ; ,
	subi r24,lo8(-(-1))	 ;  D.3255,
	sts s240_workspace+1279,r24	 ;  s240_workspace, D.3255
	ret
.L91:
	lds r24,input_latched	 ;  D.3255, input_latched
	tst r24	 ;  D.3255
	breq .L90	 ; ,
	subi r24,lo8(-(-1))	 ;  D.3255,
	sts input_latched,r24	 ;  input_latched, D.3255
	ldi r30,lo8(local_input)	 ;  &local_input[0]
	ldi r31,hi8(local_input)	 ; 
	ldd r24,Z+2	 ;  local_input[1]
	ldd r25,Z+3	 ; 
	std Z+0,r24	 ;  local_input[0]
	std Z+1,r25	 ; 
	ldd r24,Z+4	 ;  local_input[2]
	ldd r25,Z+5	 ; 
	std Z+2,r24	 ;  local_input[1]
	std Z+3,r25	 ; 
.L90:
	ret
	.size	DropSample, .-DropSample
	.section	.text.LinkInit,"ax",@progbits
.global	LinkInit
	.type	LinkInit, @function
LinkInit:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call GnUartStop	 ; 
	lds r24,s240_workspace+1117
	tst r24
	breq 1f
	cbi 0xb,3	 ;  pulse PD3 low only when tearing down an online session
	sbi 0xa,3	 ; 
	call WaitFrame
	call WaitFrame
	cbi 0xa,3	 ;  release PD3 so ESP8266 reconnects in background
1:	ldi r24,lo8(53)	 ;  tmp51,
	ldi r26,lo8(serial)
	ldi r27,hi8(serial)
	0:
	st X+,__zero_reg__	 ; 
	dec r24	 ;  tmp51
	brne 0b
	sts s240_workspace+1117,__zero_reg__	 ;  s240_workspace,
	sts s240_workspace+1374,__zero_reg__	 ;  s240_workspace,
	sts s240_workspace+1118,__zero_reg__	 ;  s240_workspace,
	sts s240_workspace+1791,__zero_reg__	 ;  SEATS
	sts view_player,__zero_reg__	 ;  view_player,
	ret
	.size	LinkInit, .-LinkInit
	.section	.text.LinkResume,"ax",@progbits
.global	LinkResume
	.type	LinkResume, @function
LinkResume:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call Now	 ; 
	sts s240_workspace+1885+1,r25	 ;  MEM[(u16 *)&s240_workspace + 1885B],
	sts s240_workspace+1885,r24	 ;  MEM[(u16 *)&s240_workspace + 1885B],
	ret
	.size	LinkResume, .-LinkResume
	.section	.text.LinkMenuTick,"ax",@progbits
.global	LinkMenuTick
	.type	LinkMenuTick, @function
LinkMenuTick:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,0	 ; 
	ret
	.size	LinkMenuTick, .-LinkMenuTick
	.section	.text.LinkService,"ax",@progbits
.global	LinkService
	.type	LinkService, @function
LinkService:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,s240_workspace+1117	 ;  D.3267, s240_workspace
	cpi r24,lo8(18)	 ;  D.3267,
	breq 1f
	rjmp .L100	 ; ,
1:	ser r24	 ;  tmp55,
	sts local_input+4+1,r24	 ;  local_input, tmp55
	sts local_input+4,r24	 ;  local_input, tmp55
	lds r24,view_player	 ;  D.3267, view_player
	cpse r24,__zero_reg__	 ;  D.3267,
	rjmp .L101	 ; 
	call Blank	 ; 
	/* Host admits all newly joined seats in gn_new_mask (SEATS high nibble).
	 * Preserves loaded checkpoint heroes for seats < save_pending. */
	push r16
	push r17
	lds r17,s240_workspace+1791
	swap r17
	andi r17,14
	ldi r16,1
.Lprep_seat:
	mov r24,r16
	call GameBit
	mov r25,r24
	and r24,r17
	breq .Lprep_next
	lds r24,save_pending
	cpi r24,2
	brlo .Lprep_join
	cp r16,r24
	brsh .Lprep_join
	/* Saved checkpoint seat: mark active and clear from gn_new_mask. */
	lds r24,player_mask
	or r24,r25
	sts player_mask,r24
	/* Recompute player_count = popcount(player_mask). */
	clr r18
1:	lsr r24
	adc r18,__zero_reg__
	tst r24
	brne 1b
	sts player_count,r18
	com r25
	and r17,r25
	rjmp .Lprep_next
.Lprep_join:
	mov r24,r16
	call PlayerJoin
.Lprep_next:
	inc r16
	cpi r16,4
	brlo .Lprep_seat
	/* Store finalized gn_new_mask back into SEATS high nibble for JoinCodec header. */
	swap r17
	lds r24,s240_workspace+1791
	andi r24,15
	or r24,r17
	sts s240_workspace+1791,r24
	pop r17
	pop r16
.L102:
	call MonstersSave	 ; 
	call JoinBaseline	 ; 
	tst r24	 ; 
	breq .L104	 ; ,
	ldi r24,0	 ; 
	call JoinCodec	 ; 
	sts local_input+4+1,r25	 ;  local_input, D.3268
	sts local_input+4,r24	 ;  local_input, D.3268
	or r24,r25	 ;  D.3268
	brne .L128	 ; ,
.L104:
	ldi r24,lo8(3)	 ; ,
	jmp Fail	 ; 
.L128:
	call LinkJoinScreen	 ; 
	rjmp .L108	 ; 
.L101:
	ldi r24,0	 ; 
	call LinkJoinProgress	 ; 
.L108:
	ldi r24,lo8(9)	 ;  tmp59,
	rjmp .L129	 ; 
.L100:
	cpi r24,lo8(15)	 ;  D.3267,
	brne .L110	 ; ,
	call JoinRead	 ; 
	tst r24	 ; 
	breq .L104	 ; ,
	ldi r24,lo8(16)	 ;  tmp62,
	sts s240_workspace+1629+1,__zero_reg__	 ;  MEM[(u16 *)&s240_workspace + 1629B],
	sts s240_workspace+1629,r24	 ;  MEM[(u16 *)&s240_workspace + 1629B], tmp62
	ldi r24,lo8(10)	 ;  tmp65,
.L129:
	sts s240_workspace+1117,r24	 ;  s240_workspace, tmp65
	rjmp .L109	 ; 
.L110:
	cpi r24,lo8(16)	 ;  D.3267,
	brne .L111	 ; ,
	call Blank	 ; 
	lds r24,view_player	 ;  D.3267, view_player
	tst r24	 ;  D.3267
	breq .L112	 ; ,
	ldi r24,lo8(1)	 ; ,
	call JoinCodec	 ; 
	or r24,r25	 ; 
	breq .L104	 ; ,
	call MonstersLoad	 ; 
.L112:
	call LinkRebuildWorld	 ; 
	call RestorePairLut	 ; 
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	ldi r24,lo8(7)	 ;  tmp68,
	rjmp .L129	 ; 
.L111:
	cpi r24,lo8(17)	 ;  D.3267,
	brne .L99	 ; ,
	/* Apply exchanged hero classes (HEROES packed 2 bits/seat) to all seats in gn_new_mask. */
	push r16
	push r17
	lds r17,s240_workspace+1791
	swap r17
	andi r17,14
	ldi r16,1
.Lrest_seat:
	mov r24,r16
	call GameBit
	and r24,r17
	breq .Lrest_next
	lds r22,s240_workspace+1629
	mov r25,r16
1:	lsr r22
	lsr r22
	dec r25
	brne 1b
	andi r22,3
	mov r24,r16
	call PlayerJoinClass
.Lrest_next:
	inc r16
	cpi r16,4
	brlo .Lrest_seat
	pop r17
	pop r16
	call Blank	 ; 
	call LinkVideoRestore	 ; 
	tst r24	 ; 
	brne .+2	 ; 
	rjmp .L104	 ; 
	ldi r24,lo8(12)	 ;  tmp73,
	sts s240_workspace+1117,r24	 ;  s240_workspace, tmp73
	sts s240_workspace+1374,__zero_reg__	 ;  s240_workspace,
	ldi r24,lo8(99)	 ; ,
	call LinkJoinProgress	 ; 
.L109:
	jmp LinkResume	 ; 
.L99:
	ret
	.size	LinkService, .-LinkService
	.section	.text.NetEmulatorHints,"ax",@progbits
.global	NetEmulatorHints
	.type	NetEmulatorHints, @function
NetEmulatorHints:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* #APP */
 ;  252 "../network/online.inc" 1
	rjmp 1f
	.word 0x4355, 18504, 132, -133	 ; ,,
1:
 ;  0 "" 2
 ;  252 "../network/online.inc" 1
	rjmp 1f
	.word 0x4355, 18504, 385, -386	 ; ,,
1:
 ;  0 "" 2
/* #NOAPP */
	ret
	.size	NetEmulatorHints, .-NetEmulatorHints
/* #APP */
	.global Pump,Fail,Idle,JoinBegin,JoinRead,JoinWrite,DropSample,Now,Baud,JoinAdvance
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss

.global gn_compact_reset
.set gn_compact_reset,1
