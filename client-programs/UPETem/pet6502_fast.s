
/*
 * pet6502_fast.s - UPETem AVR hot-path 6502 burst core
 *
 * This is intentionally a hybrid core. It executes the high-frequency opcode
 * set entirely in AVR assembly while keeping A/X/Y/P/SP/PC and an 8-bit
 * PET-cycle deadline in registers. ROM fetches come straight from flash.
 * External-RAM code can execute from a register-resident L0 instruction line
 * backed by the shared 16x32-byte, 2-way SPI-RAM cache. Any miss or unsupported
 * opcode returns to the complete C NMOS-6502 core without consuming it.
 *
 * ABI:
 *   u8 PetCpuRunAsm(PetCpu *cpu, PetEmu *emu, u8 budget)
 *   r24:r25 = cpu, r22:r23 = emu, r20 = budget
 *   return r24 = cycles remaining in budget
 *
 * The caller never supplies more than 240 PET cycles.  The core stops when
 * fewer than eight cycles remain so no supported instruction can cross the
 * caller's next device/event deadline.  Absolute cpu->cycles is therefore
 * not touched here at all.
 */

	.text
	.global PetCpuRunAsm
	.type PetCpuRunAsm, @function
	.extern pet_rom2
	.extern vram

/* PetCpu byte offsets. Verified from C with compile-time offsetof checks. */
	.equ CPU_A,       0
	.equ CPU_X,       1
	.equ CPU_Y,       2
	.equ CPU_P,       3
	.equ CPU_SP,      4
	.equ CPU_PC_LO,   5
	.equ CPU_PC_HI,   6

/* 6502 status bits. */
	.equ P_C, 0x01
	.equ P_Z, 0x02
	.equ P_I, 0x04
	.equ P_D, 0x08
	.equ P_B, 0x10
	.equ P_1, 0x20
	.equ P_V, 0x40
	.equ P_N, 0x80

/* Register allocation inside the burst:
 * r2:r3   L0 data-line SRAM pointer (call saved)
 * r4:r5   L0 data PET line base (call saved)
 * r6      L0 data line: bits0..4=line+1, bit7=dirty (call saved)
 * r7 mode: 0 ROM flash, 1 cached SPI-RAM instruction line (call saved)
 * r8:r9   L0 instruction-line SRAM pointer (call saved)
 * r10:r11 L0 PET line base (call saved)
 * r12:r13 emu base (call saved)
 * r14:r15 cpu base (call saved)
 * r16:r17 PC       (call saved)
 * r18 A, r19 X, r20 Y, r21 P, r22 SP, r23 budget
 * r24:r27, Z, r0 scratch; r1 remains ABI zero.
 */

.macro SET_NZ reg
	andi r21, 0x7d
	tst \reg
	brne 1f
	ori r21, P_Z
1:
	sbrc \reg, 7
	ori r21, P_N
.endm

.macro ZP_PTR
	movw r30, r12
	add r30, r24
	adc r31, r1
.endm

.macro PUSH_REG reg
	movw r30, r12
	add r30, r22
	adc r31, r1
	inc r31
	st Z, \reg
	dec r22
.endm

.macro PULL_REG reg
	inc r22
	movw r30, r12
	add r30, r22
	adc r31, r1
	inc r31
	ld \reg, Z
.endm

.macro NEXT cyc
	subi r23, \cyc
	rjmp pet6502_loop
.endm

/* Fetch one byte from the selected instruction source and increment PC.
 * SPI mode is prevalidated by the main loop so all operands stay in the
 * current 32-byte cache line. */
pet6502_fetch_byte:
	tst r7
	brne pet6502_fetch_spi
	mov r30, r16
	mov r31, r17
	cpi r31, 0xf0
	brlo 1f
	subi r31, 0xc8
	rjmp 2f
1:
	subi r31, 0xc0
2:
	subi r30, lo8(-(pet_rom2))
	sbci r31, hi8(-(pet_rom2))
	lpm r24, Z
	rjmp pet6502_fetch_inc

pet6502_fetch_spi:
	movw r30, r8
	mov r24, r16
	andi r24, 0x1f
	add r30, r24
	adc r31, r1
	ld r24, Z

pet6502_fetch_inc:
	inc r16
	brne 3f
	inc r17
3:
	ret


/* --------------------------------------------------------------------------
 * L0 data cache / direct memory helpers
 *
 * The shared 16x32-byte cache remains authoritative.  Assembly never performs
 * an SPI transaction itself: an external-RAM miss returns C=0 so the complete
 * C opcode executes, fills/evicts the shared cache, and the next burst can hit.
 * A register-resident data-line pointer avoids tag probes on repeated accesses.
 * Dirty state is accumulated in r6 and committed to cache_dirty_mask only when
 * the L0 line changes or the burst exits.
 * -------------------------------------------------------------------------- */

pet6502_data_commit_dirty:
	sbrs r6, 7
	ret
	mov r24, r6
	andi r24, 0x1f
	dec r24			/* line 0..15 */
	ldi r25, 1
	cpi r24, 8
	brlo 2f
	subi r24, 8
	/* high byte of cache_dirty_mask */
	movw r30, r12
	subi r30, lo8(-(1553))
	sbci r31, hi8(-(1553))
	rjmp 3f
2:
	/* low byte of cache_dirty_mask */
	movw r30, r12
	subi r30, lo8(-(1552))
	sbci r31, hi8(-(1552))
3:
	tst r24
	breq 5f
4:
	lsl r25
	dec r24
	brne 4b
5:
	ld r0, Z
	or r0, r25
	st Z, r0
	ldi r24, 0x7f
	and r6, r24
	ret

/* Locate an external-RAM byte already resident in the shared cache.
 * in: r26:r27 PET address. out: Z byte pointer, C=1 hit; C=0 miss.
 * r6 caches line+1 and dirty state; r2:r3/r4:r5 cache pointer/base. */
pet6502_data_ext_ptr:
	mov r24, r6
	andi r24, 0x1f
	breq 2f
	cp r27, r5
	brne 1f
	mov r24, r26
	andi r24, 0xe0
	cp r24, r4
	breq pet6502_data_ext_l0_hit
1:
	rcall pet6502_data_commit_dirty
2:
	/* set=(addr>>5)&7, tag=addr high|$80 */
	mov r24, r26
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	andi r24, 0x07
	mov r25, r27
	ori r25, 0x80

	/* cache_tag = emu + 1536 */
	movw r30, r12
	add r30, r24
	adc r31, r1
	subi r31, 0xfa
	ld r0, Z
	cp r0, r25
	breq 3f
	adiw r30, 8
	ld r0, Z
	cp r0, r25
	breq 4f
	clc
	ret
3:
	mov r25, r24		/* line=set */
	rjmp 5f
4:
	mov r25, r24
	subi r25, 0xf8		/* line=set+8 */
5:
	/* record line+1, clean */
	mov r6, r25
	inc r6
	mov r24, r26
	andi r24, 0xe0
	mov r4, r24
	mov r5, r27

	/* data pointer = emu + 1024 + line*32 */
	mov r24, r25
	clr r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	add r24, r12
	adc r25, r13
	subi r25, 0xfc
	movw r2, r24

pet6502_data_ext_l0_hit:
	movw r30, r2
	mov r24, r26
	andi r24, 0x1f
	add r30, r24
	adc r31, r1
	sec
	ret

/* Read PET memory. C=0 means the instruction must fall back to C (SPI miss or
 * PET I/O); otherwise r24 is the byte.  Assembly eligibility guarantees a
 * full 32K PET, so $0400-$7FFF is always RAM here. */
pet6502_data_read:
	cpi r27, 0x04
	brsh 1f
	movw r30, r12
	add r30, r26
	adc r31, r27
	ld r24, Z
	sec
	ret
1:
	cpi r27, 0x80
	brsh 2f
	rcall pet6502_data_ext_ptr
	brcc 9f
	ld r24, Z
	sec
9:
	ret
2:
	cpi r27, 0x84
	brsh 3f
	/* $8000-$83FF -> vram[addr-$8000] */
	ldi r30, lo8(vram)
	ldi r31, hi8(vram)
	add r30, r26
	adc r31, r1
	mov r24, r27
	andi r24, 0x03
	add r31, r24
	ld r24, Z
	sec
	ret
3:
	cpi r27, 0xc0
	brlo 8f
	cpi r27, 0xe8
	brlo 4f
	cpi r27, 0xf0
	brsh 4f
	/* $E800-$EFFF: synchronized PET I/O must execute through C. */
	clc
	ret
4:
	/* ROM is split around the $E800-$EFFF I/O hole. */
	mov r30, r26
	mov r31, r27
	cpi r31, 0xf0
	brlo 5f
	subi r31, 0xc8
	rjmp 6f
5:
	subi r31, 0xc0
6:
	subi r30, lo8(-(pet_rom2))
	sbci r31, hi8(-(pet_rom2))
	lpm r24, Z
	sec
	ret
8:
	ldi r24, 0x55
	sec
	ret

/* Write PET memory. C=0 requests C fallback on SPI miss or PET I/O. ROM and
 * unmapped writes are ignored exactly like PetWrite(). */
pet6502_data_write:
	cpi r27, 0x04
	brsh 1f
	movw r30, r12
	add r30, r26
	adc r31, r27
	st Z, r24
	sec
	ret
1:
	cpi r27, 0x80
	brsh 2f
	push r24
	rcall pet6502_data_ext_ptr
	brcc 9f
	pop r24
	st Z, r24
	ldi r25, 0x80
	or r6, r25		/* defer dirty-mask update until switch/exit */
	sec
	ret
9:
	pop r24
	clc
	ret
2:
	cpi r27, 0x84
	brsh 3f
	ldi r30, lo8(vram)
	ldi r31, hi8(vram)
	add r30, r26
	adc r31, r1
	mov r25, r27
	andi r25, 0x03
	add r31, r25
	st Z, r24
	sec
	ret
3:
	cpi r27, 0xe8
	brlo 8f
	cpi r27, 0xf0
	brsh 8f
	clc
	ret
8:
	sec			/* ROM/unmapped write ignored */
	ret

PetCpuRunAsm:
	push r2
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

	movw r14, r24		/* cpu */
	movw r12, r22		/* emu / fast_ram base */
	mov r23, r20		/* remaining PET-cycle budget */
	clr r6			/* no L0 data line yet */

	movw r30, r14
	ldd r18, Z+CPU_A
	ldd r19, Z+CPU_X
	ldd r20, Z+CPU_Y
	ldd r21, Z+CPU_P
	ldd r22, Z+CPU_SP
	ldd r16, Z+CPU_PC_LO
	ldd r17, Z+CPU_PC_HI

	/* Select the instruction source once per burst. */
	cpi r17, 0xc0
	brlo 9f
	rjmp pet6502_mode_rom_check
9:
	cpi r17, 0x04
	brsh 1f
	rjmp pet6502_exit
1:
	cpi r17, 0x80
	brlo 2f
	rjmp pet6502_exit
2:

	/* set = (PC >> 5) & 7, tag = PC high | $80 */
	mov r24, r16
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	andi r24, 0x07
	mov r25, r17
	ori r25, 0x80

	/* cache_tag starts at emu+$0600. */
	movw r30, r12
	add r30, r24
	adc r31, r1
	subi r31, 0xfa
	ld r26, Z
	cp r26, r25
	breq pet6502_cache_way0
	adiw r30, 8
	ld r26, Z
	cp r26, r25
	breq pet6502_cache_way1
	rjmp pet6502_exit

pet6502_cache_way1:
	/* Mirror PetGetCacheLine() LRU: way 1 hit -> way 0 is next victim. */
	mov r26, r24		/* preserve set */
	ldi r27, 1
1:
	tst r26
	breq 2f
	lsl r27
	dec r26
	rjmp 1b
2:
	movw r30, r12
	subi r30, 0xee
	sbci r31, 0xf9
	ld r25, Z
	com r27
	and r25, r27
	st Z, r25
	subi r24, 0xf8		/* line = set + 8 */
	mov r26, r24
	rjmp pet6502_cache_have_line

pet6502_cache_way0:
	/* way 0 hit -> way 1 is next victim. */
	mov r26, r24		/* preserve set */
	ldi r27, 1
1:
	tst r26
	breq 2f
	lsl r27
	dec r26
	rjmp 1b
2:
	movw r30, r12
	subi r30, 0xee
	sbci r31, 0xf9
	ld r25, Z
	or r25, r27
	st Z, r25
	mov r26, r24		/* line = set */

pet6502_cache_have_line:
	/* L0 PET line tag = PC & $FFE0. */
	mov r24, r16
	andi r24, 0xe0
	mov r10, r24
	mov r11, r17

	/* L0 SRAM pointer = emu + $0400 + line*32. */
	mov r24, r26
	clr r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	lsl r24
	rol r25
	add r24, r12
	adc r25, r13
	subi r25, 0xfc
	movw r8, r24
	ldi r24, 1
	mov r7, r24
	rjmp pet6502_loop

pet6502_mode_rom_check:
	cpi r17, 0xe8
	brlo pet6502_mode_rom
	cpi r17, 0xf0
	brsh pet6502_mode_rom
	rjmp pet6502_exit
pet6502_mode_rom:
	clr r7

pet6502_loop:
	/* Reserve enough deadline room for the longest supported opcode. */
	cpi r23, 8
	brsh 1f
	rjmp pet6502_exit
1:

	/* Validate the current instruction source. SPI mode is a one-line L0
	 * cache; stop before the final two bytes so a 3-byte opcode cannot fault
	 * halfway through execution. */
	tst r7
	breq pet6502_loop_rom_check
	cp r17, r11
	brne pet6502_exit_near
	mov r24, r16
	andi r24, 0xe0
	cp r24, r10
	brne pet6502_exit_near
	mov r24, r16
	andi r24, 0x1f
	cpi r24, 30
	brsh pet6502_exit_near
	rjmp pet6502_fetch_dispatch

pet6502_loop_rom_check:
	cpi r17, 0xc0
	brlo pet6502_exit_near
	cpi r17, 0xe8
	brlo pet6502_fetch_dispatch
	cpi r17, 0xf0
	brsh pet6502_fetch_dispatch
pet6502_exit_near:
	rjmp pet6502_exit

pet6502_fetch_dispatch:
	rcall pet6502_fetch_byte
	/* one-word RJMP table, indexed by opcode in r24; IJMP uses word address */
	ldi r30, lo8(pet6502_dispatch)
	ldi r31, hi8(pet6502_dispatch)
	/* text symbols are byte addresses; IJMP consumes a word address */
	lsr r31
	ror r30
	add r30, r24
	adc r31, r1
	ijmp

	.balign 2
pet6502_dispatch:
	rjmp op_unsupported	/* 00 */
	rjmp op_unsupported	/* 01 */
	rjmp op_unsupported	/* 02 */
	rjmp op_unsupported	/* 03 */
	rjmp op_unsupported	/* 04 */
	rjmp op_05	/* 05 */
	rjmp op_06	/* 06 */
	rjmp op_unsupported	/* 07 */
	rjmp op_08	/* 08 */
	rjmp op_09	/* 09 */
	rjmp op_0a	/* 0A */
	rjmp op_unsupported	/* 0B */
	rjmp op_unsupported	/* 0C */
	rjmp op_0d	/* 0D */
	rjmp op_unsupported	/* 0E */
	rjmp op_unsupported	/* 0F */
	rjmp op_10	/* 10 */
	rjmp op_unsupported	/* 11 */
	rjmp op_unsupported	/* 12 */
	rjmp op_unsupported	/* 13 */
	rjmp op_unsupported	/* 14 */
	rjmp op_unsupported	/* 15 */
	rjmp op_unsupported	/* 16 */
	rjmp op_unsupported	/* 17 */
	rjmp op_18	/* 18 */
	rjmp op_19	/* 19 */
	rjmp op_unsupported	/* 1A */
	rjmp op_unsupported	/* 1B */
	rjmp op_unsupported	/* 1C */
	rjmp op_1d	/* 1D */
	rjmp op_unsupported	/* 1E */
	rjmp op_unsupported	/* 1F */
	rjmp op_20	/* 20 */
	rjmp op_unsupported	/* 21 */
	rjmp op_unsupported	/* 22 */
	rjmp op_unsupported	/* 23 */
	rjmp op_24	/* 24 */
	rjmp op_unsupported	/* 25 */
	rjmp op_26	/* 26 */
	rjmp op_unsupported	/* 27 */
	rjmp op_28	/* 28 */
	rjmp op_29	/* 29 */
	rjmp op_2a	/* 2A */
	rjmp op_unsupported	/* 2B */
	rjmp op_2c	/* 2C */
	rjmp op_2d	/* 2D */
	rjmp op_unsupported	/* 2E */
	rjmp op_unsupported	/* 2F */
	rjmp op_30	/* 30 */
	rjmp op_unsupported	/* 31 */
	rjmp op_unsupported	/* 32 */
	rjmp op_unsupported	/* 33 */
	rjmp op_unsupported	/* 34 */
	rjmp op_unsupported	/* 35 */
	rjmp op_unsupported	/* 36 */
	rjmp op_unsupported	/* 37 */
	rjmp op_38	/* 38 */
	rjmp op_39	/* 39 */
	rjmp op_unsupported	/* 3A */
	rjmp op_unsupported	/* 3B */
	rjmp op_unsupported	/* 3C */
	rjmp op_3d	/* 3D */
	rjmp op_unsupported	/* 3E */
	rjmp op_unsupported	/* 3F */
	rjmp op_40	/* 40 */
	rjmp op_unsupported	/* 41 */
	rjmp op_unsupported	/* 42 */
	rjmp op_unsupported	/* 43 */
	rjmp op_unsupported	/* 44 */
	rjmp op_45	/* 45 */
	rjmp op_46	/* 46 */
	rjmp op_unsupported	/* 47 */
	rjmp op_48	/* 48 */
	rjmp op_49	/* 49 */
	rjmp op_4a	/* 4A */
	rjmp op_unsupported	/* 4B */
	rjmp op_4c	/* 4C */
	rjmp op_4d	/* 4D */
	rjmp op_unsupported	/* 4E */
	rjmp op_unsupported	/* 4F */
	rjmp op_50	/* 50 */
	rjmp op_unsupported	/* 51 */
	rjmp op_unsupported	/* 52 */
	rjmp op_unsupported	/* 53 */
	rjmp op_unsupported	/* 54 */
	rjmp op_unsupported	/* 55 */
	rjmp op_unsupported	/* 56 */
	rjmp op_unsupported	/* 57 */
	rjmp op_58	/* 58 */
	rjmp op_59	/* 59 */
	rjmp op_unsupported	/* 5A */
	rjmp op_unsupported	/* 5B */
	rjmp op_unsupported	/* 5C */
	rjmp op_5d	/* 5D */
	rjmp op_unsupported	/* 5E */
	rjmp op_unsupported	/* 5F */
	rjmp op_60	/* 60 */
	rjmp op_unsupported	/* 61 */
	rjmp op_unsupported	/* 62 */
	rjmp op_unsupported	/* 63 */
	rjmp op_unsupported	/* 64 */
	rjmp op_unsupported	/* 65 */
	rjmp op_unsupported	/* 66 */
	rjmp op_unsupported	/* 67 */
	rjmp op_68	/* 68 */
	rjmp op_unsupported	/* 69 */
	rjmp op_unsupported	/* 6A */
	rjmp op_unsupported	/* 6B */
	rjmp op_unsupported	/* 6C */
	rjmp op_unsupported	/* 6D */
	rjmp op_unsupported	/* 6E */
	rjmp op_unsupported	/* 6F */
	rjmp op_70	/* 70 */
	rjmp op_unsupported	/* 71 */
	rjmp op_unsupported	/* 72 */
	rjmp op_unsupported	/* 73 */
	rjmp op_unsupported	/* 74 */
	rjmp op_unsupported	/* 75 */
	rjmp op_unsupported	/* 76 */
	rjmp op_unsupported	/* 77 */
	rjmp op_78	/* 78 */
	rjmp op_unsupported	/* 79 */
	rjmp op_unsupported	/* 7A */
	rjmp op_unsupported	/* 7B */
	rjmp op_unsupported	/* 7C */
	rjmp op_unsupported	/* 7D */
	rjmp op_unsupported	/* 7E */
	rjmp op_unsupported	/* 7F */
	rjmp op_unsupported	/* 80 */
	rjmp op_unsupported	/* 81 */
	rjmp op_unsupported	/* 82 */
	rjmp op_unsupported	/* 83 */
	rjmp op_84	/* 84 */
	rjmp op_85	/* 85 */
	rjmp op_86	/* 86 */
	rjmp op_unsupported	/* 87 */
	rjmp op_88	/* 88 */
	rjmp op_unsupported	/* 89 */
	rjmp op_8a	/* 8A */
	rjmp op_unsupported	/* 8B */
	rjmp op_8c	/* 8C */
	rjmp op_8d	/* 8D */
	rjmp op_8e	/* 8E */
	rjmp op_unsupported	/* 8F */
	rjmp op_90	/* 90 */
	rjmp op_91	/* 91 */
	rjmp op_unsupported	/* 92 */
	rjmp op_unsupported	/* 93 */
	rjmp op_94	/* 94 */
	rjmp op_95	/* 95 */
	rjmp op_96	/* 96 */
	rjmp op_unsupported	/* 97 */
	rjmp op_98	/* 98 */
	rjmp op_99	/* 99 */
	rjmp op_9a	/* 9A */
	rjmp op_unsupported	/* 9B */
	rjmp op_unsupported	/* 9C */
	rjmp op_9d	/* 9D */
	rjmp op_unsupported	/* 9E */
	rjmp op_unsupported	/* 9F */
	rjmp op_a0	/* A0 */
	rjmp op_unsupported	/* A1 */
	rjmp op_a2	/* A2 */
	rjmp op_unsupported	/* A3 */
	rjmp op_a4	/* A4 */
	rjmp op_a5	/* A5 */
	rjmp op_a6	/* A6 */
	rjmp op_unsupported	/* A7 */
	rjmp op_a8	/* A8 */
	rjmp op_a9	/* A9 */
	rjmp op_aa	/* AA */
	rjmp op_unsupported	/* AB */
	rjmp op_ac	/* AC */
	rjmp op_ad	/* AD */
	rjmp op_ae	/* AE */
	rjmp op_unsupported	/* AF */
	rjmp op_b0	/* B0 */
	rjmp op_b1	/* B1 */
	rjmp op_unsupported	/* B2 */
	rjmp op_unsupported	/* B3 */
	rjmp op_b4	/* B4 */
	rjmp op_b5	/* B5 */
	rjmp op_b6	/* B6 */
	rjmp op_unsupported	/* B7 */
	rjmp op_b8	/* B8 */
	rjmp op_b9	/* B9 */
	rjmp op_ba	/* BA */
	rjmp op_unsupported	/* BB */
	rjmp op_bc	/* BC */
	rjmp op_bd	/* BD */
	rjmp op_be	/* BE */
	rjmp op_unsupported	/* BF */
	rjmp op_c0	/* C0 */
	rjmp op_unsupported	/* C1 */
	rjmp op_unsupported	/* C2 */
	rjmp op_unsupported	/* C3 */
	rjmp op_unsupported	/* C4 */
	rjmp op_c5	/* C5 */
	rjmp op_c6	/* C6 */
	rjmp op_unsupported	/* C7 */
	rjmp op_c8	/* C8 */
	rjmp op_c9	/* C9 */
	rjmp op_ca	/* CA */
	rjmp op_unsupported	/* CB */
	rjmp op_cc	/* CC */
	rjmp op_cd	/* CD */
	rjmp op_ce	/* CE */
	rjmp op_unsupported	/* CF */
	rjmp op_d0	/* D0 */
	rjmp op_unsupported	/* D1 */
	rjmp op_unsupported	/* D2 */
	rjmp op_unsupported	/* D3 */
	rjmp op_unsupported	/* D4 */
	rjmp op_d5	/* D5 */
	rjmp op_unsupported	/* D6 */
	rjmp op_unsupported	/* D7 */
	rjmp op_d8	/* D8 */
	rjmp op_d9	/* D9 */
	rjmp op_unsupported	/* DA */
	rjmp op_unsupported	/* DB */
	rjmp op_unsupported	/* DC */
	rjmp op_dd	/* DD */
	rjmp op_unsupported	/* DE */
	rjmp op_unsupported	/* DF */
	rjmp op_e0	/* E0 */
	rjmp op_unsupported	/* E1 */
	rjmp op_unsupported	/* E2 */
	rjmp op_unsupported	/* E3 */
	rjmp op_unsupported	/* E4 */
	rjmp op_unsupported	/* E5 */
	rjmp op_e6	/* E6 */
	rjmp op_unsupported	/* E7 */
	rjmp op_e8	/* E8 */
	rjmp op_unsupported	/* E9 */
	rjmp op_ea	/* EA */
	rjmp op_unsupported	/* EB */
	rjmp op_ec	/* EC */
	rjmp op_unsupported	/* ED */
	rjmp op_ee	/* EE */
	rjmp op_unsupported	/* EF */
	rjmp op_f0	/* F0 */
	rjmp op_unsupported	/* F1 */
	rjmp op_unsupported	/* F2 */
	rjmp op_unsupported	/* F3 */
	rjmp op_unsupported	/* F4 */
	rjmp op_unsupported	/* F5 */
	rjmp op_unsupported	/* F6 */
	rjmp op_unsupported	/* F7 */
	rjmp op_f8	/* F8 */
	rjmp op_unsupported	/* F9 */
	rjmp op_unsupported	/* FA */
	rjmp op_unsupported	/* FB */
	rjmp op_unsupported	/* FC */
	rjmp op_unsupported	/* FD */
	rjmp op_unsupported	/* FE */
	rjmp op_unsupported	/* FF */

/* Unsupported opcode: undo the opcode fetch so the C core sees it intact. */
op_unsupported:
	subi r16, 1
	sbci r17, 0
	rjmp pet6502_exit

/* ---- hot zero-page / immediate / register opcode set ------------------ */
op_05: /* ORA zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r24, Z
	or r18, r24
	SET_NZ r18
	NEXT 3

op_06: /* ASL zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r25, Z
	andi r21, 0xfe
	sbrc r25, 7
	ori r21, P_C
	lsl r25
	st Z, r25
	SET_NZ r25
	NEXT 5

op_08: /* PHP */
	mov r24, r21
	ori r24, (P_B|P_1)
	PUSH_REG r24
	NEXT 3

op_09: /* ORA # */
	rcall pet6502_fetch_byte
	or r18, r24
	SET_NZ r18
	NEXT 2

op_0a: /* ASL A */
	andi r21, 0xfe
	sbrc r18, 7
	ori r21, P_C
	lsl r18
	SET_NZ r18
	NEXT 2

op_10: /* BPL */
	rcall pet6502_fetch_byte
	sbrs r21, 7
	rjmp pet_branch_taken
	NEXT 2

op_18: /* CLC */
	andi r21, 0xfe
	NEXT 2

op_20: /* JSR abs */
	rcall pet6502_fetch_byte
	mov r26, r24
	rcall pet6502_fetch_byte
	mov r27, r24
	mov r24, r16
	mov r25, r17
	subi r24, 1
	sbci r25, 0
	PUSH_REG r25
	PUSH_REG r24
	movw r16, r26
#if (PET_RUNTIME_D64_TRAP != 0)
	subi r23, 6
	cpi r17, 0xf3
	brne 1f
	cpi r16, 0x22
	brne 1f
	rjmp pet6502_exit
1:
	rjmp pet6502_loop
#else
	NEXT 6
#endif

op_24: /* BIT zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r24, Z
	andi r21, 0x3d		/* clear N,V,Z */
	mov r25, r18
	and r25, r24
	brne 1f
	ori r21, P_Z
1:
	sbrc r24, 6
	ori r21, P_V
	sbrc r24, 7
	ori r21, P_N
	NEXT 3

op_26: /* ROL zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r25, Z
	mov r26, r21
	andi r21, 0xfe
	lsl r25
	sbrc r26, 0
	ori r25, 1
	/* LSL put original bit7 in AVR C; ORI does not alter AVR carry. */
	brcc 1f
	ori r21, P_C
1:
	st Z, r25
	SET_NZ r25
	NEXT 5

op_28: /* PLP */
	PULL_REG r21
	ori r21, P_1
	NEXT 4

op_29: /* AND # */
	rcall pet6502_fetch_byte
	and r18, r24
	SET_NZ r18
	NEXT 2

op_2a: /* ROL A */
	mov r24, r21
	andi r21, 0xfe
	lsl r18
	brcc 1f
	ori r21, P_C
1:
	sbrc r24, 0
	ori r18, 1
	SET_NZ r18
	NEXT 2

op_30: /* BMI */
	rcall pet6502_fetch_byte
	sbrc r21, 7
	rjmp pet_branch_taken
	NEXT 2

op_38: /* SEC */
	ori r21, P_C
	NEXT 2

op_40: /* RTI */
	PULL_REG r21
	ori r21, P_1
	PULL_REG r16
	PULL_REG r17
	NEXT 6

op_45: /* EOR zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r24, Z
	eor r18, r24
	SET_NZ r18
	NEXT 3

op_46: /* LSR zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r25, Z
	andi r21, 0xfe
	sbrc r25, 0
	ori r21, P_C
	lsr r25
	st Z, r25
	SET_NZ r25
	NEXT 5

op_48: /* PHA */
	PUSH_REG r18
	NEXT 3

op_49: /* EOR # */
	rcall pet6502_fetch_byte
	eor r18, r24
	SET_NZ r18
	NEXT 2

op_4a: /* LSR A */
	andi r21, 0xfe
	sbrc r18, 0
	ori r21, P_C
	lsr r18
	SET_NZ r18
	NEXT 2

op_4c: /* JMP abs */
	rcall pet6502_fetch_byte
	mov r26, r24
	rcall pet6502_fetch_byte
	mov r17, r24
	mov r16, r26
	NEXT 3

op_50: /* BVC */
	rcall pet6502_fetch_byte
	sbrs r21, 6
	rjmp pet_branch_taken
	NEXT 2

op_58: /* CLI */
	andi r21, 0xfb
	NEXT 2

op_60: /* RTS */
	PULL_REG r16
	PULL_REG r17
	inc r16
	brne 1f
	inc r17
1:
	NEXT 6

op_68: /* PLA */
	PULL_REG r18
	SET_NZ r18
	NEXT 4

op_70: /* BVS */
	rcall pet6502_fetch_byte
	sbrc r21, 6
	rjmp pet_branch_taken
	NEXT 2

op_78: /* SEI */
	ori r21, P_I
	NEXT 2

op_84: /* STY zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	st Z, r20
	NEXT 3

op_85: /* STA zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	st Z, r18
	NEXT 3

op_86: /* STX zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	st Z, r19
	NEXT 3

op_88: /* DEY */
	dec r20
	SET_NZ r20
	NEXT 2

op_8a: /* TXA */
	mov r18, r19
	SET_NZ r18
	NEXT 2

op_90: /* BCC */
	rcall pet6502_fetch_byte
	sbrs r21, 0
	rjmp pet_branch_taken
	NEXT 2

op_98: /* TYA */
	mov r18, r20
	SET_NZ r18
	NEXT 2

op_9a: /* TXS */
	mov r22, r19
	NEXT 2

op_a0: /* LDY # */
	rcall pet6502_fetch_byte
	mov r20, r24
	SET_NZ r20
	NEXT 2

op_a2: /* LDX # */
	rcall pet6502_fetch_byte
	mov r19, r24
	SET_NZ r19
	NEXT 2

op_a4: /* LDY zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r20, Z
	SET_NZ r20
	NEXT 3

op_a5: /* LDA zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r18, Z
	SET_NZ r18
	NEXT 3

op_a6: /* LDX zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r19, Z
	SET_NZ r19
	NEXT 3

op_a8: /* TAY */
	mov r20, r18
	SET_NZ r20
	NEXT 2

op_a9: /* LDA # */
	rcall pet6502_fetch_byte
	mov r18, r24
	SET_NZ r18
	NEXT 2

op_aa: /* TAX */
	mov r19, r18
	SET_NZ r19
	NEXT 2

op_b0: /* BCS */
	rcall pet6502_fetch_byte
	sbrc r21, 0
	rjmp pet_branch_taken
	NEXT 2

op_b8: /* CLV */
	andi r21, 0xbf
	NEXT 2

op_ba: /* TSX */
	mov r19, r22
	SET_NZ r19
	NEXT 2

op_c0: /* CPY # */
	rcall pet6502_fetch_byte
	mov r25, r20
	rjmp pet_compare_common

op_c6: /* DEC zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r25, Z
	dec r25
	st Z, r25
	SET_NZ r25
	NEXT 5

op_c8: /* INY */
	inc r20
	SET_NZ r20
	NEXT 2

op_c9: /* CMP # */
	rcall pet6502_fetch_byte
	mov r25, r18
	rjmp pet_compare_common

op_ca: /* DEX */
	dec r19
	SET_NZ r19
	NEXT 2

op_d0: /* BNE */
	rcall pet6502_fetch_byte
	sbrs r21, 1
	rjmp pet_branch_taken
	NEXT 2

op_d8: /* CLD */
	andi r21, 0xf7
	NEXT 2

op_e0: /* CPX # */
	rcall pet6502_fetch_byte
	mov r25, r19
	/* fall through */
pet_compare_common:
	andi r21, 0x7c		/* clear C,Z,N */
	cp r25, r24
	brlo 1f
	ori r21, P_C
1:
	sub r25, r24
	brne 2f
	ori r21, P_Z
2:
	sbrc r25, 7
	ori r21, P_N
	NEXT 2

op_e6: /* INC zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r25, Z
	inc r25
	st Z, r25
	SET_NZ r25
	NEXT 5

op_e8: /* INX */
	inc r19
	SET_NZ r19
	NEXT 2

op_ea: /* NOP */
	NEXT 2

op_f0: /* BEQ */
	rcall pet6502_fetch_byte
	sbrc r21, 1
	rjmp pet_branch_taken
	NEXT 2

op_f8: /* SED */
	ori r21, P_D
	NEXT 2


/* ---- direct absolute/indexed and L0-data-cache opcodes ------------------ */

.macro FETCH_ABS_ADDR
	rcall pet6502_fetch_byte
	mov r26, r24
	rcall pet6502_fetch_byte
	mov r27, r24
.endm

.macro REWIND3_EXIT
	subi r16, 3
	sbci r17, 0
	rjmp pet6502_exit
.endm

.macro READ_ABS_LOGIC opname, alu, cycles
\opname:
	FETCH_ABS_ADDR
	rcall pet6502_data_read
	brcs 1f
	REWIND3_EXIT
1:
	\alu r18, r24
	SET_NZ r18
	NEXT \cycles
.endm

READ_ABS_LOGIC op_0d, or, 4
READ_ABS_LOGIC op_2d, and, 4
READ_ABS_LOGIC op_4d, eor, 4

/* abs indexed read helpers preserve page-cross in r0 (0/1). */
.macro FETCH_ABS_INDEX idx
	FETCH_ABS_ADDR
	clr r0
	mov r25, r26
	add r26, \idx
	adc r27, r1
	cp r26, r25
	brsh 1f
	ldi r25, 1
	mov r0, r25
1:
.endm

.macro READ_INDEX_LOGIC opname, idx, alu
\opname:
	FETCH_ABS_INDEX \idx
	push r0
	rcall pet6502_data_read
	pop r0
	brcs 1f
	REWIND3_EXIT
1:
	\alu r18, r24
	SET_NZ r18
	subi r23, 4
	sub r23, r0
	rjmp pet6502_loop
.endm

READ_INDEX_LOGIC op_19, r20, or
READ_INDEX_LOGIC op_1d, r19, or
READ_INDEX_LOGIC op_39, r20, and
READ_INDEX_LOGIC op_3d, r19, and
READ_INDEX_LOGIC op_59, r20, eor
READ_INDEX_LOGIC op_5d, r19, eor

op_2c: /* BIT abs */
	FETCH_ABS_ADDR
	rcall pet6502_data_read
	brcs 1f
	REWIND3_EXIT
1:
	andi r21, 0x3d
	mov r25, r18
	and r25, r24
	brne 2f
	ori r21, P_Z
2:
	sbrc r24, 6
	ori r21, P_V
	sbrc r24, 7
	ori r21, P_N
	NEXT 4

.macro STORE_ABS opname, reg, cycles
\opname:
	FETCH_ABS_ADDR
	mov r24, \reg
	rcall pet6502_data_write
	brcs 1f
	REWIND3_EXIT
1:
	NEXT \cycles
.endm
STORE_ABS op_8c, r20, 4
STORE_ABS op_8d, r18, 4
STORE_ABS op_8e, r19, 4

.macro STORE_INDEX opname, idx, reg
\opname:
	FETCH_ABS_ADDR
	add r26, \idx
	adc r27, r1
	mov r24, \reg
	rcall pet6502_data_write
	brcs 1f
	REWIND3_EXIT
1:
	NEXT 5
.endm
STORE_INDEX op_99, r20, r18
STORE_INDEX op_9d, r19, r18

/* Indexed zero-page stores/loads never leave AVR SRAM. */
op_94: /* STY zp,X */
	rcall pet6502_fetch_byte
	add r24, r19
	ZP_PTR
	st Z, r20
	NEXT 4
op_95: /* STA zp,X */
	rcall pet6502_fetch_byte
	add r24, r19
	ZP_PTR
	st Z, r18
	NEXT 4
op_96: /* STX zp,Y */
	rcall pet6502_fetch_byte
	add r24, r20
	ZP_PTR
	st Z, r19
	NEXT 4

op_b4: /* LDY zp,X */
	rcall pet6502_fetch_byte
	add r24, r19
	ZP_PTR
	ld r20, Z
	SET_NZ r20
	NEXT 4
op_b5: /* LDA zp,X */
	rcall pet6502_fetch_byte
	add r24, r19
	ZP_PTR
	ld r18, Z
	SET_NZ r18
	NEXT 4
op_b6: /* LDX zp,Y */
	rcall pet6502_fetch_byte
	add r24, r20
	ZP_PTR
	ld r19, Z
	SET_NZ r19
	NEXT 4

.macro LOAD_ABS opname, reg
\opname:
	FETCH_ABS_ADDR
	rcall pet6502_data_read
	brcs 1f
	REWIND3_EXIT
1:
	mov \reg, r24
	SET_NZ \reg
	NEXT 4
.endm
LOAD_ABS op_ac, r20
LOAD_ABS op_ad, r18
LOAD_ABS op_ae, r19

.macro LOAD_INDEX opname, idx, reg
\opname:
	FETCH_ABS_INDEX \idx
	push r0
	rcall pet6502_data_read
	pop r0
	brcs 1f
	REWIND3_EXIT
1:
	mov \reg, r24
	SET_NZ \reg
	subi r23, 4
	sub r23, r0
	rjmp pet6502_loop
.endm
LOAD_INDEX op_b9, r20, r18
LOAD_INDEX op_bc, r19, r20
LOAD_INDEX op_bd, r19, r18
LOAD_INDEX op_be, r20, r19

/* Build (zp),Y effective address. r0 receives page-cross (0/1). */
.macro FETCH_INDY_ADDR
	rcall pet6502_fetch_byte
	mov r25, r24
	movw r30, r12
	add r30, r25
	adc r31, r1
	ld r26, Z
	inc r25
	movw r30, r12
	add r30, r25
	adc r31, r1
	ld r27, Z
	clr r0
	mov r25, r26
	add r26, r20
	adc r27, r1
	cp r26, r25
	brsh 1f
	ldi r25, 1
	mov r0, r25
1:
.endm

op_b1: /* LDA (zp),Y */
	FETCH_INDY_ADDR
	push r0
	rcall pet6502_data_read
	pop r0
	brcs 1f
	subi r16, 2
	sbci r17, 0
	rjmp pet6502_exit
1:
	mov r18, r24
	SET_NZ r18
	subi r23, 5
	sub r23, r0
	rjmp pet6502_loop

op_91: /* STA (zp),Y */
	FETCH_INDY_ADDR
	mov r24, r18
	rcall pet6502_data_write
	brcs 1f
	subi r16, 2
	sbci r17, 0
	rjmp pet6502_exit
1:
	NEXT 6

/* CMP family. */
.macro CMP_VALUE reg, cyc
	andi r21, 0x7c
	cp \reg, r24
	brlo 1f
	ori r21, P_C
1:
	mov r25, \reg
	sub r25, r24
	brne 2f
	ori r21, P_Z
2:
	sbrc r25, 7
	ori r21, P_N
	NEXT \cyc
.endm

op_c5: /* CMP zp */
	rcall pet6502_fetch_byte
	ZP_PTR
	ld r24, Z
	CMP_VALUE r18, 3
op_d5: /* CMP zp,X */
	rcall pet6502_fetch_byte
	add r24, r19
	ZP_PTR
	ld r24, Z
	CMP_VALUE r18, 4

.macro CMP_ABS opname, reg
\opname:
	FETCH_ABS_ADDR
	rcall pet6502_data_read
	brcs 1f
	REWIND3_EXIT
1:
	CMP_VALUE \reg, 4
.endm
CMP_ABS op_cc, r20
CMP_ABS op_cd, r18
CMP_ABS op_ec, r19

.macro CMP_INDEX opname, idx
\opname:
	FETCH_ABS_INDEX \idx
	push r0
	rcall pet6502_data_read
	pop r0
	brcs 1f
	REWIND3_EXIT
1:
	andi r21, 0x7c
	cp r18, r24
	brlo 2f
	ori r21, P_C
2:
	mov r25, r18
	sub r25, r24
	brne 3f
	ori r21, P_Z
3:
	sbrc r25, 7
	ori r21, P_N
	subi r23, 4
	sub r23, r0
	rjmp pet6502_loop
.endm
CMP_INDEX op_d9, r20
CMP_INDEX op_dd, r19

op_ce: /* DEC abs */
	FETCH_ABS_ADDR
	rcall pet6502_data_read
	brcs 1f
	REWIND3_EXIT
1:
	dec r24
	push r24
	rcall pet6502_data_write
	pop r24
	brcs 2f
	REWIND3_EXIT
2:
	SET_NZ r24
	NEXT 6

op_ee: /* INC abs */
	FETCH_ABS_ADDR
	rcall pet6502_data_read
	brcs 1f
	REWIND3_EXIT
1:
	inc r24
	push r24
	rcall pet6502_data_write
	pop r24
	brcs 2f
	REWIND3_EXIT
2:
	SET_NZ r24
	NEXT 6

/* Common taken-branch path. r24 is signed relative displacement and PC is
 * already the address following it. */
pet_branch_taken:
	mov r25, r17
	sbrc r24, 7
	dec r17
	add r16, r24
	adc r17, r1
	subi r23, 3
	cp r17, r25
	brne 1f
	rjmp pet6502_loop
1:
	subi r23, 1
	rjmp pet6502_loop

pet6502_exit:
	rcall pet6502_data_commit_dirty
	ori r21, P_1
	movw r30, r14
	std Z+CPU_A, r18
	std Z+CPU_X, r19
	std Z+CPU_Y, r20
	std Z+CPU_P, r21
	std Z+CPU_SP, r22
	std Z+CPU_PC_LO, r16
	std Z+CPU_PC_HI, r17
	mov r24, r23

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
	pop r2
	ret

	.size PetCpuRunAsm, .-PetCpuRunAsm
