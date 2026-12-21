/* SFA2 read-only SD transport, hand-written AVR ABI, GPL-3.0-or-later.
 * Protocol follows ChaN's Petit FatFs driver used by the C reference.
 * All SPI waits are interruptible. Video never borrows SPI while walk_busy
 * is set; the existing 2048-byte raster guard precedes each sector attempt.
 * SPI RAM can leave SPIF set: every command clears status/data first.
 */
#include <avr/io.h>
#define SD_CMD0 64
#define SD_CMD1 65
#define SD_CMD8 72
#define SD_CMD16 80
#define SD_CMD17 81
#define SD_CMD55 119
#define SD_CMD58 122
#define SD_ACMD41 233
#define CT_MMC 1
#define CT_SD1 2
#define CT_SD2 4
#define CT_BLOCK 8
.section .bss.CardType,"aw",@nobits
.global CardType
.type CardType,@object
CardType: .space 1
.size CardType,1

/* Blocking loaders borrow bounds[512,1024) for one metadata sector.
 * State 0 releases the buffer, 1 owns it but has no valid sector, 2 is valid.
 * IntroPlay and every loader exit release ownership before bounds is reused.
 * Only foreground code accesses this state; the ISR never owns this buffer. */
.section .bss.sd_cache,"aw",@nobits
.global sd_cache_state,sd_cache_lba
sd_cache_state: .space 1
sd_cache_lba: .space 4
.section .text.SdCacheBegin,"ax",@progbits
.global SdCacheBegin
.type SdCacheBegin,@function
SdCacheBegin:
    ldi r18,1
    sts sd_cache_state,r18
    ret
.size SdCacheBegin,.-SdCacheBegin
.section .text.SdCacheEnd,"ax",@progbits
.global SdCacheEnd
.type SdCacheEnd,@function
SdCacheEnd:
    sts sd_cache_state,r1
    ret
.size SdCacheEnd,.-SdCacheEnd

/* Private receive convention: only r0/r24 and arithmetic flags may change.
 * The hardware SPIF poll works at both initialization and full SPI speed. */
.section .text.SdReceive,"ax",@progbits
.type SdReceive,@function
SdReceive:
    ldi r24,255
    out _SFR_IO_ADDR(SPDR),r24
1:  in r0,_SFR_IO_ADDR(SPSR)
    sbrs r0,SPIF
    rjmp 1b
    in r24,_SFR_IO_ADDR(SPDR)
    ret
.size SdReceive,.-SdReceive

.section .text.xmit_spi,"ax",@progbits
.global xmit_spi
.type xmit_spi,@function
xmit_spi:
    out _SFR_IO_ADDR(SPDR),r24
1:  in r0,_SFR_IO_ADDR(SPSR)
    sbrs r0,SPIF
    rjmp 1b
    ret
.size xmit_spi,.-xmit_spi

/* Send a plain command. cmd=r24, argument LE32=r20..r23.
 * Scratch r0/r18/r19/r24; preserves the argument and every callee-save.
 * The fast normal-command path has no saved registers or recursion. */
.section .text.send_cmd,"ax",@progbits
.global send_cmd
.type send_cmd,@function
send_cmd:
    in r0,_SFR_IO_ADDR(SPSR)
    in r0,_SFR_IO_ADDR(SPDR)
    sbrs r24,7
    rjmp SdCommand
    push r12
    push r13
    push r14
    push r15
    push r17
    movw r12,r20
    movw r14,r22
    andi r24,127
    mov r17,r24
    clr r20
    clr r21
    clr r22
    clr r23
    ldi r24,SD_CMD55
    rcall SdCommand
    cpi r24,2
    brsh .Lcommand_return
    movw r20,r12
    movw r22,r14
    mov r24,r17
    pop r17
    pop r15
    pop r14
    pop r13
    pop r12
    rjmp SdCommand
.Lcommand_return:
    pop r17
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size send_cmd,.-send_cmd

.section .text.SdCommand,"ax",@progbits
.type SdCommand,@function
SdCommand:
    mov r19,r24
    sbi _SFR_IO_ADDR(PORTD),PD6
    rcall SdReceive
    cbi _SFR_IO_ADDR(PORTD),PD6
    rcall SdReceive
    mov r24,r19
    rcall xmit_spi
    mov r24,r23
    rcall xmit_spi
    mov r24,r22
    rcall xmit_spi
    mov r24,r21
    rcall xmit_spi
    mov r24,r20
    rcall xmit_spi
    ldi r24,1
    cpi r19,SD_CMD0
    brne 1f
    ldi r24,149
1:  cpi r19,SD_CMD8
    brne 1f
    ldi r24,135
1:  rcall xmit_spi
    ldi r18,10
1:  rcall SdReceive
    sbrs r24,7
    ret
    dec r18
    brne 1b
    ret
.size SdCommand,.-SdCommand

.macro ZERO_ARGUMENT
    clr r20
    clr r21
    clr r22
    clr r23
.endm
.macro COMMAND op
    ldi r24,\op
    rcall send_cmd
.endm

.section .text.disk_initialize,"ax",@progbits
.global disk_initialize
.type disk_initialize,@function
/* r16 dummy count/legacy command, r17 type, Y retry count. No OCR array. */
disk_initialize:
    /* Remounting must never reuse metadata from the previous card state. */
    lds r18,sd_cache_state
    tst r18
    breq 991f
    ldi r18,1
    sts sd_cache_state,r18
991:
    push r16
    push r17
    push r28
    push r29
    sbi _SFR_IO_ADDR(PORTB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB7
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(DDRD),PD6
    ldi r24,(1<<MSTR)|(1<<SPE)|(1<<SPR1)|(1<<SPR0)
    out _SFR_IO_ADDR(SPCR),r24
    out _SFR_IO_ADDR(SPSR),r1
    /* A remount can follow a fixed-cycle SPI RAM transfer. Clear its old
     * completion flag before clocking the first initialization byte too. */
    in r0,_SFR_IO_ADDR(SPSR)
    in r0,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTD),PD6
    ldi r16,100
1:  rcall SdReceive
    dec r16
    brne 1b
    clr r17
    ZERO_ARGUMENT
    COMMAND SD_CMD0
    cpi r24,1
    breq 1f
    rjmp .Linit_finish
1:  ldi r20,0xaa
    ldi r21,1
    clr r22
    clr r23
    COMMAND SD_CMD8
    cpi r24,1
    brne .Linit_legacy
    rcall SdReceive
    rcall SdReceive
    rcall SdReceive
    mov r18,r24
    rcall SdReceive
    cpi r18,1
    breq 1f
    rjmp .Linit_finish
1:  cpi r24,0xaa
    breq 1f
    rjmp .Linit_finish
1:  ldi r28,lo8(10000)
    ldi r29,hi8(10000)
.Linit_sd2_wait:
    ZERO_ARGUMENT
    ldi r23,64
    COMMAND SD_ACMD41
    tst r24
    breq .Linit_sd2_ready
    ldi r24,100
    clr r25
    call WaitUs
    sbiw r28,1
    brne .Linit_sd2_wait
    rjmp .Linit_finish
.Linit_sd2_ready:
    ZERO_ARGUMENT
    COMMAND SD_CMD58
    tst r24
    brne .Linit_finish
    rcall SdReceive
    mov r18,r24
    rcall SdReceive
    rcall SdReceive
    rcall SdReceive
    ldi r17,CT_SD2
    sbrc r18,6
    ori r17,CT_BLOCK
    rjmp .Linit_finish
.Linit_legacy:
    ZERO_ARGUMENT
    COMMAND SD_ACMD41
    ldi r17,CT_SD1
    ldi r16,SD_ACMD41
    cpi r24,2
    brlo 1f
    ldi r17,CT_MMC
    ldi r16,SD_CMD1
1:  ldi r28,lo8(10000)
    ldi r29,hi8(10000)
.Linit_legacy_wait:
    ZERO_ARGUMENT
    mov r24,r16
    rcall send_cmd
    tst r24
    breq .Linit_legacy_ready
    ldi r24,100
    clr r25
    call WaitUs
    sbiw r28,1
    brne .Linit_legacy_wait
    rjmp .Linit_legacy_failed
.Linit_legacy_ready:
    ZERO_ARGUMENT
    ldi r21,2
    COMMAND SD_CMD16
    tst r24
    breq .Linit_finish
.Linit_legacy_failed:
    clr r17
.Linit_finish:
    sts CardType,r17
    sbi _SFR_IO_ADDR(PORTD),PD6
    rcall SdReceive
    ldi r24,(1<<MSTR)|(1<<SPE)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,1
    out _SFR_IO_ADDR(SPSR),r24
    tst r17
    breq 1f
    clr r24
1:  pop r29
    pop r28
    pop r17
    pop r16
    ret
.size disk_initialize,.-disk_initialize

/* Immutable retry arguments: count r9:r8, offset r11:r10, LBA r12..r15,
 * destination Y. ReadAttempt may change only caller-clobbered registers.
 * Every retry reuses the original offset/count/address and destination. */
.section .text.disk_readp,"ax",@progbits
.global disk_readp
.type disk_readp,@function
disk_readp:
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
    movw r8,r16
    movw r10,r18
    movw r12,r20
    movw r14,r22
    movw r28,r24
    clr r17
    lds r18,sd_cache_state
    tst r18
    brne 991f
    rjmp .Lread_uncached
991:
    mov r18,r8
    or r18,r9
    brne 991f
    rjmp .Lread_uncached
991:
    mov r18,r28
    or r18,r29
    brne 991f
    rjmp .Lread_uncached
991:
    /* The cache is private; reject an overlapping destination rather than
     * allowing a read to overwrite a still-valid cached sector. */
    ldi r18,lo8(bounds+1024)
    ldi r19,hi8(bounds+1024)
    cp r28,r18
    cpc r29,r19
    brsh .Lcache_eligible
    movw r18,r28
    add r18,r8
    adc r19,r9
    brcs .Lcache_overlap
    ldi r24,lo8(bounds+512)
    ldi r25,hi8(bounds+512)
    cp r24,r18
    cpc r25,r19
    brsh .Lcache_eligible
.Lcache_overlap:
    ldi r18,1
    sts sd_cache_state,r18
    rjmp .Lread_uncached
.Lcache_eligible:
    /* Full sectors already have a caller-owned buffer. Requests outside
     * one sector retain the existing uncached semantics. */
    mov r18,r9
    cpi r18,2
    brsh .Lread_uncached
    movw r18,r10
    add r18,r8
    adc r19,r9
    brcs .Lread_uncached
    cpi r18,1
    sbci r19,2
    brsh .Lread_uncached
.Lcache_lookup:
    lds r18,sd_cache_state
    cpi r18,2
    brne .Lcache_miss
    lds r18,sd_cache_lba
    cp r18,r12
    lds r18,sd_cache_lba+1
    cpc r18,r13
    lds r18,sd_cache_lba+2
    cpc r18,r14
    lds r18,sd_cache_lba+3
    cpc r18,r15
    breq .Lcache_copy
.Lcache_miss:
    ldi r18,1
    sts sd_cache_state,r18
    /* Preserve the caller's slice while filling a complete cache sector.
     * Reuse the existing retry frame instead of nesting another disk call. */
    ldi r17,1
    push r8
    push r9
    push r10
    push r11
    push r28
    push r29
    clr r8
    ldi r18,2
    mov r9,r18
    clr r10
    clr r11
    ldi r28,lo8(bounds+512)
    ldi r29,hi8(bounds+512)
.Lread_uncached:
    ldi r16,8
.Lread_retry:
    ldi r24,0
    ldi r25,8
    call AudioBusWait
    ldi r18,1
    sts walk_busy,r18
    rcall SdReadAttempt
    sts walk_busy,r1
    tst r24
    breq .Lread_result
    call AudioRefill
    dec r16
    brne .Lread_retry
    ldi r24,1
    clr r25
.Lread_result:
    tst r17
    breq .Lread_done
    pop r29
    pop r28
    pop r11
    pop r10
    pop r9
    pop r8
    tst r24
    brne .Lread_done
    sts sd_cache_lba,r12
    sts sd_cache_lba+1,r13
    sts sd_cache_lba+2,r14
    sts sd_cache_lba+3,r15
    ldi r18,2
    sts sd_cache_state,r18
.Lcache_copy:
    ldi r30,lo8(bounds+512)
    ldi r31,hi8(bounds+512)
    add r30,r10
    adc r31,r11
    movw r26,r28
    movw r24,r8
1:  ld r0,Z+
    st X+,r0
    sbiw r24,1
    brne 1b
.Lread_done:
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
    ret
.size disk_readp,.-disk_readp

.section .text.SdReadAttempt,"ax",@progbits
.type SdReadAttempt,@function
/* Bulk sector loops inline the exchange: avoid a CALL/RET per byte. r21
 * holds the constant dummy byte after the command arguments are consumed. */
.macro SD_FAST_RX
    out _SFR_IO_ADDR(SPDR),r21
.Lsd_fast_wait_\@:
    in r0,_SFR_IO_ADDR(SPSR)
    sbrs r0,SPIF
    rjmp .Lsd_fast_wait_\@
    in r24,_SFR_IO_ADDR(SPDR)
.endm
.macro SD_FAST_TX
    out _SFR_IO_ADDR(SPDR),r24
.Lsd_fast_tx_wait_\@:
    in r0,_SFR_IO_ADDR(SPSR)
    sbrs r0,SPIF
    rjmp .Lsd_fast_tx_wait_\@
.endm
SdReadAttempt:
    movw r20,r12
    movw r22,r14
    lds r24,CardType
    sbrc r24,3
    rjmp .Lread_address_ready
    /* 32-bit wrapping LBA<<9, retaining only its three low source bytes. */
    clr r20
    mov r21,r12
    mov r22,r13
    mov r23,r14
    lsl r21
    rol r22
    rol r23
.Lread_address_ready:
    COMMAND SD_CMD17
    ldi r20,1
    ldi r21,255
    tst r24
    breq 1f
    rjmp .Lread_release
1:  ldi r26,lo8(40000)
    ldi r27,hi8(40000)
.Lread_token:
    SD_FAST_RX
    lds r18,walk_ready
    tst r18
    breq .Lread_token_ready
    lds r18,sync_phase
    tst r18
    breq .Lread_token_ready
    lds r18,sync_pulse
    subi r18,61
    cpi r18,137
    brsh .Lread_token_ready
    rjmp .Lread_release
.Lread_token_ready:
    cpi r24,255
    brne .Lread_token_end
    sbiw r26,1
    brne .Lread_token
.Lread_token_end:
    cpi r24,254
    breq 1f
    rjmp .Lread_release
1:  ldi r22,lo8(514)
    ldi r23,hi8(514)
    sub r22,r10
    sbc r23,r11
    sub r22,r8
    sbc r23,r9
    movw r26,r10
    or r26,r27
    breq .Lread_data
    /* Restore offset after the zero test, which OR changed XL. */
    movw r26,r10
1:  SD_FAST_RX
    sbiw r26,1
    brne 1b
.Lread_data:
    movw r18,r8
    mov r24,r28
    or r24,r29
    breq .Lread_forward
    movw r26,r28
    /* MK's fixed 18-cycle byte schedule. Interrupts may lengthen gaps.
     * Flush SPIF on the final byte before the following polled transfer. */
    out _SFR_IO_ADDR(SPDR),r21
    rjmp .
    rjmp .
.Lfixed_data:
    subi r18,1
    sbci r19,0
    breq .Lfixed_last
    ldi r24,3
1:  dec r24
    brne 1b
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r21
    st X+,r24
    rjmp .Lfixed_data
.Lfixed_last:
    ldi r24,3
1:  dec r24
    brne 1b
    in r0,_SFR_IO_ADDR(SPSR)
    in r24,_SFR_IO_ADDR(SPDR)
    st X+,r24
    rjmp .Lread_trailing
.Lread_forward:
1:  SD_FAST_RX
    SD_FAST_TX
    subi r18,1
    sbci r19,0
    brne 1b
.Lread_trailing:
1:  SD_FAST_RX
    subi r22,1
    sbci r23,0
    brne 1b
    clr r20
.Lread_release:
    sbi _SFR_IO_ADDR(PORTD),PD6
    SD_FAST_RX
    mov r24,r20
    clr r25
    ret
.size SdReadAttempt,.-SdReadAttempt
