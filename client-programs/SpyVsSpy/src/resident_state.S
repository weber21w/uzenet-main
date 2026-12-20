/* Full source RAM in internal SRAM, native AVR data access and snapshots.
 * Select instead of source_data.S/state_cache.S with SPY_BANKED_STATE=0.
 * Game code remains translated AVR; original PRG is read-only table data in
 * the single UZE's SPI cache. This module never fetches source instructions.
 *
 * Data ABI matches source_data.S: r15:r14=source SRAM base, r23:r22=source
 * address, r20=write byte, r24=read byte, r25=status (0/1 unsupported I/O).
 * Preserve r2-r17/Y/Z, r20/r21/r23:r22, r1=0. RAM mirrors normalize to 2 KiB.
 * Load/commit transfer the full image at SPY_RESIDENT_STATE_BASE to/from the
 * existing external snapshot address. They are explicit snapshot operations,
 * not an implicit per-access cache. Caller owns SPI; no default raster uses
 * this allocation yet. Preserve r2-r17/Y, r1=0 across both transfers.
 * A four-byte aligned PRG read cache retains immutable source table bytes.
 * It is derivable, uses seven SRAM bytes, and is invalidated on state load.
 */
#include "state_access.h"
#include "resident_state.h"
#include "storage_config.h"
#include "../data/storage.inc"
#if SPY_BANKED_STATE
#error "Resident source RAM requires flat SPY_BANKED_STATE=0 addressing"
#endif
#if SPY_SOURCE_PRG_OFFSET+32768 > SPY_SPI_ASSET_LIMIT
#error "Source PRG table view exceeds the read-only asset cache"
#endif
.section .bss
.Lrom_valid: .skip 1
.Lrom_tag: .skip 2
.Lrom_bytes: .skip 4
.section .text.spy_data_read,"ax",@progbits
.global spy_data_read
spy_data_read:
    sbrc r23,7
    rjmp .Lrom
    cpi r23,0x20
    brsh .Lbad_read
    movw r26,r22
    andi r27,7
    add r26,r14
    adc r27,r15
    ld r24,X
    clr r25
    ret
.Lbad_read:
    clr r24
    ldi r25,1
    ret
.Lrom:
    lds r25,.Lrom_valid
    tst r25
    breq .Lrom_miss
    lds r24,.Lrom_tag+1
    cp r24,r23
    brne .Lrom_miss
    lds r24,.Lrom_tag
    eor r24,r22
    andi r24,0xfc
    brne .Lrom_miss
.Lrom_hit:
    mov r18,r22
    andi r18,3
    ldi r26,lo8(.Lrom_bytes)
    ldi r27,hi8(.Lrom_bytes)
    add r26,r18
    adc r27,r1
    ld r24,X
    clr r25
    ret
.Lrom_miss:
    push r20
    push r21
    push r22
    push r23
    andi r22,0xfc
    sts .Lrom_tag,r22
    sts .Lrom_tag+1,r23
    subi r22,lo8(0x8000-SPY_SOURCE_PRG_OFFSET)
    sbci r23,hi8(0x8000-SPY_SOURCE_PRG_OFFSET)
    ldi r24,hh8(SPY_SPI_ASSETS)
    ldi r20,lo8(.Lrom_bytes)
    ldi r21,hi8(.Lrom_bytes)
    ldi r18,4
    clr r19
    call SpiRamReadInto
    ldi r18,1
    sts .Lrom_valid,r18
    pop r23
    pop r22
    pop r21
    pop r20
    rjmp .Lrom_hit
.section .text.spy_data_write,"ax",@progbits
.global spy_data_write
spy_data_write:
    sbrc r23,7
    rjmp .Lwrite_ok
    cpi r23,0x20
    brsh .Lbad_write
    movw r26,r22
    andi r27,7
    add r26,r14
    adc r27,r15
    st X,r20
.Lwrite_ok:
    clr r25
    ret
.Lbad_write:
    ldi r25,1
    ret

.macro TRANSFER name,function
.section .text.\name,"ax",@progbits
.global \name
\name:
    .ifc \name,spy_state_load
    sts .Lrom_valid,r1
    .endif
    ldi r24,hh8(SPY_SPI_STATE)
    ldi r22,lo8(SPY_SPI_STATE)
    ldi r23,hi8(SPY_SPI_STATE)
    ldi r20,lo8(SPY_RESIDENT_STATE_BASE)
    ldi r21,hi8(SPY_RESIDENT_STATE_BASE)
    ldi r18,lo8(SPY_RESIDENT_STATE_BYTES)
    ldi r19,hi8(SPY_RESIDENT_STATE_BYTES)
    jmp \function
.endm
TRANSFER spy_state_load,SpiRamReadInto
TRANSFER spy_state_commit,SpiRamWriteFrom
