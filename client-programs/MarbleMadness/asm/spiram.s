
































.global SpiRamInit
.section .text.SpiRamInit
SpiRamInit:
 ; Set up SPI, max speed for SPI RAM.
 ldi r25, (1 << 6) | (1 << 4) ; SPI Master mode
 out ((((0x2C) + 0x20)) - 0x20), r25
 ldi r25, (1 << 0)
 out ((((0x2D) + 0x20)) - 0x20), r25
 sbi ((((0x04) + 0x20)) - 0x20), 7
 sbi ((((0x04) + 0x20)) - 0x20), 5
 sbi ((((0X02) + 0x20)) - 0x20), 4
 sbi ((((0X01) + 0x20)) - 0x20), 4 ; SPI RAM CS pin
 ; Check SPI RAM presence by a quick addressing test.
 ldi r20, 0
 ldi r21, 0
 ldi r19, 0 ; Start address
iwlp:
 movw r22, r20
 mov r24, r19
 call SpiRamWriteU8 ; r20: Address low is written
 subi r20, lo8(-(3989))
 sbci r21, hi8(-(3989)) ; (This is prime)
 sbci r19, 0xFF
 sbrs r19, 1
 rjmp iwlp ; Reaching beyond 128K ends
 ldi r20, 0
 ldi r21, 0
 ldi r19, 0 ; Start address
irlp:
 movw r22, r20
 mov r24, r19
 call SpiRamReadU8
 cpse r24, r20 ; Match?
 rjmp ifail
 subi r20, lo8(-(3989))
 sbci r21, hi8(-(3989)) ; (This is prime)
 sbci r19, 0xFF
 sbrs r19, 1
 rjmp irlp ; Reaching beyond 128K ends
 ldi r24, 1
 ret
ifail:
 ldi r24, 0
 ret
.global SpiRamInitGetSize
.section .text.SpiRamInitGetSize
SpiRamInitGetSize:
 ; Set up SPI, max speed for SPI RAM.
 ldi r25, (1 << 6) | (1 << 4) ; SPI Master mode
 out ((((0x2C) + 0x20)) - 0x20), r25
 ldi r25, (1 << 0)
 out ((((0x2D) + 0x20)) - 0x20), r25
 sbi ((((0x04) + 0x20)) - 0x20), 7
 sbi ((((0x04) + 0x20)) - 0x20), 5
 sbi ((((0X02) + 0x20)) - 0x20), 4
 sbi ((((0X01) + 0x20)) - 0x20), 4 ; SPI RAM CS pin
 ; Write a test value to Address 0, provides a basic sanity check
 ; whether a >=128K (3 byte addressing) SPI RAM chip is installed,
 ; and serves for checking wraparounds later.
 ldi r22, 0
 ldi r23, 0
 ldi r24, 0 ; Address 0
 ldi r20, 0xAF ; Value
 call SpiRamWriteU8
 call SpiRamReadU8 ; Read it back (address remains 0)
 cpi r24, 0xAF
 brne initsizefail
 ; It can now be assumed there is some SPI RAM chip present, find out
 ; its size. Note that r23:r22 remains zero, which are the low 16
 ; address bits passed to SpiRamWriteU8 and SpiRamReadU8.
 ldi r20, 0x50 ; Test value
 ldi r21, 0x01 ; Test address high
initsizeloop:
 mov r24, r21
 call SpiRamWriteU8 ; Write Test Value at Test Address
 ldi r24, 0
 call SpiRamReadU8 ; Read back Address 0
 cpi r24, 0xAF
 brne initsizegot ; Value at Address 0 was overridden, wrapped!
 ldi r24, 0
 mov r19, r20
 ldi r20, 0xAF ; Write 0xAF to Address 0, this is to flush out
 call SpiRamWriteU8 ; any possibly remained value in the chip
 mov r20, r19
 mov r24, r21
 call SpiRamReadU8 ; Read back Test Address
 cp r24, r20
 brne initsizegot ; Test Value is not there, invalid address!
 inc r20 ; Increment Test Value
 lsl r21 ; Multiply Test Address by 2
 brne initsizeloop ; If went past here, would be a 16M chip.
initsizefail:
 movw r24, r22 ; r25:r24 = 0
 ret
initsizegot:
 cpi r21, 0x02 ; 0 or 1 are not accepted sizes (there is no
 brcs initsizefail ; 64K chip having 24 address bits).
 mov r24, r21 ; Size of chip: 128K 256K 512K 1M 2M 4M 8M
 ldi r25, 0
 ret
.global SpiRamReadU8
.global SpiRamReadS8
.section .text.SpiRamReadS8
SpiRamReadS8:
 jmp SpiRamReadU8
.section .text.SpiRamReadU8
SpiRamReadU8:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x03 ; Read from SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send read command
 call spiram_address
 ldi r25, 4 ; ( 5)
 dec r25
 brne .-4 ; (16)
 ldi r25, 0xFF ; (17) Dummy for the read
 out ((((0x2E) + 0x20)) - 0x20), r25
 ldi r25, 5 ; ( 1)
 dec r25
 brne .-4 ; (15)
 ldi r25, 0 ; (16)
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
.global SpiRamWriteU8
.global SpiRamWriteS8
.section .text.SpiRamWriteS8
SpiRamWriteS8:
 jmp SpiRamWriteU8
.section .text.SpiRamWriteU8
SpiRamWriteU8:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x02 ; Write to SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send write command
 call spiram_address
 ldi r25, 4 ; ( 5)
 dec r25
 brne .-4 ; (16)
 nop ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r20
 ldi r25, 5 ; ( 1)
 dec r25
 brne .-4 ; (15)
 rjmp . ; (17) Data certainly clocked out
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
.global SpiRamReadU16
.global SpiRamReadS16
.section .text.SpiRamReadS16
SpiRamReadS16:
 jmp SpiRamReadU16
.section .text.SpiRamReadU16
SpiRamReadU16:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x03 ; Read from SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send read command
 call spiram_address
 ldi r25, 4 ; ( 5)
 dec r25
 brne .-4 ; (16)
 ldi r25, 0xFF ; (17) Dummy for the read
 out ((((0x2E) + 0x20)) - 0x20), r25
 ldi r25, 5 ; ( 1)
 dec r25
 brne .-4 ; (15)
 ldi r25, 0xFF ; (16) Dummy for the read
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 ldi r25, 5 ; ( 1)
 dec r25
 brne .-4 ; (15)
 nop ; (16)
 in r25, ((((0x2E) + 0x20)) - 0x20) ; (17)
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
.global SpiRamWriteU16
.global SpiRamWriteS16
.section .text.SpiRamWriteS16
SpiRamWriteS16:
 jmp SpiRamWriteU16
.section .text.SpiRamWriteU16
SpiRamWriteU16:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x02 ; Write to SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send write command
 call spiram_address
 ldi r25, 2 ; ( 5)
 rcall spiramwriteu16_wxx
 out ((((0x2E) + 0x20)) - 0x20), r20
 rcall spiramwriteu16_w17
 out ((((0x2E) + 0x20)) - 0x20), r21
 rcall spiramwriteu16_w17
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
spiramwriteu16_w17:
 nop
 ldi r25, 3
spiramwriteu16_wxx:
 dec r25
 brne .-4
 ret ; (17) With rcall
.global SpiRamReadU32
.global SpiRamReadS32
.section .text.SpiRamReadS32
SpiRamReadS32:
 jmp SpiRamReadU32
.section .text.SpiRamReadU32
SpiRamReadU32:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x03 ; Read from SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send read command
 call spiram_address
 rcall spiramreadu32_w12
 ldi r25, 0xFF ; (17) Dummy for the read
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramreadu32_w16
 in r22, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramreadu32_w16
 in r23, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramreadu32_w16
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramreadu32_w16
 in r25, ((((0x2E) + 0x20)) - 0x20) ; (17)
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
spiramreadu32_w16:
 rjmp .
 rjmp .
spiramreadu32_w12:
 rjmp .
 lpm r25, Z
 ret ; (16) With rcall
.global SpiRamWriteU32
.global SpiRamWriteS32
.section .text.SpiRamWriteS32
SpiRamWriteS32:
 jmp SpiRamWriteU32
.section .text.SpiRamWriteU32
SpiRamWriteU32:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x02 ; Write to SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send write command
 call spiram_address
 ldi r25, 2 ; ( 5)
 rcall spiramwriteu32_wxx
 out ((((0x2E) + 0x20)) - 0x20), r18
 rcall spiramwriteu32_w17
 out ((((0x2E) + 0x20)) - 0x20), r19
 rcall spiramwriteu32_w17
 out ((((0x2E) + 0x20)) - 0x20), r20
 rcall spiramwriteu32_w17
 out ((((0x2E) + 0x20)) - 0x20), r21
 rcall spiramwriteu32_w17
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
spiramwriteu32_w17:
 nop
 ldi r25, 3
spiramwriteu32_wxx:
 dec r25
 brne .-4
 ret ; (17) With rcall
.global SpiRamReadInto
.section .text.SpiRamReadInto
SpiRamReadInto:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x03 ; Read from SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send read command
 call spiram_address
 ldi r25, 4 ; ( 5)
 dec r25
 brne .-4 ; (16)
 ldi r25, 0xFF ; (17) Dummy for the reads
 out ((((0x2E) + 0x20)) - 0x20), r25
 movw r26, r20 ; ( 1)
 nop ; ( 2)
 rjmp . ; ( 4)
spiramri_loop:
 subi r18, 1 ; ( 5)
 sbci r19, 0 ; ( 6)
 breq spiramri_endl ; ( 7 / 8)
 ldi r24, 3
 dec r24
 brne .-4 ; (16)
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25 ; (18 = 0)
 st X+, r24 ; ( 2)
 rjmp spiramri_loop ; ( 4)
spiramri_endl:
 lpm r24, Z ; (11)
 lpm r24, Z ; (14)
 rjmp . ; (16)
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 st X+, r24 ;
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
.global SpiRamWriteFrom
.section .text.SpiRamWriteFrom
SpiRamWriteFrom:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x02 ; Write to SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send write command
 call spiram_address
 movw r26, r20 ; ( 5)
spiramwf_loop:
 ldi r25, 3 ; ( 6)
 dec r25
 brne .-4 ; (14)
 nop ; (15)
 ld r25, X+ ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 subi r18, 1 ; ( 1)
 sbci r19, 0 ; ( 2)
 nop ; ( 3)
 brne spiramwf_loop ; ( 4 / 5)
 ldi r25, 4 ; ( 6)
 dec r25
 brne .-4 ; (17) Data certainly clocked out
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret
.global SpiRamSeqReadStart
.section .text.SpiRamSeqReadStart
SpiRamSeqReadStart:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x03 ; Read from SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send read command
 call spiram_address
 ldi r25, 4 ; ( 5)
 dec r25
 brne .-4 ; (16)
 ldi r25, 0xFF ; (17) Dummy for the read
 out ((((0x2E) + 0x20)) - 0x20), r25
 ret ; ( 4)
.global SpiRamSeqReadU8
.global SpiRamSeqReadS8
.section .text.SpiRamSeqReadS8
SpiRamSeqReadS8:
 jmp SpiRamSeqReadU8
.section .text.SpiRamSeqReadU8
SpiRamSeqReadU8:
 ldi r25, 2 ; ( 9) (assume ret + call before)
 dec r25
 brne .-4 ; (14)
 rjmp . ; (16)
 in r24, ((((0x2E) + 0x20)) - 0x20)
 out ((((0x2E) + 0x20)) - 0x20), r25
 ret ; ( 4)
.global SpiRamSeqReadU16
.global SpiRamSeqReadS16
.section .text.SpiRamSeqReadS16
SpiRamSeqReadS16:
 jmp SpiRamSeqReadU16
.section .text.SpiRamSeqReadU16
SpiRamSeqReadU16:
 ldi r25, 0 ; ( 9) (assume ret + call before)
 rcall spiramsr16_w7 ; (16)
 in r24, ((((0x2E) + 0x20)) - 0x20)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramsr16_w16
 in r25, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 ret ; ( 4)
spiramsr16_w16:
 ldi r25, 3
 dec r25
 brne .-4
spiramsr16_w7:
 ret ; (16) With rcall
.global SpiRamSeqReadU32
.global SpiRamSeqReadS32
.section .text.SpiRamSeqReadS32
SpiRamSeqReadS32:
 jmp SpiRamSeqReadU32
.section .text.SpiRamSeqReadU32
SpiRamSeqReadU32:
 ldi r25, 0 ; ( 9) (assume ret + call before)
 rcall spiramsr32_w7 ; (16)
 in r22, ((((0x2E) + 0x20)) - 0x20)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramsr32_w16
 in r23, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramsr32_w16
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 rcall spiramsr32_w16
 in r25, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 ret ; ( 4)
spiramsr32_w16:
 ldi r25, 3
 dec r25
 brne .-4
spiramsr32_w7:
 ret ; (16) With rcall
.global SpiRamSeqReadInto
.section .text.SpiRamSeqReadInto
SpiRamSeqReadInto:
 movw r26, r24 ; ( 9) (assume ret + call before)
 ldi r25, 0 ; (10)
 rjmp spiramsri_w ; (12)
spiramsri_loop:
 subi r22, 1 ; (15)
 sbci r23, 0 ; (16)
 in r24, ((((0x2E) + 0x20)) - 0x20) ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25 ; (18 = 0)
 st X+, r24 ; ( 2)
 brne .+2 ; ( 3 / 4)
 ret ; ( 7)
 lpm r24, Z ; ( 7)
 lpm r24, Z ; (10)
 rjmp . ; (12)
spiramsri_w:
 rjmp spiramsri_loop ; (14)
.global SpiRamSeqReadEnd
.section .text.SpiRamSeqReadEnd
SpiRamSeqReadEnd:
 ldi r25, 3 ; ( 9) (assume ret + call before)
 dec r25
 brne .-4 ; (17) Last out should be completed at this point
 sbi ((((0X02) + 0x20)) - 0x20), 4 ; Deselect SPI RAM
 ret ; ( 4)
.global SpiRamSeqWriteStart
.section .text.SpiRamSeqWriteStart
SpiRamSeqWriteStart:
 cbi ((((0X02) + 0x20)) - 0x20), 4 ; Select SPI RAM
 ldi r25, 0x02 ; Write to SPI RAM
 out ((((0x2E) + 0x20)) - 0x20), r25 ; Send write command
 nop ; ( 1)
 jmp spiram_address ; ( 4)
.global SpiRamSeqWriteU8
.global SpiRamSeqWriteS8
.section .text.SpiRamSeqWriteS8
SpiRamSeqWriteS8:
 jmp SpiRamSeqWriteU8
.section .text.SpiRamSeqWriteU8
SpiRamSeqWriteU8:
 ldi r25, 3 ; ( 9) (assume ret + call before)
 dec r25
 brne .-4 ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r24
 ret ; ( 4)
.global SpiRamSeqWriteU16
.global SpiRamSeqWriteS16
.section .text.SpiRamSeqWriteS16
SpiRamSeqWriteS16:
 jmp SpiRamSeqWriteU16
.section .text.SpiRamSeqWriteU16
SpiRamSeqWriteU16:
 ldi r23, 3 ; ( 9) (assume ret + call before)
 dec r23
 brne .-4 ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r24
 ldi r23, 5
 dec r23
 brne .-4 ; (15)
 rjmp . ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r25
 ret ; ( 4)
.global SpiRamSeqWriteU32
.global SpiRamSeqWriteS32
.section .text.SpiRamSeqWriteS32
SpiRamSeqWriteS32:
 jmp SpiRamSeqWriteU32
.section .text.SpiRamSeqWriteU32
SpiRamSeqWriteU32:
 nop ; ( 9) (assume ret + call before)
 rcall spiramsw32_w8
 out ((((0x2E) + 0x20)) - 0x20), r22
 rcall spiramsw32_w17
 out ((((0x2E) + 0x20)) - 0x20), r23
 rcall spiramsw32_w17
 out ((((0x2E) + 0x20)) - 0x20), r24
 rcall spiramsw32_w17
 out ((((0x2E) + 0x20)) - 0x20), r25
 ret ; ( 4)
spiramsw32_w17:
 ldi r21, 3
 dec r21
 brne .-4
spiramsw32_w8:
 nop
 ret ; (17) With rcall
.global SpiRamSeqWriteFrom
.section .text.SpiRamSeqWriteFrom
SpiRamSeqWriteFrom:
 movw r26, r24 ; ( 9) (assume ret + call before)
 rjmp . ; (11)
 rjmp spiramswf_w ; (13)
spiramswf_loop:
 subi r22, 1 ; (14)
 sbci r23, 0 ; (15)
 ld r24, X+ ; (17)
 out ((((0x2E) + 0x20)) - 0x20), r24 ; (18 = 0)
 brne .+2 ; ( 1 / 2)
 ret ; ( 5)
 ldi r24, 3 ; ( 3)
 dec r24
 brne .-4 ; (11)
spiramswf_w:
 rjmp spiramswf_loop ; (13)
.global SpiRamSeqWriteEnd
.section .text.SpiRamSeqWriteEnd
SpiRamSeqWriteEnd:
 jmp SpiRamSeqReadEnd
.section .text.spiram_address
spiram_address:
 ldi r25, 2 ; ( 5)
 rcall spiram_address_wxx
 out ((((0x2E) + 0x20)) - 0x20), r24 ; Address bits 16 - 23
 rcall spiram_address_w17
 out ((((0x2E) + 0x20)) - 0x20), r23 ; Address bits 8 - 15
 rcall spiram_address_w17
 out ((((0x2E) + 0x20)) - 0x20), r22 ; Address bits 0 - 7
 ret ; ( 4)
spiram_address_w17:
 nop
 ldi r25, 3
spiram_address_wxx:
 dec r25
 brne .-4
 ret ; (17) With rcall

/* Private draw-frame ABI: Y+13=rows, Y+28..29=logical atlas source,
 * r6:r7=destination row base, r24=output pair phase. r8=stride8/9,r17=kept pairs8/9; skip0.
 * Clobbers r2..27,r30..31; keeps Y/r1/SP. One loaded lookahead byte.
 * Shared real SPI wait routines preserve18/17 cadence; MOSI dummy0 matches
 * the kernel's existing sequential-read API. Caller returns from draw after
 * success, using its own saved-register epilogue.
 */
.section .text.MmStreamMergeEightKnown,"ax",@progbits
.global MmStreamMergeEightKnown
.type MmStreamMergeEightKnown,@function
MmStreamMergeEightKnown:
    mov r3,r8
    sub r3,r17
    mov r2,r17
    movw r26,r6
    add r26,r24
    adc r27,r1
    movw r6,r26
    mov r4,r24
    mov r17,r24
    ldd r5,Y+13
    ldd r22,Y+28
    ldd r23,Y+29
    subi r23,-123
    ldi r24,1
    cbi 2,4
    ldi r25,3
    out 0x2e,r25
    call spiram_address
    ldi r25,2
    rcall spiram_address_wxx
    mov r21,r2
    out 0x2e,r1
    rcall spiram_address_w17
.Lstream_read:
    in r18,0x2e
    out 0x2e,r1
    cpi r18,225
    brlo .Lstream_store
    cpi r18,255
    breq .Lstream_alpha
    ld r19,X
    cpi r19,255
    breq .Lstream_store
    mov r20,r18
    mov r18,r19
    rcall MmBlendPairKnown
    rjmp .Lstream_store
.Lstream_alpha:
    adiw r26,1
    rjmp .Lstream_column
.Lstream_store:
    st X+,r18
.Lstream_column:
    inc r17
    cpi r17,4
    brne .Lstream_advance
    adiw r26,28
    clr r17
.Lstream_advance:
    rjmp .
    rjmp .
    dec r21
    brne .Lstream_read
    tst r3
    breq .Lstream_no_suffix
    nop
    in r18,0x2e
    out 0x2e,r1
.Lstream_no_suffix:
    dec r5
    breq .Lstream_done
    ldi r19,4
    add r6,r19
    adc r7,r1
    movw r26,r6
    mov r17,r4
    mov r21,r2
    ldi r25,1
    rcall spiram_address_wxx
    rjmp .Lstream_read
.Lstream_done:
    rcall spiram_address_w17
    in r18,0x2e
    sbi 2,4
    clr r24
    ret
.size MmStreamMergeEightKnown,.-MmStreamMergeEightKnown
