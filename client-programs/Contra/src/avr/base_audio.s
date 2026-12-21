	.file	"apu_full.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.stabs	"./default/",100,0,2,.Ltext0
	.stabs	"./src/audio/apu_full.c",100,0,2,.Ltext0
	.text
.Ltext0:
	.stabs	"gcc2_compiled.",60,0,0,0
	.stabs	"int:t(0,1)=r(0,1);-32768;32767;",128,0,0,0
	.stabs	"char:t(0,2)=r(0,2);0;127;",128,0,0,0
	.stabs	"long int:t(0,3)=@s32;r(0,3);020000000000;017777777777;",128,0,0,0
	.stabs	"unsigned int:t(0,4)=r(0,4);0;0177777;",128,0,0,0
	.stabs	"long unsigned int:t(0,5)=@s32;r(0,5);0;037777777777;",128,0,0,0
	.stabs	"__int128:t(0,6)=@s128;r(0,6);02000000000000000000000000000000000000000000;01777777777777777777777777777777777777777777;",128,0,0,0
	.stabs	"__int128 unsigned:t(0,7)=@s128;r(0,7);0;03777777777777777777777777777777777777777777;",128,0,0,0
	.stabs	"long long int:t(0,8)=@s64;r(0,8);01000000000000000000000;00777777777777777777777;",128,0,0,0
	.stabs	"long long unsigned int:t(0,9)=@s64;r(0,9);0;01777777777777777777777;",128,0,0,0
	.stabs	"short int:t(0,10)=r(0,10);-32768;32767;",128,0,0,0
	.stabs	"short unsigned int:t(0,11)=r(0,11);0;0177777;",128,0,0,0
	.stabs	"signed char:t(0,12)=@s8;r(0,12);-128;127;",128,0,0,0
	.stabs	"unsigned char:t(0,13)=@s8;r(0,13);0;255;",128,0,0,0
	.stabs	"float:t(0,14)=r(0,1);4;0;",128,0,0,0
	.stabs	"double:t(0,15)=r(0,1);4;0;",128,0,0,0
	.stabs	"long double:t(0,16)=r(0,1);4;0;",128,0,0,0
	.stabs	"short _Fract:t(0,17)=r(0,1);1;0;",128,0,0,0
	.stabs	"_Fract:t(0,18)=r(0,1);2;0;",128,0,0,0
	.stabs	"long _Fract:t(0,19)=r(0,1);4;0;",128,0,0,0
	.stabs	"long long _Fract:t(0,20)=r(0,1);8;0;",128,0,0,0
	.stabs	"unsigned short _Fract:t(0,21)=r(0,1);1;0;",128,0,0,0
	.stabs	"unsigned _Fract:t(0,22)=r(0,1);2;0;",128,0,0,0
	.stabs	"unsigned long _Fract:t(0,23)=r(0,1);4;0;",128,0,0,0
	.stabs	"unsigned long long _Fract:t(0,24)=r(0,1);8;0;",128,0,0,0
	.stabs	"_Sat short _Fract:t(0,25)=r(0,1);1;0;",128,0,0,0
	.stabs	"_Sat _Fract:t(0,26)=r(0,1);2;0;",128,0,0,0
	.stabs	"_Sat long _Fract:t(0,27)=r(0,1);4;0;",128,0,0,0
	.stabs	"_Sat long long _Fract:t(0,28)=r(0,1);8;0;",128,0,0,0
	.stabs	"_Sat unsigned short _Fract:t(0,29)=r(0,1);1;0;",128,0,0,0
	.stabs	"_Sat unsigned _Fract:t(0,30)=r(0,1);2;0;",128,0,0,0
	.stabs	"_Sat unsigned long _Fract:t(0,31)=r(0,1);4;0;",128,0,0,0
	.stabs	"_Sat unsigned long long _Fract:t(0,32)=r(0,1);8;0;",128,0,0,0
	.stabs	"short _Accum:t(0,33)=r(0,1);2;0;",128,0,0,0
	.stabs	"_Accum:t(0,34)=r(0,1);4;0;",128,0,0,0
	.stabs	"long _Accum:t(0,35)=r(0,1);8;0;",128,0,0,0
	.stabs	"long long _Accum:t(0,36)=r(0,1);8;0;",128,0,0,0
	.stabs	"unsigned short _Accum:t(0,37)=r(0,1);2;0;",128,0,0,0
	.stabs	"unsigned _Accum:t(0,38)=r(0,1);4;0;",128,0,0,0
	.stabs	"unsigned long _Accum:t(0,39)=r(0,1);8;0;",128,0,0,0
	.stabs	"unsigned long long _Accum:t(0,40)=r(0,1);8;0;",128,0,0,0
	.stabs	"_Sat short _Accum:t(0,41)=r(0,1);2;0;",128,0,0,0
	.stabs	"_Sat _Accum:t(0,42)=r(0,1);4;0;",128,0,0,0
	.stabs	"_Sat long _Accum:t(0,43)=r(0,1);8;0;",128,0,0,0
	.stabs	"_Sat long long _Accum:t(0,44)=r(0,1);8;0;",128,0,0,0
	.stabs	"_Sat unsigned short _Accum:t(0,45)=r(0,1);2;0;",128,0,0,0
	.stabs	"_Sat unsigned _Accum:t(0,46)=r(0,1);4;0;",128,0,0,0
	.stabs	"_Sat unsigned long _Accum:t(0,47)=r(0,1);8;0;",128,0,0,0
	.stabs	"_Sat unsigned long long _Accum:t(0,48)=r(0,1);8;0;",128,0,0,0
	.stabs	"void:t(0,49)=(0,49)",128,0,0,0
	.stabs	"./src/audio/2a03.h",130,0,0,0
	.stabs	"/home/datastream/dev/uzebox-master/kernel/uzebox.h",130,0,0,0
	.stabs	"/home/datastream/dev/uzebox-master/kernel/defines.h",130,0,0,0
	.stabs	"/usr/lib/avr/include/avr/io.h",130,0,0,0
	.stabs	"/usr/lib/avr/include/avr/sfr_defs.h",130,0,0,0
	.stabs	"/usr/lib/avr/include/inttypes.h",130,0,0,0
	.stabs	"/usr/lib/gcc/avr/5.4.0/include/stdint.h",130,0,0,0
	.stabs	"/usr/lib/avr/include/stdint.h",130,0,0,0
	.stabs	"int8_t:t(8,1)=(0,12)",128,0,125,0
	.stabs	"uint8_t:t(8,2)=(0,13)",128,0,126,0
	.stabs	"int16_t:t(8,3)=(0,1)",128,0,127,0
	.stabs	"uint16_t:t(8,4)=(0,4)",128,0,128,0
	.stabs	"int32_t:t(8,5)=(0,3)",128,0,129,0
	.stabs	"uint32_t:t(8,6)=(0,5)",128,0,130,0
	.stabs	"int64_t:t(8,7)=(0,8)",128,0,132,0
	.stabs	"uint64_t:t(8,8)=(0,9)",128,0,133,0
	.stabs	"intptr_t:t(8,9)=(8,3)",128,0,146,0
	.stabs	"uintptr_t:t(8,10)=(8,4)",128,0,151,0
	.stabs	"int_least8_t:t(8,11)=(8,1)",128,0,163,0
	.stabs	"uint_least8_t:t(8,12)=(8,2)",128,0,168,0
	.stabs	"int_least16_t:t(8,13)=(8,3)",128,0,173,0
	.stabs	"uint_least16_t:t(8,14)=(8,4)",128,0,178,0
	.stabs	"int_least32_t:t(8,15)=(8,5)",128,0,183,0
	.stabs	"uint_least32_t:t(8,16)=(8,6)",128,0,188,0
	.stabs	"int_least64_t:t(8,17)=(8,7)",128,0,196,0
	.stabs	"uint_least64_t:t(8,18)=(8,8)",128,0,203,0
	.stabs	"int_fast8_t:t(8,19)=(8,1)",128,0,217,0
	.stabs	"uint_fast8_t:t(8,20)=(8,2)",128,0,222,0
	.stabs	"int_fast16_t:t(8,21)=(8,3)",128,0,227,0
	.stabs	"uint_fast16_t:t(8,22)=(8,4)",128,0,232,0
	.stabs	"int_fast32_t:t(8,23)=(8,5)",128,0,237,0
	.stabs	"uint_fast32_t:t(8,24)=(8,6)",128,0,242,0
	.stabs	"int_fast64_t:t(8,25)=(8,7)",128,0,250,0
	.stabs	"uint_fast64_t:t(8,26)=(8,8)",128,0,257,0
	.stabs	"intmax_t:t(8,27)=(8,7)",128,0,277,0
	.stabs	"uintmax_t:t(8,28)=(8,8)",128,0,282,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabs	"int_farptr_t:t(6,1)=(8,5)",128,0,77,0
	.stabs	"uint_farptr_t:t(6,2)=(8,6)",128,0,81,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabs	"/usr/lib/avr/include/avr/fuse.h",130,0,0,0
	.stabs	"__fuse_t:t(9,1)=(9,2)=s3low:(0,13),0,8;high:(0,13),8,8;extended:(0,13),16,8;;",128,0,244,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabs	"/home/datastream/dev/uzebox-master/kernel/kernel.h",130,0,0,0
	.stabs	"u8:t(10,1)=(8,2)",128,0,26,0
	.stabs	"s8:t(10,2)=(8,1)",128,0,27,0
	.stabs	"u16:t(10,3)=(8,4)",128,0,28,0
	.stabs	"s16:t(10,4)=(8,3)",128,0,29,0
	.stabs	"u32:t(10,5)=(8,6)",128,0,30,0
	.stabs	"s32:t(10,6)=(8,5)",128,0,31,0
	.stabs	"VsyncCallBackFunc:t(10,7)=(10,8)=*(10,9)=f(0,49)",128,0,97,0
	.stabs	"HsyncCallBackFunc:t(10,10)=(10,8)",128,0,98,0
	.stabs	"PatchStruct:T(10,11)=s9type:(0,13),0,8;pcmData:(10,12)=*(10,13)=k(0,2),8,16;cmdStream:(10,12),24,16;loopStart:(0,4),40,16;loopEnd:(0,4),56,16;;",128,0,0,0
	.stabs	"Patch:t(10,14)=(10,11)",128,0,202,0
	.stabs	"EepromHeaderStruct:T(10,15)=s32signature:(0,4),0,16;version:(0,13),16,8;blockSize:(0,13),24,8;headerSize:(0,13),32,8;hardwareVersion:(0,13),40,8;hardwareRevision:(0,13),48,8;features:(0,4),56,16;featuresExt:(0,4),72,16;macAdress:(10,16)=ar(10,17)=r(10,17);0;0177777;;0;5;(0,13),88,48;colorCorrectionType:(0,13),136,8;currentGameCrc32:(0,5),144,32;bootloaderFlags:(0,13),176,8;reserved:(10,18)=ar(10,17);0;8;(0,13),184,72;;",128,0,0,0
	.stabs	"EepromBlockStruct:T(10,19)=s32id:(0,4),0,16;data:(10,20)=ar(10,17);0;29;(0,13),16,240;;",128,0,0,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabs	"/usr/lib/avr/include/avr/pgmspace.h",130,0,0,0
	.stabs	"/usr/lib/gcc/avr/5.4.0/include/stddef.h",130,0,0,0
	.stabs	"size_t:t(12,1)=(0,4)",128,0,216,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabn	162,0,0,0
	.stabs	"Envelope:t(0,50)=(0,51)=s5ctrl:(10,1),0,8;length:(10,1),8,8;env_start:(10,1),16,8;env_divider:(10,1),24,8;env_level:(10,1),32,8;;",128,0,34,0
	.stabs	"Pulse:t(0,52)=(0,53)=s10e:(0,50),0,40;timer:(10,3),40,16;sweep:(10,1),56,8;sweep_reload:(10,1),64,8;sweep_divider:(10,1),72,8;;",128,0,39,0
	.section	.text.envelope,"ax",@progbits
	.stabs	"envelope:f(0,49)",36,0,77,envelope
	.stabs	"e:P(0,54)=*(0,50)",64,0,77,30
	.type	envelope, @function
envelope:
	.stabd	46,0,0
	.stabn	68,0,77,.LM0-.LFBB1
.LM0:
.LFBB1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	.stabn	68,0,78,.LM1-.LFBB1
.LM1:
	ldd r24,Z+2
	tst r24
	breq .L2
	.stabn	68,0,78,.LM2-.LFBB1
.LM2:
	std Z+2,__zero_reg__
	ldi r24,lo8(15)
	std Z+4,r24
	ld r24,Z
	andi r24,lo8(15)
	rjmp .L9
.L2:
	.stabn	68,0,79,.LM3-.LFBB1
.LM3:
	ldd r24,Z+3
	tst r24
	breq .L4
	.stabn	68,0,79,.LM4-.LFBB1
.LM4:
	subi r24,lo8(-(-1))
.L9:
	std Z+3,r24
	ret
.L4:
.LBB13:
.LBB14:
	.stabn	68,0,81,.LM5-.LFBB1
.LM5:
	ld r25,Z
	mov r24,r25
	andi r24,lo8(15)
	std Z+3,r24
	.stabn	68,0,82,.LM6-.LFBB1
.LM6:
	ldd r24,Z+4
	tst r24
	breq .L5
	subi r24,lo8(-(-1))
	rjmp .L10
.L5:
	.stabn	68,0,83,.LM7-.LFBB1
.LM7:
	sbrs r25,5
	rjmp .L1
	ldi r24,lo8(15)
.L10:
	std Z+4,r24
.L1:
	ret
.LBE14:
.LBE13:
	.size	envelope, .-envelope
.Lscope1:
	.stabs	"",36,0,0,.Lscope1-.LFBB1
	.stabd	78,0,0
	.section	.text.pulse_amp,"ax",@progbits
	.stabs	"pulse_amp:f(10,1)",36,0,59,pulse_amp
	.stabs	"p:P(0,55)=*(0,56)=k(0,52)",64,0,59,30
	.stabs	"one:P(10,1)",64,0,59,22
	.stabs	"enabled:P(10,1)",64,0,59,20
	.type	pulse_amp, @function
pulse_amp:
	.stabd	46,0,0
	.stabn	68,0,59,.LM8-.LFBB2
.LM8:
.LFBB2:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	.stabn	68,0,60,.LM9-.LFBB2
.LM9:
	tst r20
	breq .L18
	.stabn	68,0,60,.LM10-.LFBB2
.LM10:
	ldd r24,Z+1
	tst r24
	breq .L13
	.stabn	68,0,60,.LM11-.LFBB2
.LM11:
	ldd r18,Z+5
	ldd r19,Z+6
	cpi r18,8
	cpc r19,__zero_reg__
	brlo .L18
	.stabn	68,0,60,.LM12-.LFBB2
.LM12:
	ldd r25,Z+7
	mov r24,r25
	andi r24,lo8(8)
	sbrc r25,3
	rjmp .L14
	.stabn	68,0,60,.LM13-.LFBB2
.LM13:
	andi r25,lo8(7)
	movw r20,r18
	rjmp 2f
	1:
	lsr r21
	ror r20
	2:
	dec r25
	brpl 1b
	add r18,r20
	adc r19,r21
	cp r18,__zero_reg__
	sbci r19,8
	brsh .L13
.L14:
.LBB21:
.LBB22:
.LBB23:
.LBB24:
	.stabn	68,0,52,.LM14-.LFBB2
.LM14:
	ld r24,Z
	sbrs r24,4
	rjmp .L15
	andi r24,lo8(15)
	rjmp .L16
.L15:
	ldd r24,Z+4
.L16:
.LBE24:
.LBE23:
	.stabn	68,0,61,.LM15-.LFBB2
.LM15:
	lsl r24
	ret
.L18:
.LBE22:
.LBE21:
	.stabn	68,0,60,.LM16-.LFBB2
.LM16:
	ldi r24,0
.L13:
	.stabn	68,0,62,.LM17-.LFBB2
.LM17:
	ret
	.size	pulse_amp, .-pulse_amp
.Lscope2:
	.stabs	"",36,0,0,.Lscope2-.LFBB2
	.stabd	78,0,0
	.section	.text.refresh,"ax",@progbits
	.stabs	"refresh:f(0,49)",36,0,69,refresh
	.type	refresh, @function
refresh:
	.stabd	46,0,0
	.stabn	68,0,69,.LM18-.LFBB3
.LM18:
.LFBB3:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	.stabn	68,0,70,.LM19-.LFBB3
.LM19:
	lds r28,ApuStatus
.LBB34:
.LBB35:
.LBB36:
	.stabn	68,0,68,.LM20-.LFBB3
.LM20:
	lds r30,apu_pulse
	swap r30
	lsr r30
	lsr r30
	andi r30,lo8(3)
	ldi r31,0
	subi r30,lo8(-(d.2294))
	sbci r31,hi8(-(d.2294))
/* #APP */
 ;  68 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE36:
.LBE35:
.LBE34:
	.stabn	68,0,71,.LM21-.LFBB3
.LM21:
	sts ApuPulse1DutyLimit,r30
.LBB37:
.LBB38:
.LBB39:
	.stabn	68,0,68,.LM22-.LFBB3
.LM22:
	lds r30,apu_pulse+10
	swap r30
	lsr r30
	lsr r30
	andi r30,lo8(3)
	ldi r31,0
	subi r30,lo8(-(d.2294))
	sbci r31,hi8(-(d.2294))
/* #APP */
 ;  68 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE39:
.LBE38:
.LBE37:
	.stabn	68,0,71,.LM23-.LFBB3
.LM23:
	sts ApuPulse2DutyLimit,r30
	.stabn	68,0,72,.LM24-.LFBB3
.LM24:
	mov r20,r28
	andi r20,lo8(1)
	ldi r22,lo8(1)
	ldi r24,lo8(apu_pulse)
	ldi r25,hi8(apu_pulse)
	call pulse_amp
	sts ApuPulse1Amp,r24
	.stabn	68,0,73,.LM25-.LFBB3
.LM25:
	mov r20,r28
	andi r20,lo8(2)
	ldi r22,0
	ldi r24,lo8(apu_pulse+10)
	ldi r25,hi8(apu_pulse+10)
	call pulse_amp
	sts ApuPulse2Amp,r24
	.stabn	68,0,74,.LM26-.LFBB3
.LM26:
	sbrs r28,2
	rjmp .L31
	.stabn	68,0,74,.LM27-.LFBB3
.LM27:
	lds r24,apu_tri_length
	tst r24
	breq .L31
	.stabn	68,0,74,.LM28-.LFBB3
.LM28:
	lds r24,apu_tri_reload
	tst r24
	breq .L24
	.stabn	68,0,74,.LM29-.LFBB3
.LM29:
	lds r24,apu_tri_ctrl
	andi r24,lo8(127)
	rjmp .L36
.L24:
	.stabn	68,0,74,.LM30-.LFBB3
.LM30:
	lds r24,apu_tri_linear
.L36:
	tst r24
	breq .L31
	.stabn	68,0,74,.LM31-.LFBB3
.LM31:
	ldi r24,lo8(12)
	rjmp .L23
.L31:
	ldi r24,0
.L23:
	.stabn	68,0,74,.LM32-.LFBB3
.LM32:
	sts ApuTriAmp,r24
	sts ApuTriBaseAmp,r24
	.stabn	68,0,75,.LM33-.LFBB3
.LM33:
	sbrs r28,3
	rjmp .L33
	.stabn	68,0,75,.LM34-.LFBB3
.LM34:
	lds r24,apu_noise+1
	tst r24
	breq .L33
.LBB40:
.LBB41:
.LBB42:
	.stabn	68,0,52,.LM35-.LFBB3
.LM35:
	lds r30,apu_noise
	sbrs r30,4
	rjmp .L26
	andi r30,lo8(15)
	rjmp .L27
.L26:
	lds r30,apu_noise+4
.L27:
.LBE42:
.LBE41:
	.stabn	68,0,75,.LM36-.LFBB3
.LM36:
	ldi r31,0
	subi r30,lo8(-(noise_amp))
	sbci r31,hi8(-(noise_amp))
/* #APP */
 ;  75 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE40:
	rjmp .L25
.L33:
	ldi r30,0
.L25:
	.stabn	68,0,75,.LM37-.LFBB3
.LM37:
	sts ApuNoiseAmp,r30
	sts ApuNoiseBaseAmp,r30
/* epilogue start */
	.stabn	68,0,76,.LM38-.LFBB3
.LM38:
	pop r28
	ret
	.size	refresh, .-refresh
	.stabs	"s:r(10,1)",64,0,70,28
	.stabn	192,0,0,.LFBB3-.LFBB3
	.stabn	224,0,0,.Lscope3-.LFBB3
.Lscope3:
	.stabs	"",36,0,0,.Lscope3-.LFBB3
	.stabd	78,0,0
	.section	.text.pulse_step,"ax",@progbits
	.stabs	"pulse_step:f(0,49)",36,0,63,pulse_step
	.stabs	"i:P(10,1)",64,0,63,29
	.stabs	"restart:P(10,1)",64,0,63,28
	.type	pulse_step, @function
pulse_step:
	.stabd	46,0,0
	.stabn	68,0,63,.LM39-.LFBB4
.LM39:
.LFBB4:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r29,r24
	mov r28,r22
	.stabn	68,0,64,.LM40-.LFBB4
.LM40:
	ldi r24,lo8(10)
	mul r29,r24
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(apu_pulse))
	sbci r31,hi8(-(apu_pulse))
	ldd r18,Z+5
	ldd r19,Z+6
.LBB49:
.LBB50:
	.stabn	68,0,46,.LM41-.LFBB4
.LM41:
	cpi r18,8
	cpc r19,__zero_reg__
	brlo .L45
	.stabn	68,0,47,.LM42-.LFBB4
.LM42:
	subi r18,-1
	sbci r19,-1
	movw r22,r18
	lsr r23
	ror r22
	movw r24,r22
	ldi r26,0
	ldi r27,0
	movw r22,r24
	movw r24,r26
	subi r22,-8
	sbci r23,-29
	sbci r24,-8
	sbci r25,-1
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	rjmp .L38
.L45:
	.stabn	68,0,46,.LM43-.LFBB4
.LM43:
	ldi r18,0
	ldi r19,0
.L38:
.LBE50:
.LBE49:
	.stabn	68,0,65,.LM44-.LFBB4
.LM44:
	tst r29
	breq .L39
	.stabn	68,0,65,.LM45-.LFBB4
.LM45:
	cpse r28,__zero_reg__
	rjmp .L46
	.stabn	68,0,65,.LM46-.LFBB4
.LM46:
	ldi r30,0
	ldi r31,0
	rjmp .L40
.L46:
	ldi r30,lo8(ApuPulse2PhaseLo)
	ldi r31,hi8(ApuPulse2PhaseLo)
.L40:
.LBB51:
.LBB52:
	.stabn	68,0,50,.LM47-.LFBB4
.LM47:
	in r24,__SREG__
/* #APP */
 ;  50 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse2StepLo,r18
	sts ApuPulse2StepHi,r19
	sbiw r30,0
	breq .L44
	.stabn	68,0,50,.LM48-.LFBB4
.LM48:
	st Z,__zero_reg__
	sts ApuPulse2PhaseHi,__zero_reg__
	rjmp .L44
.L39:
.LBE52:
.LBE51:
	.stabn	68,0,66,.LM49-.LFBB4
.LM49:
	cpse r28,__zero_reg__
	rjmp .L47
	ldi r30,0
	ldi r31,0
	rjmp .L43
.L47:
	ldi r30,lo8(ApuPulse1PhaseLo)
	ldi r31,hi8(ApuPulse1PhaseLo)
.L43:
.LBB53:
.LBB54:
	.stabn	68,0,50,.LM50-.LFBB4
.LM50:
	in r24,__SREG__
/* #APP */
 ;  50 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse1StepLo,r18
	sts ApuPulse1StepHi,r19
	sbiw r30,0
	breq .L44
	.stabn	68,0,50,.LM51-.LFBB4
.LM51:
	st Z,__zero_reg__
	sts ApuPulse1PhaseHi,__zero_reg__
.L44:
	out __SREG__,r24
/* epilogue start */
.LBE54:
.LBE53:
	.stabn	68,0,67,.LM52-.LFBB4
.LM52:
	pop r29
	pop r28
	ret
	.size	pulse_step, .-pulse_step
	.stabs	"d:r(10,3)",64,0,47,18
	.stabn	192,0,0,.LBB50-.LFBB4
	.stabn	224,0,0,.LBE50-.LFBB4
	.stabs	"s:r(10,1)",64,0,50,24
	.stabn	192,0,0,.LBB52-.LFBB4
	.stabn	224,0,0,.LBE52-.LFBB4
	.stabs	"s:r(10,1)",64,0,50,24
	.stabn	192,0,0,.LBB54-.LFBB4
	.stabn	224,0,0,.LBE54-.LFBB4
.Lscope4:
	.stabs	"",36,0,0,.Lscope4-.LFBB4
	.stabd	78,0,0
	.section	.text.ApuFrameTick,"ax",@progbits
	.stabs	"ApuFrameTick:F(0,49)",36,0,108,ApuFrameTick
.global	ApuFrameTick
	.type	ApuFrameTick, @function
ApuFrameTick:
	.stabd	46,0,0
	.stabn	68,0,108,.LM53-.LFBB5
.LM53:
.LFBB5:
	push r3
	push r4
	push r5
	push r6
	push r7
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 17 */
.L__stack_usage = 17
	.stabn	68,0,109,.LM54-.LFBB5
.LM54:
	lds r16,apu_odd
	ldi r24,lo8(1)
	eor r16,r24
	sts apu_odd,r16
	ldi r17,0
	subi r16,-84
	sbci r17,-117
	lds r24,apu_sequence
	lds r25,apu_sequence+1
.LBB73:
.LBB74:
	.stabn	68,0,111,.LM55-.LFBB5
.LM55:
	ldi r21,lo8(steps)
	mov r12,r21
	ldi r21,hi8(steps)
	mov r13,r21
	ldi r22,lo8(steps+2)
	mov r10,r22
	ldi r22,hi8(steps+2)
	mov r11,r22
.LBE74:
	clr r4
	inc r4
.LBB75:
	ldi r23,lo8(steps+4)
	mov r8,r23
	ldi r23,hi8(steps+4)
	mov r9,r23
.L55:
	movw r30,r12
/* #APP */
 ;  111 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE75:
	cp r24,r18
	cpc r25,r19
	brlo .L76
.LBB76:
	movw r30,r10
/* #APP */
 ;  111 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE76:
	cp r24,r18
	cpc r25,r19
	brlo .L77
.LBB77:
	movw r30,r8
/* #APP */
 ;  111 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE77:
	cp r24,r18
	cpc r25,r19
	brlo .L78
	ldi r20,lo8(3)
	mov r7,r20
	rjmp .L56
.L76:
	mov r7,__zero_reg__
	rjmp .L56
.L77:
	clr r7
	inc r7
	rjmp .L56
.L78:
	ldi r19,lo8(2)
	mov r7,r19
.L56:
.LBB78:
	.stabn	68,0,112,.LM56-.LFBB5
.LM56:
	mov r30,r7
	ldi r31,0
	lsl r30
	rol r31
	subi r30,lo8(-(steps))
	sbci r31,hi8(-(steps))
/* #APP */
 ;  112 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r14, Z+
	lpm r15, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r6,r14
	mov r5,r15
.LBE78:
	.stabn	68,0,113,.LM57-.LFBB5
.LM57:
	movw r18,r14
	sub r18,r24
	sbc r19,r25
	add r24,r16
	adc r25,r17
	cp r16,r18
	cpc r17,r19
	brsh .L57
	.stabn	68,0,113,.LM58-.LFBB5
.LM58:
	mov r18,r24
	mov r24,r25
	rjmp .L58
.L57:
	.stabn	68,0,114,.LM59-.LFBB5
.LM59:
	movw r16,r24
	sub r16,r14
	sbc r17,r15
.LBB79:
.LBB80:
	.stabn	68,0,94,.LM60-.LFBB5
.LM60:
	ldi r24,lo8(apu_pulse)
	ldi r25,hi8(apu_pulse)
	call envelope
	ldi r24,lo8(apu_pulse+10)
	ldi r25,hi8(apu_pulse+10)
	call envelope
	ldi r24,lo8(apu_noise)
	ldi r25,hi8(apu_noise)
	call envelope
	.stabn	68,0,95,.LM61-.LFBB5
.LM61:
	lds r24,apu_tri_reload
	lds r25,apu_tri_ctrl
	tst r24
	breq .L59
	mov r24,r25
	andi r24,lo8(127)
	rjmp .L102
.L59:
	.stabn	68,0,96,.LM62-.LFBB5
.LM62:
	lds r24,apu_tri_linear
	tst r24
	breq .L60
	subi r24,lo8(-(-1))
.L102:
	sts apu_tri_linear,r24
.L60:
	.stabn	68,0,97,.LM63-.LFBB5
.LM63:
	sbrs r25,7
	sts apu_tri_reload,__zero_reg__
.L61:
.LBE80:
.LBE79:
	.stabn	68,0,114,.LM64-.LFBB5
.LM64:
	sbrs r7,0
	rjmp .L63
	ldi r28,lo8(apu_pulse)
	ldi r29,hi8(apu_pulse)
	mov r3,__zero_reg__
.L71:
.LBB81:
.LBB82:
.LBB83:
.LBB84:
.LBB85:
	.stabn	68,0,86,.LM65-.LFBB5
.LM65:
	ldd r24,Y+1
	tst r24
	breq .L64
	ld r25,Y
	sbrc r25,5
	rjmp .L64
	subi r24,lo8(-(-1))
	std Y+1,r24
.L64:
.LBE85:
.LBE84:
.LBB86:
.LBB87:
.LBB88:
.LBB89:
	.stabn	68,0,55,.LM66-.LFBB5
.LM66:
	ldd r18,Y+5
	ldd r19,Y+6
	ldd r20,Y+7
	mov r21,r20
	andi r21,lo8(7)
	movw r24,r18
	mov r0,r21
	rjmp 2f
	1:
	lsr r25
	ror r24
	2:
	dec r0
	brpl 1b
	.stabn	68,0,56,.LM67-.LFBB5
.LM67:
	sbrs r20,3
	rjmp .L65
	movw r22,r18
	sub r22,r24
	sbc r23,r25
	movw r24,r22
	mov r22,r3
	eor r22,r4
	sub r24,r22
	sbc r25,__zero_reg__
	rjmp .L66
.L65:
	.stabn	68,0,57,.LM68-.LFBB5
.LM68:
	add r24,r18
	adc r25,r19
.L66:
.LBE89:
.LBE88:
	.stabn	68,0,89,.LM69-.LFBB5
.LM69:
	ldd r22,Y+9
	cpse r22,__zero_reg__
	rjmp .L67
	sbrs r20,7
	rjmp .L67
	tst r21
	breq .L67
	cpi r18,8
	cpc r19,__zero_reg__
	brlo .L67
	cp r24,__zero_reg__
	ldi r23,8
	cpc r25,r23
	brsh .L67
	std Y+6,r25
	std Y+5,r24
	mov r24,r3
	call pulse_step
.L67:
	.stabn	68,0,90,.LM70-.LFBB5
.LM70:
	ldd r24,Y+9
	tst r24
	breq .L68
	ldd r25,Y+8
	tst r25
	breq .L69
.L68:
	ldd r24,Y+7
	swap r24
	andi r24,lo8(7)
	std Y+9,r24
	std Y+8,__zero_reg__
	rjmp .L70
.L69:
	.stabn	68,0,91,.LM71-.LFBB5
.LM71:
	subi r24,lo8(-(-1))
	std Y+9,r24
.L70:
.LBE87:
.LBE86:
	.stabn	68,0,100,.LM72-.LFBB5
.LM72:
	inc r3
	adiw r28,10
	ldi r24,lo8(2)
	cpse r3,r24
	rjmp .L71
.LBE83:
.LBB90:
.LBB91:
	.stabn	68,0,86,.LM73-.LFBB5
.LM73:
	lds r24,apu_tri_length
	tst r24
	breq .L72
	lds r25,apu_tri_ctrl
	sbrc r25,7
	rjmp .L72
	subi r24,lo8(-(-1))
	sts apu_tri_length,r24
.L72:
.LBE91:
.LBE90:
.LBB92:
.LBB93:
	lds r24,apu_noise+1
	tst r24
	breq .L63
	lds r25,apu_noise
	sbrc r25,5
	rjmp .L63
	subi r24,lo8(-(-1))
	sts apu_noise+1,r24
.L63:
.LBE93:
.LBE92:
.LBE82:
.LBE81:
	.stabn	68,0,115,.LM74-.LFBB5
.LM74:
	ldi r18,lo8(3)
	cp r7,r18
	breq .L74
	.stabn	68,0,116,.LM75-.LFBB5
.LM75:
	and r14,r15
	com r14
	breq .L74
.L75:
	mov r24,r6
	mov r25,r5
	rjmp .L55
.L74:
	.stabn	68,0,116,.LM76-.LFBB5
.LM76:
	subi r16,1
	sbc r17,__zero_reg__
	breq .L103
	.stabn	68,0,116,.LM77-.LFBB5
.LM77:
	mov r6,__zero_reg__
	mov r5,__zero_reg__
	rjmp .L75
.L103:
	ldi r18,0
	ldi r24,0
.L58:
.LBE73:
	.stabn	68,0,118,.LM78-.LFBB5
.LM78:
	sts apu_sequence,r18
	sts apu_sequence+1,r24
/* epilogue start */
	.stabn	68,0,120,.LM79-.LFBB5
.LM79:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	.stabn	68,0,119,.LM80-.LFBB5
.LM80:
	jmp refresh
	.size	ApuFrameTick, .-ApuFrameTick
	.stabs	"left:r(10,3)",64,0,109,16
	.stabn	192,0,0,.LFBB5-.LFBB5
	.stabs	"k:r(10,1)",64,0,111,7
	.stabn	192,0,0,.LBB73-.LFBB5
	.stabs	"__addr16:r(8,4)",64,0,112,30
	.stabn	192,0,0,.LBB78-.LFBB5
	.stabn	224,0,0,.LBE78-.LFBB5
	.stabs	"i:r(10,1)",64,0,100,3
	.stabn	192,0,0,.LBB83-.LFBB5
	.stabs	"change:r(10,3)",64,0,55,24
	.stabn	192,0,0,.LBB89-.LFBB5
	.stabn	224,0,0,.LBE89-.LFBB5
	.stabn	224,0,0,.LBE83-.LFBB5
	.stabn	224,0,0,.LBE73-.LFBB5
	.stabn	224,0,0,.Lscope5-.LFBB5
.Lscope5:
	.stabs	"",36,0,0,.Lscope5-.LFBB5
	.stabd	78,0,0
	.section	.text.ApuSetTriangleGate,"ax",@progbits
	.stabs	"ApuSetTriangleGate:F(0,49)",36,0,121,ApuSetTriangleGate
	.stabs	"frames:P(10,1)",64,0,121,24
.global	ApuSetTriangleGate
	.type	ApuSetTriangleGate, @function
ApuSetTriangleGate:
	.stabd	46,0,0
	.stabn	68,0,121,.LM81-.LFBB6
.LM81:
.LFBB6:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	ApuSetTriangleGate, .-ApuSetTriangleGate
.Lscope6:
	.stabs	"",36,0,0,.Lscope6-.LFBB6
	.stabd	78,0,0
	.section	.text.ApuSilence,"ax",@progbits
	.stabs	"ApuSilence:F(0,49)",36,0,122,ApuSilence
.global	ApuSilence
	.type	ApuSilence, @function
ApuSilence:
	.stabd	46,0,0
	.stabn	68,0,122,.LM82-.LFBB7
.LM82:
.LFBB7:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	.stabn	68,0,123,.LM83-.LFBB7
.LM83:
	ldi r24,lo8(-128)
	sts ApuLastSample,r24
	sts ApuStatus,__zero_reg__
	.stabn	68,0,124,.LM84-.LFBB7
.LM84:
	sts ApuNoiseBaseAmp,__zero_reg__
	sts ApuNoiseAmp,__zero_reg__
	sts ApuTriBaseAmp,__zero_reg__
	sts ApuTriAmp,__zero_reg__
	sts ApuPulse2Amp,__zero_reg__
	sts ApuPulse1Amp,__zero_reg__
	.stabn	68,0,125,.LM85-.LFBB7
.LM85:
	sts ApuPulse2DutyLimit,r24
	sts ApuPulse1DutyLimit,r24
	ret
	.size	ApuSilence, .-ApuSilence
.Lscope7:
	.stabs	"",36,0,0,.Lscope7-.LFBB7
	.stabd	78,0,0
	.section	.text.ApuReset,"ax",@progbits
	.stabs	"ApuReset:F(0,49)",36,0,127,ApuReset
.global	ApuReset
	.type	ApuReset, @function
ApuReset:
	.stabd	46,0,0
	.stabn	68,0,127,.LM86-.LFBB8
.LM86:
.LFBB8:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	.stabn	68,0,128,.LM87-.LFBB8
.LM87:
	ldi r24,lo8(20)
	ldi r30,lo8(apu_pulse)
	ldi r31,hi8(apu_pulse)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r24,lo8(5)
	ldi r30,lo8(apu_noise)
	ldi r31,hi8(apu_noise)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	.stabn	68,0,129,.LM88-.LFBB8
.LM88:
	sts apu_tri_reload,__zero_reg__
	sts apu_tri_linear,__zero_reg__
	sts apu_tri_length,__zero_reg__
	sts apu_tri_ctrl,__zero_reg__
	sts apu_sequence+1,__zero_reg__
	sts apu_sequence,__zero_reg__
	sts apu_odd,__zero_reg__
	sts apu_tri_timer+1,__zero_reg__
	sts apu_tri_timer,__zero_reg__
	.stabn	68,0,130,.LM89-.LFBB8
.LM89:
	sts ApuPulse1StepHi,__zero_reg__
	sts ApuPulse1StepLo,__zero_reg__
	sts ApuPulse1PhaseHi,__zero_reg__
	sts ApuPulse1PhaseLo,__zero_reg__
	.stabn	68,0,131,.LM90-.LFBB8
.LM90:
	sts ApuPulse2StepHi,__zero_reg__
	sts ApuPulse2StepLo,__zero_reg__
	sts ApuPulse2PhaseHi,__zero_reg__
	sts ApuPulse2PhaseLo,__zero_reg__
	.stabn	68,0,132,.LM91-.LFBB8
.LM91:
	sts ApuTriStepHi,__zero_reg__
	sts ApuTriStepLo,__zero_reg__
	sts ApuTriPhaseHi,__zero_reg__
	sts ApuTriPhaseLo,__zero_reg__
	.stabn	68,0,133,.LM92-.LFBB8
.LM92:
	ldi r24,lo8(1)
	ldi r25,0
	sts ApuNoiseLfsr+1,r25
	sts ApuNoiseLfsr,r24
	sts ApuNoiseReload+1,r25
	sts ApuNoiseReload,r24
	sts ApuNoiseDivider+1,r25
	sts ApuNoiseDivider,r24
	sts ApuNoiseMode,__zero_reg__
	sts ApuNoiseReload8,r24
	sts ApuNoiseDivider8,r24
	.stabn	68,0,134,.LM93-.LFBB8
.LM93:
	jmp ApuSilence
	.size	ApuReset, .-ApuReset
.Lscope8:
	.stabs	"",36,0,0,.Lscope8-.LFBB8
	.stabd	78,0,0
	.section	.text.ApuWrite,"ax",@progbits
	.stabs	"ApuWrite:F(0,49)",36,0,136,ApuWrite
	.stabs	"addr:P(10,3)",64,0,136,24
	.stabs	"v:P(10,1)",64,0,136,28
.global	ApuWrite
	.type	ApuWrite, @function
ApuWrite:
	.stabd	46,0,0
	.stabn	68,0,136,.LM94-.LFBB9
.LM94:
.LFBB9:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	mov r28,r22
	.stabn	68,0,138,.LM95-.LFBB9
.LM95:
	cp r24,__zero_reg__
	ldi r18,64
	cpc r25,r18
	brsh .+2
	rjmp .L107
	.stabn	68,0,138,.LM96-.LFBB9
.LM96:
	cpi r24,lo8(24)
	brlo .+2
	rjmp .L107
	.stabn	68,0,139,.LM97-.LFBB9
.LM97:
	cpi r24,lo8(8)
	brlo .+2
	rjmp .L109
.LBB107:
	.stabn	68,0,140,.LM98-.LFBB9
.LM98:
	mov r29,r24
	lsr r29
	lsr r29
	ldi r26,lo8(10)
	mul r29,r26
	movw r16,r0
	clr __zero_reg__
	subi r16,lo8(-(apu_pulse))
	sbci r17,hi8(-(apu_pulse))
	.stabn	68,0,141,.LM99-.LFBB9
.LM99:
	andi r24,3
	clr r25
	cpi r24,2
	cpc r25,__zero_reg__
	breq .L111
	cpi r24,3
	cpc r25,__zero_reg__
	breq .L112
	sbiw r24,1
	breq .L113
	.stabn	68,0,142,.LM100-.LFBB9
.LM100:
	movw r30,r16
	st Z,r22
	rjmp .L114
.L113:
	.stabn	68,0,143,.LM101-.LFBB9
.LM101:
	movw r26,r16
	adiw r26,7
	st X,r22
	sbiw r26,7
	ldi r24,lo8(1)
	adiw r26,8
	st X,r24
	rjmp .L114
.L111:
	.stabn	68,0,144,.LM102-.LFBB9
.LM102:
	movw r30,r16
	ldd r24,Z+5
	ldd r25,Z+6
	clr r24
	andi r25,7
	or r24,r22
	std Z+6,r25
	std Z+5,r24
	ldi r22,0
	mov r24,r29
	call pulse_step
	rjmp .L114
.L112:
	.stabn	68,0,146,.LM103-.LFBB9
.LM103:
	movw r26,r16
	adiw r26,5
	ld r24,X
	sbiw r26,5
	ldi r25,0
	mov r18,r22
	andi r18,lo8(7)
	or r25,r18
	adiw r26,5+1
	st X,r25
	st -X,r24
	sbiw r26,5
	ldi r22,lo8(1)
	mov r24,r29
	call pulse_step
	.stabn	68,0,147,.LM104-.LFBB9
.LM104:
	lds r24,ApuStatus
	ldi r25,0
	rjmp 2f
	1:
	asr r25
	ror r24
	2:
	dec r29
	brpl 1b
	sbrs r24,0
	rjmp .L115
.LBB108:
	.stabn	68,0,147,.LM105-.LFBB9
.LM105:
	lsr r28
	lsr r28
	lsr r28
	mov r30,r28
	ldi r31,0
	subi r30,lo8(-(lengths))
	sbci r31,hi8(-(lengths))
/* #APP */
 ;  147 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE108:
	movw r26,r16
	adiw r26,1
	st X,r30
.L115:
	.stabn	68,0,148,.LM106-.LFBB9
.LM106:
	ldi r24,lo8(1)
	movw r30,r16
	std Z+2,r24
	rjmp .L114
.L109:
.LBE107:
	.stabn	68,0,150,.LM107-.LFBB9
.LM107:
	movw r30,r24
	clr r31
	sbiw r30,8
	cpi r30,14
	cpc r31,__zero_reg__
	brlo .+2
	rjmp .L114
	subi r30,lo8(-(gs(.L117)))
	sbci r31,hi8(-(gs(.L117)))
	jmp __tablejump2__
	.section	.progmem.gcc_sw_table.ApuWrite,"a",@progbits
	.p2align	1
.L117:
	.word gs(.L116)
	.word gs(.L114)
	.word gs(.L118)
	.word gs(.L119)
	.word gs(.L120)
	.word gs(.L114)
	.word gs(.L121)
	.word gs(.L122)
	.word gs(.L114)
	.word gs(.L114)
	.word gs(.L114)
	.word gs(.L114)
	.word gs(.L114)
	.word gs(.L123)
	.section	.text.ApuWrite
.L116:
	.stabn	68,0,151,.LM108-.LFBB9
.LM108:
	sts apu_tri_ctrl,r22
	rjmp .L114
.L118:
	.stabn	68,0,152,.LM109-.LFBB9
.LM109:
	lds r18,apu_tri_timer
	lds r19,apu_tri_timer+1
	clr r18
	andi r19,7
	or r18,r22
	sts apu_tri_timer+1,r19
	sts apu_tri_timer,r18
.LBB109:
.LBB110:
	.stabn	68,0,46,.LM110-.LFBB9
.LM110:
	cpi r18,8
	cpc r19,__zero_reg__
	brlo .L133
	.stabn	68,0,47,.LM111-.LFBB9
.LM111:
	subi r18,-1
	sbci r19,-1
	movw r22,r18
	lsr r23
	ror r22
	movw r24,r22
	ldi r26,0
	ldi r27,0
	movw r22,r24
	movw r24,r26
	subi r22,-4
	sbci r23,113
	sbci r24,-4
	sbci r25,-1
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	rjmp .L124
.L133:
	.stabn	68,0,46,.LM112-.LFBB9
.LM112:
	ldi r18,0
	ldi r19,0
.L124:
.LBE110:
.LBE109:
.LBB111:
.LBB112:
	.stabn	68,0,50,.LM113-.LFBB9
.LM113:
	in r24,__SREG__
/* #APP */
 ;  50 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuTriStepLo,r18
	sts ApuTriStepHi,r19
	out __SREG__,r24
	rjmp .L114
.L119:
.LBE112:
.LBE111:
	.stabn	68,0,154,.LM114-.LFBB9
.LM114:
	lds r18,apu_tri_timer
	ldi r19,0
	mov r24,r22
	andi r24,lo8(7)
	or r19,r24
	sts apu_tri_timer+1,r19
	sts apu_tri_timer,r18
.LBB113:
.LBB114:
	.stabn	68,0,46,.LM115-.LFBB9
.LM115:
	cpi r18,8
	cpc r19,__zero_reg__
	brlo .L134
	.stabn	68,0,47,.LM116-.LFBB9
.LM116:
	subi r18,-1
	sbci r19,-1
	movw r22,r18
	lsr r23
	ror r22
	movw r24,r22
	ldi r26,0
	ldi r27,0
	movw r22,r24
	movw r24,r26
	subi r22,-4
	sbci r23,113
	sbci r24,-4
	sbci r25,-1
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	rjmp .L125
.L134:
	.stabn	68,0,46,.LM117-.LFBB9
.LM117:
	ldi r18,0
	ldi r19,0
.L125:
.LBE114:
.LBE113:
.LBB115:
.LBB116:
	.stabn	68,0,50,.LM118-.LFBB9
.LM118:
	in r24,__SREG__
/* #APP */
 ;  50 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuTriStepLo,r18
	sts ApuTriStepHi,r19
	out __SREG__,r24
.LBE116:
.LBE115:
	.stabn	68,0,157,.LM119-.LFBB9
.LM119:
	lds r24,ApuStatus
	sbrs r24,2
	rjmp .L126
.LBB117:
	.stabn	68,0,157,.LM120-.LFBB9
.LM120:
	lsr r28
	lsr r28
	lsr r28
	mov r30,r28
	ldi r31,0
	subi r30,lo8(-(lengths))
	sbci r31,hi8(-(lengths))
/* #APP */
 ;  157 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE117:
	sts apu_tri_length,r30
.L126:
	.stabn	68,0,158,.LM121-.LFBB9
.LM121:
	ldi r24,lo8(1)
	sts apu_tri_reload,r24
	rjmp .L114
.L120:
	.stabn	68,0,159,.LM122-.LFBB9
.LM122:
	sts apu_noise,r22
	rjmp .L114
.L121:
	.stabn	68,0,161,.LM123-.LFBB9
.LM123:
	mov r24,r22
	rol r24
	clr r24
	rol r24
	sts ApuNoiseMode,r24
.LBB118:
	andi r28,lo8(15)
	mov r30,r28
	ldi r31,0
	subi r30,lo8(-(noise_reload))
	sbci r31,hi8(-(noise_reload))
/* #APP */
 ;  161 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE118:
	sts ApuNoiseReload8,r30
	lds r24,ApuNoiseReload8
	ldi r25,0
	sts ApuNoiseReload+1,r25
	sts ApuNoiseReload,r24
	.stabn	68,0,162,.LM124-.LFBB9
.LM124:
	lds r24,ApuNoiseDivider8
	tst r24
	breq .L127
	.stabn	68,0,162,.LM125-.LFBB9
.LM125:
	lds r25,ApuNoiseDivider8
	lds r24,ApuNoiseReload8
	cp r24,r25
	brsh .L114
.L127:
	.stabn	68,0,162,.LM126-.LFBB9
.LM126:
	lds r24,ApuNoiseReload8
	sts ApuNoiseDivider8,r24
	rjmp .L114
.L122:
	.stabn	68,0,165,.LM127-.LFBB9
.LM127:
	lds r24,ApuStatus
	sbrs r24,3
	rjmp .L128
.LBB119:
	.stabn	68,0,165,.LM128-.LFBB9
.LM128:
	lsr r28
	lsr r28
	lsr r28
	mov r30,r28
	ldi r31,0
	subi r30,lo8(-(lengths))
	sbci r31,hi8(-(lengths))
/* #APP */
 ;  165 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/audio/apu_full.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE119:
	sts apu_noise+1,r30
.L128:
	.stabn	68,0,166,.LM129-.LFBB9
.LM129:
	ldi r24,lo8(1)
	sts apu_noise+2,r24
	rjmp .L114
.L123:
	.stabn	68,0,168,.LM130-.LFBB9
.LM130:
	sts ApuStatus,r22
	.stabn	68,0,169,.LM131-.LFBB9
.LM131:
	sbrs r22,0
	.stabn	68,0,169,.LM132-.LFBB9
.LM132:
	sts apu_pulse+1,__zero_reg__
.L129:
	.stabn	68,0,170,.LM133-.LFBB9
.LM133:
	sbrs r28,1
	.stabn	68,0,170,.LM134-.LFBB9
.LM134:
	sts apu_pulse+11,__zero_reg__
.L130:
	.stabn	68,0,171,.LM135-.LFBB9
.LM135:
	sbrs r28,2
	.stabn	68,0,171,.LM136-.LFBB9
.LM136:
	sts apu_tri_length,__zero_reg__
.L131:
	.stabn	68,0,172,.LM137-.LFBB9
.LM137:
	sbrs r28,3
	.stabn	68,0,172,.LM138-.LFBB9
.LM138:
	sts apu_noise+1,__zero_reg__
.L114:
/* epilogue start */
	.stabn	68,0,176,.LM139-.LFBB9
.LM139:
	pop r29
	pop r28
	pop r17
	pop r16
	.stabn	68,0,175,.LM140-.LFBB9
.LM140:
	jmp refresh
.L107:
/* epilogue start */
	.stabn	68,0,176,.LM141-.LFBB9
.LM141:
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	ApuWrite, .-ApuWrite
	.stabs	"r:r(10,1)",64,0,137,18
	.stabn	192,0,0,.LFBB9-.LFBB9
	.stabs	"i:r(10,1)",64,0,140,29
	.stabs	"p:r(0,57)=*(0,52)",64,0,140,16
	.stabn	192,0,0,.LBB107-.LFBB9
	.stabn	224,0,0,.LBE107-.LFBB9
	.stabs	"d:r(10,3)",64,0,47,18
	.stabn	192,0,0,.LBB110-.LFBB9
	.stabn	224,0,0,.LBE110-.LFBB9
	.stabs	"s:r(10,1)",64,0,50,24
	.stabn	192,0,0,.LBB112-.LFBB9
	.stabn	224,0,0,.LBE112-.LFBB9
	.stabs	"d:r(10,3)",64,0,47,18
	.stabn	192,0,0,.LBB114-.LFBB9
	.stabn	224,0,0,.LBE114-.LFBB9
	.stabs	"s:r(10,1)",64,0,50,24
	.stabn	192,0,0,.LBB116-.LFBB9
	.stabn	224,0,0,.LBE116-.LFBB9
	.stabn	224,0,0,.Lscope9-.LFBB9
.Lscope9:
	.stabs	"",36,0,0,.Lscope9-.LFBB9
	.stabd	78,0,0
	.section	.text.Write2A03,"ax",@progbits
	.stabs	"Write2A03:F(0,49)",36,0,177,Write2A03
	.stabs	"addr:P(10,3)",64,0,177,24
	.stabs	"val:P(10,1)",64,0,177,22
.global	Write2A03
	.type	Write2A03, @function
Write2A03:
	.stabd	46,0,0
	.stabn	68,0,177,.LM142-.LFBB10
.LM142:
.LFBB10:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	.stabn	68,0,177,.LM143-.LFBB10
.LM143:
	jmp ApuWrite
	.size	Write2A03, .-Write2A03
.Lscope10:
	.stabs	"",36,0,0,.Lscope10-.LFBB10
	.stabd	78,0,0
	.section	.progmem.data.d.2294,"a",@progbits
	.type	d.2294, @object
	.size	d.2294, 4
d.2294:
	.byte	32
	.byte	64
	.byte	-128
	.byte	-64
	.section	.progmem.data.steps,"a",@progbits
	.type	steps, @object
	.size	steps, 8
steps:
	.word	7457
	.word	14913
	.word	22371
	.word	-28255
.global	apu_odd
	.section	.noinit,"aw",@nobits
	.type	apu_odd, @object
	.size	apu_odd, 1
apu_odd:
	.zero	1
.global	apu_sequence
	.type	apu_sequence, @object
	.size	apu_sequence, 2
apu_sequence:
	.zero	2
.global	apu_tri_timer
	.type	apu_tri_timer, @object
	.size	apu_tri_timer, 2
apu_tri_timer:
	.zero	2
.global	apu_tri_reload
	.type	apu_tri_reload, @object
	.size	apu_tri_reload, 1
apu_tri_reload:
	.zero	1
.global	apu_tri_linear
	.type	apu_tri_linear, @object
	.size	apu_tri_linear, 1
apu_tri_linear:
	.zero	1
.global	apu_tri_length
	.type	apu_tri_length, @object
	.size	apu_tri_length, 1
apu_tri_length:
	.zero	1
.global	apu_tri_ctrl
	.type	apu_tri_ctrl, @object
	.size	apu_tri_ctrl, 1
apu_tri_ctrl:
	.zero	1
.global	apu_noise
	.type	apu_noise, @object
	.size	apu_noise, 5
apu_noise:
	.zero	5
.global	apu_pulse
	.type	apu_pulse, @object
	.size	apu_pulse, 20
apu_pulse:
	.zero	20
	.section	.progmem.data.noise_reload,"a",@progbits
	.type	noise_reload, @object
	.size	noise_reload, 16
noise_reload:
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	4
	.byte	7
	.byte	9
	.byte	18
	.byte	36
	.section	.progmem.data.noise_amp,"a",@progbits
	.type	noise_amp, @object
	.size	noise_amp, 16
noise_amp:
	.byte	0
	.byte	1
	.byte	3
	.byte	4
	.byte	5
	.byte	7
	.byte	8
	.byte	9
	.byte	10
	.byte	12
	.byte	13
	.byte	14
	.byte	16
	.byte	17
	.byte	18
	.byte	20
	.section	.progmem.data.lengths,"a",@progbits
	.type	lengths, @object
	.size	lengths, 32
lengths:
	.byte	10
	.byte	-2
	.byte	20
	.byte	2
	.byte	40
	.byte	4
	.byte	80
	.byte	6
	.byte	-96
	.byte	8
	.byte	60
	.byte	10
	.byte	14
	.byte	12
	.byte	26
	.byte	14
	.byte	12
	.byte	16
	.byte	24
	.byte	18
	.byte	48
	.byte	20
	.byte	96
	.byte	22
	.byte	-64
	.byte	24
	.byte	72
	.byte	26
	.byte	16
	.byte	28
	.byte	32
	.byte	30
.global	ApuNoiseReload8
	.section	.noinit
	.type	ApuNoiseReload8, @object
	.size	ApuNoiseReload8, 1
ApuNoiseReload8:
	.zero	1
.global	ApuNoiseDivider8
	.type	ApuNoiseDivider8, @object
	.size	ApuNoiseDivider8, 1
ApuNoiseDivider8:
	.zero	1
.global	ApuNoiseGateFrames
	.type	ApuNoiseGateFrames, @object
	.size	ApuNoiseGateFrames, 1
ApuNoiseGateFrames:
	.zero	1
.global	ApuNoiseBaseAmp
	.type	ApuNoiseBaseAmp, @object
	.size	ApuNoiseBaseAmp, 1
ApuNoiseBaseAmp:
	.zero	1
.global	ApuNoiseAmp
	.type	ApuNoiseAmp, @object
	.size	ApuNoiseAmp, 1
ApuNoiseAmp:
	.zero	1
.global	ApuNoiseMode
	.type	ApuNoiseMode, @object
	.size	ApuNoiseMode, 1
ApuNoiseMode:
	.zero	1
.global	ApuNoiseReload
	.type	ApuNoiseReload, @object
	.size	ApuNoiseReload, 2
ApuNoiseReload:
	.zero	2
.global	ApuNoiseDivider
	.type	ApuNoiseDivider, @object
	.size	ApuNoiseDivider, 2
ApuNoiseDivider:
	.zero	2
.global	ApuNoiseLfsr
	.type	ApuNoiseLfsr, @object
	.size	ApuNoiseLfsr, 2
ApuNoiseLfsr:
	.zero	2
.global	ApuTriGateFrames
	.type	ApuTriGateFrames, @object
	.size	ApuTriGateFrames, 1
ApuTriGateFrames:
	.zero	1
.global	ApuTriBaseAmp
	.type	ApuTriBaseAmp, @object
	.size	ApuTriBaseAmp, 1
ApuTriBaseAmp:
	.zero	1
.global	ApuTriAmp
	.type	ApuTriAmp, @object
	.size	ApuTriAmp, 1
ApuTriAmp:
	.zero	1
.global	ApuTriStepHi
	.type	ApuTriStepHi, @object
	.size	ApuTriStepHi, 1
ApuTriStepHi:
	.zero	1
.global	ApuTriStepLo
	.type	ApuTriStepLo, @object
	.size	ApuTriStepLo, 1
ApuTriStepLo:
	.zero	1
.global	ApuTriPhaseHi
	.type	ApuTriPhaseHi, @object
	.size	ApuTriPhaseHi, 1
ApuTriPhaseHi:
	.zero	1
.global	ApuTriPhaseLo
	.type	ApuTriPhaseLo, @object
	.size	ApuTriPhaseLo, 1
ApuTriPhaseLo:
	.zero	1
.global	ApuPulse2DutyLimit
	.type	ApuPulse2DutyLimit, @object
	.size	ApuPulse2DutyLimit, 1
ApuPulse2DutyLimit:
	.zero	1
.global	ApuPulse2Amp
	.type	ApuPulse2Amp, @object
	.size	ApuPulse2Amp, 1
ApuPulse2Amp:
	.zero	1
.global	ApuPulse2StepHi
	.type	ApuPulse2StepHi, @object
	.size	ApuPulse2StepHi, 1
ApuPulse2StepHi:
	.zero	1
.global	ApuPulse2StepLo
	.type	ApuPulse2StepLo, @object
	.size	ApuPulse2StepLo, 1
ApuPulse2StepLo:
	.zero	1
.global	ApuPulse2PhaseHi
	.type	ApuPulse2PhaseHi, @object
	.size	ApuPulse2PhaseHi, 1
ApuPulse2PhaseHi:
	.zero	1
.global	ApuPulse2PhaseLo
	.type	ApuPulse2PhaseLo, @object
	.size	ApuPulse2PhaseLo, 1
ApuPulse2PhaseLo:
	.zero	1
.global	ApuPulse1DutyLimit
	.type	ApuPulse1DutyLimit, @object
	.size	ApuPulse1DutyLimit, 1
ApuPulse1DutyLimit:
	.zero	1
.global	ApuPulse1Amp
	.type	ApuPulse1Amp, @object
	.size	ApuPulse1Amp, 1
ApuPulse1Amp:
	.zero	1
.global	ApuPulse1StepHi
	.type	ApuPulse1StepHi, @object
	.size	ApuPulse1StepHi, 1
ApuPulse1StepHi:
	.zero	1
.global	ApuPulse1StepLo
	.type	ApuPulse1StepLo, @object
	.size	ApuPulse1StepLo, 1
ApuPulse1StepLo:
	.zero	1
.global	ApuPulse1PhaseHi
	.type	ApuPulse1PhaseHi, @object
	.size	ApuPulse1PhaseHi, 1
ApuPulse1PhaseHi:
	.zero	1
.global	ApuPulse1PhaseLo
	.type	ApuPulse1PhaseLo, @object
	.size	ApuPulse1PhaseLo, 1
ApuPulse1PhaseLo:
	.zero	1
.global	ApuStatus
	.type	ApuStatus, @object
	.size	ApuStatus, 1
ApuStatus:
	.zero	1
.global	ApuLastSample
	.type	ApuLastSample, @object
	.size	ApuLastSample, 1
ApuLastSample:
	.zero	1
	.stabs	"lengths:S(0,58)=ar(10,17);0;31;(0,59)=k(10,1)",38,0,26,lengths
	.stabs	"noise_amp:S(0,60)=ar(10,17);0;15;(0,59)",38,0,29,noise_amp
	.stabs	"noise_reload:S(0,60)",38,0,30,noise_reload
	.stabs	"steps:S(0,61)=ar(10,17);0;3;(0,62)=k(10,3)",38,0,107,steps
	.stabs	"ApuLastSample:G(0,63)=B(10,1)",32,0,15,0
	.stabs	"ApuStatus:G(0,63)",32,0,15,0
	.stabs	"ApuPulse1PhaseLo:G(0,63)",32,0,16,0
	.stabs	"ApuPulse1PhaseHi:G(0,63)",32,0,16,0
	.stabs	"ApuPulse1StepLo:G(0,63)",32,0,16,0
	.stabs	"ApuPulse1StepHi:G(0,63)",32,0,16,0
	.stabs	"ApuPulse1Amp:G(0,63)",32,0,16,0
	.stabs	"ApuPulse1DutyLimit:G(0,63)",32,0,16,0
	.stabs	"ApuPulse2PhaseLo:G(0,63)",32,0,17,0
	.stabs	"ApuPulse2PhaseHi:G(0,63)",32,0,17,0
	.stabs	"ApuPulse2StepLo:G(0,63)",32,0,17,0
	.stabs	"ApuPulse2StepHi:G(0,63)",32,0,17,0
	.stabs	"ApuPulse2Amp:G(0,63)",32,0,17,0
	.stabs	"ApuPulse2DutyLimit:G(0,63)",32,0,17,0
	.stabs	"ApuTriPhaseLo:G(0,63)",32,0,18,0
	.stabs	"ApuTriPhaseHi:G(0,63)",32,0,18,0
	.stabs	"ApuTriStepLo:G(0,63)",32,0,18,0
	.stabs	"ApuTriStepHi:G(0,63)",32,0,18,0
	.stabs	"ApuTriAmp:G(0,63)",32,0,18,0
	.stabs	"ApuTriBaseAmp:G(0,63)",32,0,18,0
	.stabs	"ApuTriGateFrames:G(0,63)",32,0,18,0
	.stabs	"ApuNoiseLfsr:G(0,64)=B(10,3)",32,0,19,0
	.stabs	"ApuNoiseDivider:G(0,64)",32,0,19,0
	.stabs	"ApuNoiseReload:G(0,64)",32,0,19,0
	.stabs	"ApuNoiseMode:G(0,63)",32,0,20,0
	.stabs	"ApuNoiseAmp:G(0,63)",32,0,20,0
	.stabs	"ApuNoiseBaseAmp:G(0,63)",32,0,20,0
	.stabs	"ApuNoiseGateFrames:G(0,63)",32,0,20,0
	.stabs	"ApuNoiseDivider8:G(0,63)",32,0,20,0
	.stabs	"ApuNoiseReload8:G(0,63)",32,0,20,0
	.stabs	"apu_pulse:G(0,65)=ar(10,17);0;1;(0,52)",32,0,40,0
	.stabs	"apu_noise:G(0,50)",32,0,41,0
	.stabs	"apu_tri_ctrl:G(10,1)",32,0,42,0
	.stabs	"apu_tri_length:G(10,1)",32,0,42,0
	.stabs	"apu_tri_linear:G(10,1)",32,0,42,0
	.stabs	"apu_tri_reload:G(10,1)",32,0,42,0
	.stabs	"apu_tri_timer:G(10,3)",32,0,43,0
	.stabs	"apu_sequence:G(10,3)",32,0,106,0
	.stabs	"apu_odd:G(10,1)",32,0,106,0
	.text
	.stabs	"",100,0,0,.Letext0
.Letext0:
	.ident	"GCC: (GNU) 5.4.0"
