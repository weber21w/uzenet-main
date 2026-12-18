/* Cold load the appended payload of the one deployed UZE into external RAM.
 * Resident AVR code only. Call with interrupts disabled before video setup;
 * the fixed 512-byte sector buffer aliases RAM tiles and FAT workspace aliases
 * compositor scratch. Do not call while displaying those buffers.
 *
 * spy_storage_start: r25:r24 = flash pointer to an eleven-byte root 8.3 name.
 * Initializes the card and >=128 KiB RAM, mounts, opens and caches the file.
 * spy_storage_cache: same caching path for an already opened file at sector 0.
 * Returns 0 success, 1 I/O, 2 bad volume, 3 missing, 4 broken/truncated chain,
 * 6 missing/unsupported RAM, 7 mismatched UZE package, 8 cache CRC mismatch.
 * STORAGE_CACHE_VALID becomes 1 only after the entire SPI readback CRC passes.
 * r2-r17/Y preserved; r18-r27/Z/flags clobbered, r1 remains zero.
 */
#include "storage_fat.h"
#include "../data/storage.inc"
#define CTX SPY_SD_CONTEXT
#define BUF SPY_SD_BUFFER
#if SPY_PAYLOAD_BYTES <= 0 || SPY_PAYLOAD_BYTES >= 65536
#error "Current asset cache requires a nonempty payload smaller than 64 KiB"
#endif
#if (SPY_PAYLOAD_UZE_OFFSET & 511) != 0
#error "The appended UZE payload must begin on a sector boundary"
#endif
.macro LOAD32 addr,a,b,c,d
    lds \a,\addr
    lds \b,\addr+1
    lds \c,\addr+2
    lds \d,\addr+3
.endm
.macro STORE32 addr,a,b,c,d
    sts \addr,\a
    sts \addr+1,\b
    sts \addr+2,\c
    sts \addr+3,\d
.endm
.macro BADNE
    breq .Lmatch\@
    rjmp .Lcache_package_bad
.Lmatch\@:
.endm
.section .progmem.spy_storage,"a",@progbits
spy_uze_signature: .ascii "UZEBOX\001\000"

.section .text.spy_storage_start,"ax",@progbits
.global spy_storage_start
spy_storage_start:
    push r28
    push r29
    movw r28,r24
    sts CTX+STORAGE_CACHE_VALID,r1
    call spy_sd_init
    tst r24
    brne .Lstart_return
    call spy_ram_init
    cpi r24,2
    brlo .Lstart_ram_bad
    call spy_fat_mount
    tst r24
    brne .Lstart_return
    movw r24,r28
    call spy_fat_open
    tst r24
    brne .Lstart_return
    call spy_storage_cache
    rjmp .Lstart_return
.Lstart_ram_bad:
    ldi r24,6
.Lstart_return:
    pop r29
    pop r28
    ret

.section .text.spy_storage_cache,"ax",@progbits
.global spy_storage_cache,spy_storage_verify,spy_storage_cached
spy_storage_cache:
    push r28
    push r29
    sts CTX+STORAGE_CACHE_VALID,r1
    call spy_fat_read_current
    tst r24
    breq .Lcache_header
    rjmp .Lcache_return
.Lcache_header:
    ldi r30,lo8(spy_uze_signature)
    ldi r31,hi8(spy_uze_signature)
    ldi r26,lo8(BUF)
    ldi r27,hi8(BUF)
    ldi r18,8
.Lcache_signature:
    lpm r19,Z+
    ld r24,X+
    cp r19,r24
    BADNE
    dec r18
    brne .Lcache_signature
    LOAD32 BUF+8,r20,r21,r22,r23
    tst r22
    BADNE
    tst r23
    BADNE
    mov r18,r20
    or r18,r21
    brne .Lcache_program_nonzero
    rjmp .Lcache_package_bad
.Lcache_program_nonzero:
    ldi r18,lo8(61440+1)
    cp r20,r18
    ldi r18,hi8(61440+1)
    cpc r21,r18
    brlo .Lcache_program_ok
    rjmp .Lcache_package_bad
.Lcache_program_ok:
    LOAD32 BUF+405,r20,r21,r22,r23
    cpi r20,lo8(SPY_PAYLOAD_BYTES)
    BADNE
    cpi r21,hi8(SPY_PAYLOAD_BYTES)
    BADNE
    tst r22
    BADNE
    tst r23
    BADNE
    LOAD32 CTX+F_SIZE,r20,r21,r22,r23
    ldi r18,lo8(SPY_PAYLOAD_UZE_OFFSET+SPY_PAYLOAD_BYTES)
    cp r20,r18
    ldi r18,hi8(SPY_PAYLOAD_UZE_OFFSET+SPY_PAYLOAD_BYTES)
    cpc r21,r18
    ldi r18,hh8(SPY_PAYLOAD_UZE_OFFSET+SPY_PAYLOAD_BYTES)
    cpc r22,r18
    cpc r23,r1
    brsh .Lcache_seek
    rjmp .Lcache_package_bad
.Lcache_seek:
    ldi r28,lo8(SPY_PAYLOAD_UZE_OFFSET/512)
    ldi r29,hi8(SPY_PAYLOAD_UZE_OFFSET/512)
.Lcache_seek_loop:
    call spy_fat_advance
    tst r24
    breq .Lcache_seek_next
    rjmp .Lcache_chain_error
.Lcache_seek_next:
    sbiw r28,1
    brne .Lcache_seek_loop
    rcall .Lcache_reset_position
.Lcache_copy:
    call spy_fat_read_current
    tst r24
    breq .Lcache_copy_ready
    rjmp .Lcache_return
.Lcache_copy_ready:
    rcall .Lcache_chunk_length
    movw r18,r28
    ldi r20,lo8(BUF)
    ldi r21,hi8(BUF)
    lds r22,CTX+STORAGE_ADDRESS
    lds r23,CTX+STORAGE_ADDRESS+1
    clr r24
    call SpiRamWriteFrom
    rcall .Lcache_progress
    breq spy_storage_verify
    call spy_fat_advance
    tst r24
    breq .Lcache_copy
    rjmp .Lcache_chain_error
spy_storage_verify:
    rcall .Lcache_reset_position
    ldi r24,255
    sts CTX+STORAGE_CRC32,r24
    sts CTX+STORAGE_CRC32+1,r24
    sts CTX+STORAGE_CRC32+2,r24
    sts CTX+STORAGE_CRC32+3,r24
.Lcache_readback:
    rcall .Lcache_chunk_length
    movw r18,r28
    ldi r20,lo8(BUF)
    ldi r21,hi8(BUF)
    lds r22,CTX+STORAGE_ADDRESS
    lds r23,CTX+STORAGE_ADDRESS+1
    clr r24
    call SpiRamReadInto
    LOAD32 CTX+STORAGE_CRC32,r20,r21,r22,r23
    ldi r26,lo8(BUF)
    ldi r27,hi8(BUF)
    push r28
    push r29
    rcall .Lcache_crc_block
    pop r29
    pop r28
    STORE32 CTX+STORAGE_CRC32,r20,r21,r22,r23
    rcall .Lcache_progress
    brne .Lcache_readback
    com r20
    com r21
    com r22
    com r23
    STORE32 CTX+STORAGE_CRC32,r20,r21,r22,r23
    cpi r20,lo8(SPY_PAYLOAD_CRC32)
    brne .Lcache_crc_bad
    cpi r21,hi8(SPY_PAYLOAD_CRC32)
    brne .Lcache_crc_bad
    cpi r22,hh8(SPY_PAYLOAD_CRC32)
    brne .Lcache_crc_bad
    cpi r23,hhi8(SPY_PAYLOAD_CRC32)
    brne .Lcache_crc_bad
    ldi r24,1
    sts CTX+STORAGE_CACHE_VALID,r24
spy_storage_cached:
    clr r24
    rjmp .Lcache_return
.Lcache_chain_error:
    cpi r24,5
    brne .Lcache_return
    ldi r24,4
    rjmp .Lcache_return
.Lcache_crc_bad:
    ldi r24,8
    rjmp .Lcache_return
.Lcache_package_bad:
    ldi r24,7
.Lcache_return:
    pop r29
    pop r28
    ret
.Lcache_reset_position:
    sts CTX+STORAGE_ADDRESS,r1
    sts CTX+STORAGE_ADDRESS+1,r1
    ldi r24,lo8(SPY_PAYLOAD_BYTES)
    ldi r25,hi8(SPY_PAYLOAD_BYTES)
    sts CTX+STORAGE_REMAINING,r24
    sts CTX+STORAGE_REMAINING+1,r25
    ret
.Lcache_chunk_length:
    lds r28,CTX+STORAGE_REMAINING
    lds r29,CTX+STORAGE_REMAINING+1
    cpi r29,2
    brlo .Lcache_length_ready
    clr r28
    ldi r29,2
.Lcache_length_ready:
    ret
.Lcache_progress:
    lds r24,CTX+STORAGE_ADDRESS
    lds r25,CTX+STORAGE_ADDRESS+1
    add r24,r28
    adc r25,r29
    sts CTX+STORAGE_ADDRESS,r24
    sts CTX+STORAGE_ADDRESS+1,r25
    lds r24,CTX+STORAGE_REMAINING
    lds r25,CTX+STORAGE_REMAINING+1
    sub r24,r28
    sbc r25,r29
    sts CTX+STORAGE_REMAINING,r24
    sts CTX+STORAGE_REMAINING+1,r25
    or r24,r25
    ret
/* Reflected IEEE CRC32, initial/final XOR FFFFFFFF, state r23:r20.
 * X = data, Y = nonzero byte count. No lookup RAM, exact zlib CRC32 format. */
.Lcache_crc_block:
    ld r24,X+
    eor r20,r24
    ldi r18,8
.Lcache_crc_bit:
    lsr r23
    ror r22
    ror r21
    ror r20
    brcc .Lcache_crc_next_bit
    ldi r24,0x20
    eor r20,r24
    ldi r24,0x83
    eor r21,r24
    ldi r24,0xb8
    eor r22,r24
    ldi r24,0xed
    eor r23,r24
.Lcache_crc_next_bit:
    dec r18
    brne .Lcache_crc_bit
    sbiw r28,1
    brne .Lcache_crc_block
    ret
