/* Data access for native, translated game routines. No instruction fetch or
 * opcode dispatch. Source ROM table/string pointers address the verified PRG
 * section of the appended payload cached in SPI RAM; executable code stays AVR.
 *
 * r15:r14 = current source zero-page base; r23:r22 = source CPU data address.
 * spy_data_read: r24=byte, r25=0 success / 1 unsupported I/O address.
 * spy_data_write: r20=byte, r25=status. NROM program-ROM writes are ignored.
 * RAM mirrors $0800..$1FFF resolve to the same 2 KiB state. Reads/writes of
 * the loaded 416-byte working set use its internal copy; other RAM uses SPI.
 * I/O/peripheral accesses $2000..$7FFF must use their native service explicitly.
 * Both preserve r2-r17/Y/Z, r20, r23:r22, r1=0. Clobber r18/r19/X/r24/r25/flags.
 */
#include "state_access.h"
#include "storage_config.h"
#include "../data/storage.inc"
#if !SPY_BANKED_STATE
#error "source_data.S requires the SPI-backed state working set"
#endif
#if SPY_SOURCE_PRG_OFFSET+32768 > SPY_SPI_ASSET_LIMIT
#error "Source PRG table view exceeds the read-only asset cache"
#endif
.section .text.spy_data_read,"ax",@progbits
.global spy_data_read
spy_data_read:
    push r22
    push r23
    sbrc r23,7
    rjmp .Lread_rom
    rcall .Lram_pointer
    cpi r24,2
    breq .Lread_bad
    tst r24
    brne .Lread_spi
    ld r24,X
    clr r25
    rjmp .Lread_return
.Lread_spi:
    ldi r24,hh8(SPY_SPI_STATE)
    call SpiRamReadU8
    rjmp .Lread_return
.Lread_rom:
    subi r22,lo8(0x8000-SPY_SOURCE_PRG_OFFSET)
    sbci r23,hi8(0x8000-SPY_SOURCE_PRG_OFFSET)
    ldi r24,hh8(SPY_SPI_ASSETS)
    call SpiRamReadU8
    rjmp .Lread_return
.Lread_bad:
    clr r24
    ldi r25,1
.Lread_return:
    pop r23
    pop r22
    ret

.section .text.spy_data_write,"ax",@progbits
.global spy_data_write
spy_data_write:
    push r22
    push r23
    sbrc r23,7
    rjmp .Lwrite_ok
    rcall .Lram_pointer
    cpi r24,2
    breq .Lwrite_bad
    tst r24
    brne .Lwrite_spi
    st X,r20
    rjmp .Lwrite_ok
.Lwrite_spi:
    ldi r24,hh8(SPY_SPI_STATE)
    call SpiRamWriteU8
.Lwrite_ok:
    clr r25
    rjmp .Lwrite_return
.Lwrite_bad:
    ldi r25,1
.Lwrite_return:
    pop r23
    pop r22
    ret

/* RAM address -> 0/internal X, 1/external normalized r23:r22, 2/not RAM.
 * Keep physical canonical addresses unchanged for the kernel SPI primitive. */
.section .text.spy_data_ram_pointer,"ax",@progbits
.Lram_pointer:
    cpi r23,0x20
    brsh .Lram_bad
    andi r23,7
    tst r23
    breq .Lram_zero_page
    cpi r23,4
    brne .Lram_page7
    cpi r22,128
    brsh .Lram_external
    ldi r26,lo8(SPY_STATE_PAGE4)
    ldi r27,hi8(SPY_STATE_PAGE4)
    add r26,r22
    adc r27,r1
    rjmp .Lram_internal
.Lram_page7:
    cpi r23,7
    brne .Lram_external
    cpi r22,0xa0
    brlo .Lram_external
    cpi r22,0xc0
    brsh .Lram_external
    ldi r26,lo8(SPY_STATE_PAGE7-0xa0)
    ldi r27,hi8(SPY_STATE_PAGE7-0xa0)
    add r26,r22
    adc r27,r1
    rjmp .Lram_internal
.Lram_zero_page:
    movw r26,r14
    add r26,r22
    adc r27,r1
.Lram_internal:
    clr r24
    ret
.Lram_external:
    ldi r24,1
    ret
.Lram_bad:
    ldi r24,2
    ret
